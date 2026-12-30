"""Makes HD versions of the game's Smacker films on the player's PC: films/NAME.hdv (see docs/hdfilm_format.md).
The films are decoded by the remaster's own src/smk.c, built as a small DLL."""
import argparse, ctypes as C, io, os, shutil, struct, subprocess, sys, tempfile, time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import numpy as np, torch, torch.nn.functional as F
from PIL import Image
sys.path.insert(0, str(Path(__file__).parent))
from upscale import Upscaler

ROOT = Path(__file__).resolve().parents[2]
EXPORTS = 'open_memory close info decode_frame pixels palette'.split()
QUALITY, PAD = 92, 16

class Progress:
    """Prints "progress NN% text" lines, which the launcher's bar reads."""
    def __init__(self, total): self.total, self.done, self.shown, self.text = max(total, 1), 0, -1, ''
    def add(self, work):
        self.done += work; n = min(99, int(self.done * 100 / self.total))
        if n != self.shown: self.shown = n; print(f'progress {n}% {self.text}', flush=True)

def frame_work(w, h): return w * h + 4000            # rough cost of one frame: model time plus a fixed part

class Info(C.Structure):
    _fields_ = [('width', C.c_int), ('height', C.c_int), ('frames', C.c_int), ('ms', C.c_double), ('y_scale', C.c_int), ('audio', (C.c_int * 6) * 7)]

def build_dll(tmp):
    if not shutil.which('cl'): sys.exit('make_films: no C compiler found. Run from a Visual Studio x64 prompt, or pass --smkdll.')
    out = Path(tmp) / 'smkdll.dll'
    r = subprocess.run(['cl', '-nologo', '-O2', '-MT', '-LD', '-Fo' + str(Path(tmp) / 'smk.obj'), '-Fe' + str(out), str(ROOT / 'src' / 'smk.c'), '-link'] + ['-EXPORT:smk_' + n for n in EXPORTS], capture_output=True, text=True)
    if r.returncode: sys.exit('make_films: could not build the decoder\n' + r.stdout)
    return out

def load_dll(path):
    L = C.CDLL(str(Path(path).resolve()))
    L.smk_open_memory.restype = C.c_void_p; L.smk_open_memory.argtypes = [C.c_char_p, C.c_size_t]
    L.smk_close.argtypes = [C.c_void_p]; L.smk_info.argtypes = [C.c_void_p, C.c_void_p]; L.smk_decode_frame.argtypes = [C.c_void_p, C.c_int]
    L.smk_pixels.restype = L.smk_palette.restype = C.POINTER(C.c_ubyte); L.smk_pixels.argtypes = [C.c_void_p]; L.smk_palette.argtypes = [C.c_void_p, C.c_void_p]
    return L

def read_film(L, data):
    """All frames of one film as an array (frames, height, width, RGB)."""
    s = L.smk_open_memory(data, len(data))
    if not s: return None
    i = Info(); L.smk_info(s, C.byref(i)); out = np.empty((i.frames, i.height, i.width, 3), np.uint8)
    for n in range(i.frames):
        if L.smk_decode_frame(s, n): print('  frame', n, 'did not decode')
        out[n] = np.ctypeslib.as_array(L.smk_palette(s, None), (256, 3))[np.ctypeslib.as_array(L.smk_pixels(s), (i.height, i.width))]
    L.smk_close(s); return out

def fnv1a(data):
    h = 0xcbf29ce484222325
    for b in data: h = ((h ^ b) * 0x100000001b3) & 0xffffffffffffffff
    return h

@torch.inference_mode()
def finer(net, y, scale, tile=320, pad=16):
    """The model once more on its own 4x picture (3xHxW), then down to scale times the original."""
    H, W = y.shape[1:]; k = scale / 4; out = torch.empty((3, round(H * k), round(W * k)), device=y.device); x = F.pad(y[None], (pad,) * 4, 'replicate')
    for a in range(0, H, tile):
        for b in range(0, W, tile):
            h, w = min(tile, H - a), min(tile, W - b); p = x[:, :, a:a + h + 2 * pad, b:b + w + 2 * pad]
            p = net.net(p.half() if net.dev == 'cuda' else p).float()[:, :, pad * 4:-pad * 4, pad * 4:-pad * 4]
            out[:, round(a * k):round((a + h) * k), round(b * k):round((b + w) * k)] = F.interpolate(p, size=(round((a + h) * k) - round(a * k), round((b + w) * k) - round(b * k)), mode='area')[0].clamp(0, 1)
    return out

