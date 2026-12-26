"""Makes better versions of the game's sounds and film speech on the player's PC: sound/NAME.WAV and films/NAME.wav (see docs/hdsound.md).
Same sounds, same length, same loudness: less 8-bit noise, no offset, soft ends, 44.1 kHz 16-bit. Needs only numpy."""
import argparse, ctypes as C, shutil, struct, subprocess, sys, tempfile, wave, zlib
from pathlib import Path
import numpy as np

ROOT = Path(__file__).resolve().parents[2]
K = 4                                   # 11025 Hz -> 44100 Hz
EXPORTS = ('open_memory', 'close', 'info', 'decode_frame', 'audio')

def progress(p, text): print(f'progress {p}% {text}', flush=True)

# ---- film sound, decoded by the remaster's own src/smk.c built as a small DLL ----
class Info(C.Structure):
    _fields_ = [('width', C.c_int), ('height', C.c_int), ('frames', C.c_int), ('ms', C.c_double), ('y_scale', C.c_int), ('audio', (C.c_int * 6) * 7)]

def load_dll(path, tmp):
    if not path:
        if not shutil.which('cl'): sys.exit('make_sound: no C compiler found. Run from a Visual Studio x64 prompt, or pass --smkdll.')
        path = Path(tmp) / 'smkdll.dll'
        r = subprocess.run(['cl', '-nologo', '-O2', '-MT', '-LD', '-Fo' + str(Path(tmp) / 'smk.obj'), '-Fe' + str(path), str(ROOT / 'src' / 'smk.c'), '-link'] + ['-EXPORT:smk_' + n for n in EXPORTS], capture_output=True, text=True)
        if r.returncode: sys.exit('make_sound: could not build the decoder\n' + r.stdout)
    L = C.CDLL(str(Path(path).resolve()))
    L.smk_open_memory.restype = C.c_void_p; L.smk_open_memory.argtypes = [C.c_char_p, C.c_size_t]
    L.smk_close.argtypes = [C.c_void_p]; L.smk_info.argtypes = [C.c_void_p, C.c_void_p]; L.smk_decode_frame.argtypes = [C.c_void_p, C.c_int]
    L.smk_audio.restype = C.c_void_p; L.smk_audio.argtypes = [C.c_void_p, C.c_int, C.POINTER(C.c_uint)]
    return L

def film_pcm(L, data):
    """(rate, bits, channels, bytes) of the first audio track, or None."""
    s = L.smk_open_memory(data, len(data))
    if not s: return None
    i = Info(); L.smk_info(s, C.byref(i)); t = next((k for k in range(7) if i.audio[k][0]), None); out = bytearray()
    if t is not None:
        for f in range(i.frames):
            L.smk_decode_frame(s, f); n = C.c_uint(); p = L.smk_audio(s, t, C.byref(n))
            if p: out += C.string_at(p, n.value)
    L.smk_close(s)
    return None if t is None else (i.audio[t][1], i.audio[t][2], i.audio[t][3], bytes(out))

def read_wav(path):
    with wave.open(str(path), 'rb') as w:
        return w.getframerate(), w.getsampwidth() * 8, w.getnchannels(), w.readframes(w.getnframes())

# ---- the processing. All values are in steps of the 8-bit original ----
def denoise(x, n=256, hop=64, floor=0.35, over=1.5):
    """Gentle spectral gate set to the known noise of 8-bit rounding, then held within one step of the original."""
    win = np.sqrt(0.5 - 0.5 * np.cos(2 * np.pi * np.arange(n) / n))
    p = np.concatenate([np.zeros(n), x, np.zeros(2 * n)])
    idx = np.arange(0, len(p) - n + 1, hop)[:, None] + np.arange(n)
    S = np.fft.rfft(p[idx] * win, axis=1)
    P = np.abs(S) ** 2
    for axis in (0, 1):                             # average each cell with its neighbours, so the gate does not warble
        pad = np.pad(P, [(1, 1) if a == axis else (0, 0) for a in (0, 1)], 'edge')
        P = (pad.take(range(0, P.shape[axis]), axis) + pad.take(range(1, P.shape[axis] + 1), axis) + pad.take(range(2, P.shape[axis] + 2), axis)) / 3
    noise = np.sum(win ** 2) / 12
    G = np.maximum(floor, 1 - over * noise / np.maximum(P, 1e-9))
    frames = np.fft.irfft(S * G, n, axis=1) * win
    y = np.zeros(len(p)); w = np.zeros(len(p))
    for f, at in zip(frames, idx[:, 0]): y[at:at + n] += f; w[at:at + n] += win ** 2
    y = (y / np.maximum(w, 1e-9))[n:n + len(x)]
    return np.clip(y, x - 1, x + 1)

def lowpass_taps(cut=5400, rate=44100, taps=511):
    t = np.arange(taps) - taps // 2
    h = np.sinc(2 * cut / rate * t) * np.kaiser(taps, 8.0)
    return h / h.sum()

