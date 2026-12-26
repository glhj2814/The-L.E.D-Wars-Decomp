"""Adds the missing high tones (above 5.4 kHz) to the game's voices and film speech with the UniverSR model, on the player's PC.
Runs after make_sound.py and rewrites its files. Below 5.4 kHz the sound stays exactly what make_sound.py made.
11025 Hz x 4 = 44100 Hz has the same proportions as the model's 12000 Hz x 4 = 48000 Hz, so nothing has to be resampled."""
import argparse, sys, types
from pathlib import Path
import numpy as np, torch
sys.path.insert(0, str(Path(__file__).resolve().parent))
import make_sound as M

def load(folder, dev):
    """UniverSR's network from its own source; stand-ins for the training helpers it imports. The weights are read as data only."""
    folder = Path(folder); src = next((p for p in [folder, *folder.glob('src/*')] if (p / 'universr').is_dir()), None)
    if not src or not (folder / 'model/pytorch_model.bin').exists(): sys.exit('ai_voice: UniverSR not found in ' + str(folder))
    timm, mod, lay = (types.ModuleType(n) for n in ('timm', 'timm.models', 'timm.models.layers'))
    class DropPath(torch.nn.Module):
        def __init__(self, p=0.): super().__init__()
        def forward(self, x): return x
    lay.DropPath = DropPath; lay.trunc_normal_ = torch.nn.init.trunc_normal_
    sys.modules.update({'timm': timm, 'timm.models': mod, 'timm.models.layers': lay})
    pk = types.ModuleType('universr'); pk.__path__ = [str(src / 'universr')]; sys.modules['universr'] = pk
    from universr.models.unet import ConvNeXtUNetCond
    from universr.utils.spectral_ops import AmplitudeCompressedComplexSTFT
    net = ConvNeXtUNetCond(in_channels=2, out_channels=2, dims=[96, 192, 384, 768], depths=[2, 2, 4, 2], drop_path=0, time_dim=256, cond_dim=384,
        total_freq_bins=512, hr_freq_bins=432, feature_enc_layers=4, cond_dropout_prob=.1, sr_to_lr_bins={8: 80, 12: 128, 16: 170, 24: 256})
    net.load_state_dict(torch.load(folder / 'model/pytorch_model.bin', map_location='cpu', weights_only=True))
    tr = AmplitudeCompressedComplexSTFT(window_fn='hann', n_fft=1024, sampling_rate=48000, hop_length=512, alpha=.2, beta=1, comp_eps=1e-4)
    return net.to(dev).eval(), tr.to(dev), dev

@torch.no_grad()
def highs(m, x, steps=4, guide=1.5, seed=1):
    """x: one stretch of sound, -1 to 1, 4x rate. Returns the model's full-band version."""
    net, tr, dev = m; n = len(x); t = torch.from_numpy(np.pad(x, (0, max(0, 32768 - n)))).float().to(dev)[None, None]
    s = torch.view_as_real(tr(t).squeeze(1)).permute(0, 3, 1, 2)[:, :, :-1]; lr = s[:, :, :128]
    g = torch.Generator(device=dev).manual_seed(seed); y = torch.randn(s[:, :, 80:].shape, generator=g, device=dev); k = torch.tensor([12], device=dev)
    f = lambda y, a: (1 - guide) * net(y, a, None, sr_values=k) + guide * net(y, a, lr, sr_values=k)
    ts = torch.linspace(0, 1, steps + 1, device=dev)
    for i in range(steps):                          # midpoint rule
        h = ts[i + 1] - ts[i]; y = y + h * f(y + h / 2 * f(y, ts[i]), ts[i] + h / 2)
    o = torch.cat([lr, y[:, :, 48:]], 2); o = torch.nn.functional.pad(o, [0, 0, 0, 1])
    o = tr.invert(torch.view_as_complex(o.permute(0, 2, 3, 1).contiguous())).reshape(-1).cpu().numpy(); return np.pad(o, (0, max(0, n - len(o))))[:n]

def split(x, cut=5400):
    h = M.lowpass_taps(cut); n = len(h) // 2; return x - np.convolve(x, h)[n:n + len(x)]

def add_highs(m, x, amount):
    """x in -1 to 1. Long sound is done in overlapping 8 s pieces."""
    n, step, ov = len(x), 352800, 22050; out = np.zeros(n); w = np.zeros(n)
    for a in range(0, n, step):
        b = min(n, a + step + ov); p = np.ones(b - a); r = min(ov, b - a)
        if a: p[:r] = np.linspace(0, 1, r)
        if b < n: p[-ov:] = np.linspace(1, 0, ov)
        out[a:b] += highs(m, x[a:b]) * p; w[a:b] += p
    return x + amount * split(out / np.maximum(w, 1e-6))

def level(x, a, b, rate=44100):
    f = np.abs(np.fft.rfft(x * np.hanning(len(x)))) ** 2; q = np.fft.rfftfreq(len(x), 1 / rate); return 10 * np.log10(f[(q >= a) & (q < b)].mean() + 1e-12)

def voice(m, x, amount=.8, most=-20.):
    """Highs are held at least 20 dB under the 1-3 kHz band: hiss in the 8-bit original would otherwise turn into lisping."""
    h = add_highs(m, x, 1.) - x; over = level(x + h, 6000, 14000) - level(x, 1000, 3000) - most
    return x + h * amount * 10 ** (-max(0., over) / 20)

VOICES = ('INF', 'JEEP', 'HEAVY', 'TNK', 'LED', 'CONST', 'OIL', 'PL', 'VOICE', 'CRY')

def rewrite(src, dst, m, amount):
    d = src.read_bytes(); i = d.index(b'ledo'); head = d[:d.index(b'data', i) + 8]; ch = int.from_bytes(d[22:24], 'little')
    x = np.frombuffer(d, '<i2', offset=len(head)).reshape(-1, ch) / 32768; mid = x.mean(1); h = voice(m, mid, amount) - mid
    y = np.clip(np.round((x + h[:, None]) * 32768), -32768, 32767).astype('<i2').tobytes(); t = dst.with_suffix('.tmp'); t.write_bytes(head + y); t.replace(dst)

def main():
    ap = argparse.ArgumentParser(description=__doc__); ap.add_argument('--in', dest='src', default='build/hd'); ap.add_argument('--out', default='build/hd')
    ap.add_argument('--universr', default='build/ai/universr'); ap.add_argument('--amount', type=float, default=.8); ap.add_argument('--only', default=''); a = ap.parse_args()
    s, o = Path(a.src), Path(a.out); files = [p for p in sorted((s / 'sound').glob('*.WAV')) if p.stem.rstrip('0123456789') in VOICES] + sorted((s / 'films').glob('*.wav'))
    if a.only: files = [p for p in files if p.stem.upper() in a.only.upper().split(',')]
    if not files: sys.exit('ai_voice: run make_sound.py first')
    m = load(a.universr, 'cuda' if torch.cuda.is_available() else 'cpu')
    for i, p in enumerate(files):
        M.progress(100 * i // len(files), p.name); q = o / p.relative_to(s); q.parent.mkdir(parents=True, exist_ok=True); rewrite(p, q, m, a.amount)
    M.progress(100, 'done')

if __name__ == '__main__': main()