@torch.inference_mode()
def enlarge(net, frames, batch, scale, twice):
    """Yields (model picture, plain bicubic picture) per frame as 3xHxW tensors, 0..1."""
    dev, h, w = net.dev, frames.shape[1], frames.shape[2]; seen = {}
    for a in range(0, len(frames), batch):
        t = torch.from_numpy(frames[a:a + batch]).to(dev).permute(0, 3, 1, 2).float() / 255
        p = F.pad(t, (PAD,) * 4, 'reflect' if min(h, w) > PAD else 'replicate')
        y = net.net(p.half() if dev == 'cuda' else p).float()[:, :, PAD * 4:-PAD * 4, PAD * 4:-PAD * 4].clamp(0, 1)
        c = F.interpolate(p, scale_factor=scale, mode='bicubic', align_corners=False)[:, :, PAD * scale:-PAD * scale, PAD * scale:-PAD * scale].clamp(0, 1)
        if scale != 4 and not twice: y = F.interpolate(y, size=c.shape[2:], mode='bicubic', align_corners=False).clamp(0, 1)
        for i, (o, plain) in enumerate(zip(y, c)):
            if scale != 4 and twice:             # a frame that is the same as one before is not worked out again
                k = frames[a + i].tobytes()
                if k not in seen: seen[k] = (finer(net, o, scale) * 255 + .5).to(torch.uint8).cpu()
                o = seen[k].to(dev).float() / 255
            yield o, plain

NEAR, FAR = 32 / 255, (20 / 255, 32 / 255)

def redraw_mask(src, src_prev, old, new):
    """Where the HD picture must be redrawn (0..1): under every film pixel that changed, around big changes, and wherever
    the old picture is far from the new one (so nothing stale stays). None at a scene cut: redraw everything."""
    d = (src - src_prev).abs().amax(0)
    if (d > 40 / 255).float().mean().item() > .5: return None
    m = torch.maximum((d > 0).float()[None, None], F.max_pool2d((d > NEAR).float()[None, None], 3, 1, 1))
    m = F.interpolate(m, size=new.shape[1:])
    m = torch.maximum(m, F.avg_pool2d(F.pad(m, (2,) * 4, 'replicate'), 5, 1))        # soft edge
    stale = ((new - old).abs().amax(0) - FAR[0]) / (FAR[1] - FAR[0])
    return torch.maximum(m[0], stale.clamp(0, 1))

def match_edges(o, src, band=4):
    """Films that sit inside a larger picture: pull the colours near the border back to the original's, so no seam shows."""
    s = o.shape[1] // src.shape[1]; err = src - F.avg_pool2d(o[None], s)[0]
    h, w = o.shape[1:]; y = torch.arange(h, device=o.device); x = torch.arange(w, device=o.device)
    d = torch.minimum(torch.minimum(y, h - 1 - y)[:, None], torch.minimum(x, w - 1 - x)[None, :])
    return (o + F.interpolate(err[None], scale_factor=s, mode='bilinear', align_corners=False)[0] * (1 - d / (band * s)).clamp(0, 1)).clamp(0, 1)

@torch.inference_mode()
def process(net, frames, mix=1.0, steady=True, batch=8, edges=False, scale=4, twice=False):
    """Yields HD frames (HxWx3 uint8). mix: share of the model picture, the rest is bicubic. steady: keep the previous HD
    pixels where the film stands still."""
    prev = src_prev = None
    for n, (y, c) in enumerate(enlarge(net, frames, batch, scale, twice)):
        o = y * mix + c * (1 - mix)
        src = torch.from_numpy(frames[n]).to(net.dev).permute(2, 0, 1).float() / 255
        if edges: o = match_edges(o, src)
        if steady:
            if prev is not None:
                m = redraw_mask(src, src_prev, prev, o)
                if m is not None: o = prev + (o - prev) * m
            prev, src_prev = o, src
        yield (o * 255 + .5).to(torch.uint8).permute(1, 2, 0).cpu().numpy()