def upsample(x):
    """Exactly K output samples per input sample, sample i stays at K*i."""
    u = np.zeros(len(x) * K); u[::K] = x
    h = lowpass_taps() * K
    return np.convolve(u, h)[len(h) // 2:len(h) // 2 + len(u)]

def highpass(x, rate, f0=25):
    n = 1 << int(np.ceil(np.log2(len(x) + rate)))
    f = np.fft.rfftfreq(n, 1 / rate)
    return np.fft.irfft(np.fft.rfft(x, n) * (1 - np.exp(-(f / f0) ** 2 * 2)), n)[:len(x)]

def fade(x, rate, ms_in=1.0, ms_out=5.0):
    a, b = min(int(rate * ms_in / 1000), len(x) // 2), min(int(rate * ms_out / 1000), len(x) // 2)
    if a: x[:a] *= np.sin(np.linspace(0, np.pi / 2, a)) ** 2
    if b: x[-b:] *= np.sin(np.linspace(np.pi / 2, 0, b)) ** 2
    return x

def rms(x): return float(np.sqrt(np.mean((x - x.mean()) ** 2))) if len(x) else 0.0

def enhance(x, rate, long):
    """One channel: returns 44.1 kHz values in 8-bit steps, len(x) * K of them, as loud as x."""
    ref = rms(x)
    x = highpass(x, rate) if long else x - x.mean()
    y = fade(upsample(denoise(x)), rate * K)
    r = rms(y)
    if r > 0: y *= min(ref / r, 1.06)              # never raise by more than half a decibel
    return y

def samples(bits, ch, pcm):
    x = np.frombuffer(pcm, np.uint8).astype(float) - 128 if bits == 8 else np.frombuffer(pcm, '<i2') / 256.0
    return x.reshape(-1, ch)

def write(path, y, rate, bits, pcm):
    """16-bit WAV with a 'ledo' chunk that names the original it was made from."""
    ch = y.shape[1]; v = np.round(y * 256); over = int((np.abs(v) > 32767).sum())
    d = np.clip(v, -32768, 32767).astype('<i2').tobytes()
    body = (b'WAVE' + struct.pack('<4sIHHIIHH', b'fmt ', 16, 1, ch, rate * K, rate * K * ch * 2, ch * 2, 16)
            + struct.pack('<4sIIIIIHH', b'ledo', 20, 1, len(pcm), zlib.crc32(pcm), rate, ch, bits)
            + struct.pack('<4sI', b'data', len(d)) + d)
    tmp = path.with_suffix('.tmp'); tmp.write_bytes(struct.pack('<4sI', b'RIFF', len(body)) + body); tmp.replace(path)
    return over

def make(path, rate, bits, ch, pcm, long):
    if rate * K != 44100 or ch not in (1, 2) or bits not in (8, 16) or len(pcm) < ch * bits // 8 * 64: return print('  skipped', path.name)
    x = samples(bits, ch, pcm)
    y = np.stack([enhance(x[:, c], rate, long) for c in range(ch)], 1)
    over = write(path, y, rate, bits, pcm)
    change = 20 * np.log10((rms(y) + 1e-9) / (rms(x) + 1e-9))
    print(f'  {path.name}: {len(x)} -> {len(y)} samples, loudness {change:+.2f} dB' + (f', {over} samples limited' if over else ''))

def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--game', default='build/game'); ap.add_argument('--out', default='build/hd')
    ap.add_argument('--smkdll', help='smk.c already built as a DLL'); ap.add_argument('--only', help='one file name without extension'); a = ap.parse_args()
    game, out = Path(a.game), Path(a.out)
    sounds = sorted((game / 'SOUND').glob('*.WAV')); films = sorted((game / 'GFX').glob('*.SMK'))
    if a.only: sounds = [p for p in sounds if p.stem.lower() == a.only.lower()]; films = [p for p in films if p.stem.lower() == a.only.lower()]
    if not sounds and not films: sys.exit('make_sound: no sounds found in ' + str(game))
    (out / 'sound').mkdir(parents=True, exist_ok=True); (out / 'films').mkdir(parents=True, exist_ok=True)
    total = sum(p.stat().st_size for p in sounds) + sum(p.stat().st_size // 4 for p in films); done = 0
    for p in sounds:
        progress(100 * done // total, p.name); done += p.stat().st_size
        try: make(out / 'sound' / (p.stem.upper() + '.WAV'), *read_wav(p), False)
        except (wave.Error, EOFError, ValueError) as e: print('  skipped', p.name, e)
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as tmp:
        L = load_dll(a.smkdll, tmp) if films else None
        for p in films:
            progress(100 * done // total, p.name); done += p.stat().st_size // 4
            f = film_pcm(L, p.read_bytes())
            if f and f[3]: make(out / 'films' / (p.stem.upper() + '.wav'), *f, True)
    progress(100, 'done')

if __name__ == '__main__': main()