def jpeg(pic):
    b = io.BytesIO(); Image.fromarray(pic).save(b, 'JPEG', quality=QUALITY, subsampling=0); return b.getvalue()

def write_hdv(path, data, shape, scale, pictures, step=lambda: None):
    frames, h, w = shape
    tmp = path.with_suffix('.tmp'); index = []; seen = {}
    with open(tmp, 'wb') as f, ThreadPoolExecutor(8) as pool:
        f.write(b'\0' * (64 + 16 * frames)); jobs = []
        def put(job):
            b = job.result()
            if b not in seen: seen[b] = f.tell(); f.write(b)         # identical frames are stored once
            index.append((seen[b], len(b))); step()
        for p in pictures:
            jobs.append(pool.submit(jpeg, p))
            if len(jobs) > 16: put(jobs.pop(0))
        for j in jobs: put(j)
        assert len(index) == frames
        f.seek(0); f.write(struct.pack('<8sIIIIIIIIQQQ', b'LEDHDFLM', 1, w, h, w * scale, h * scale, frames, 0, 0, len(data), fnv1a(data), 0))
        for off, size in index: f.write(struct.pack('<QII', off, size, 0))
    os.replace(tmp, path)

# share of the model picture by film size: the small talking heads get some bicubic so faces do not look painted
MIX = {(96, 72): .5}
FULL = {(320, 180): 12}             # films that fill the screen: 2160 lines, all of a 4K screen
TWICE = 200                        # films of up to so many frames go through the model a second time: sharper, but 16 times the work
EDGES = {(640, 68), (84, 64)}      # animated parts of a larger picture

def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--game', required=True); ap.add_argument('--models', required=True); ap.add_argument('--out', required=True)
    ap.add_argument('--scale', type=int, default=5, choices=(4, 5), help='4: for screens up to 1440 lines, 5: for a 4K screen')
    ap.add_argument('--smkdll'); ap.add_argument('--only', help='one film name'); a = ap.parse_args()
    net = Upscaler(os.path.join(a.models, 'sgi.pth'))
    if net.dev == 'cuda': torch.cuda.set_per_process_memory_fraction(min(1.0, 3 * 2**30 / torch.cuda.get_device_properties(0).total_memory))
    out = Path(a.out) / 'films'; out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as tmp:
        L = load_dll(a.smkdll or build_dll(tmp))
        films = [p for p in sorted(Path(a.game, 'GFX').glob('*.[sS][mM][kK]')) if not a.only or p.stem.upper() == a.only.upper()]
        def cost(p):                                  # from the file header: width, height, frame count
            head = p.read_bytes()[:16]
            if len(head) < 16: return 0
            w, h, n = struct.unpack_from('<III', head, 4); return n * frame_work(w, h) * (17 if a.scale > 4 and n <= TWICE else 1) if n < 100000 and w <= 1024 and h <= 1024 else 0
        bar = Progress(sum(cost(p) for p in films))
        for p in films:
            name = p.stem.upper(); bar.text = 'HD film ' + name; bar.add(0)
            t = time.time(); data = p.read_bytes(); fr = read_film(L, data)
            if fr is None: print(name, 'not a Smacker film, skipped'); continue
            n, h, w, _ = fr.shape; dst = out / (name + '.hdv')
            s = a.scale if a.scale == 4 else FULL.get((w, h), a.scale); two = s > 4 and n <= TWICE
            batch = max(1, min(4, 40000 // (w * h)))            # small batches: the card may be shared
            write_hdv(dst, data, (n, h, w), s, process(net, fr, MIX.get((w, h), 1.0), True, batch, (w, h) in EDGES, s, two),
                      lambda: bar.add(frame_work(w, h) * (17 if two else 1)))
            print(f'{name} {w}x{h} {n} frames -> {w*s}x{h*s}, {dst.stat().st_size/2**20:.1f} MB, {time.time()-t:.0f} s', flush=True)
    print('progress 100% HD films done', flush=True)

if __name__ == '__main__': main()
