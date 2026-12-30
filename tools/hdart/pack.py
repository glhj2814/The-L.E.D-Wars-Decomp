"""Writes art.pack (docs/hdart_format.md) with its own BC3 and BC5 encoders, and decodes them again to measure the loss."""
import os, struct
import numpy as np, torch

def whole(p):                                     # sides filled up to whole blocks of 4 with the last pixels
    h, w = -p.shape[0] % 4, -p.shape[1] % 4
    return np.pad(p, ((0, h), (0, w), (0, 0)), 'edge') if h or w else p

def _blocks(x):                                   # H,W,C -> blocks,16,C
    H, W, C = x.shape
    return x.reshape(H // 4, 4, W // 4, 4, C).permute(0, 2, 1, 3, 4).reshape(-1, 16, C)

def _bc4(a):                                      # blocks,16 (0..255 float) -> bytes blocks,8 and the decoded values
    hi = a.amax(1).round(); lo = a.amin(1).round()
    k = torch.round((hi[:, None] - a) / (hi - lo).clamp(min=1)[:, None] * 7).clamp(0, 7).long()
    k[hi == lo] = 0
    code = torch.where(k == 0, 0, torch.where(k == 7, 1, k + 1))
    bits = (code << (3 * torch.arange(16, device=a.device))).sum(1)
    out = torch.cat([hi[:, None].long(), lo[:, None].long(), (bits[:, None] >> (8 * torch.arange(6, device=a.device))) & 255], 1)
    dec = hi[:, None] + (lo - hi)[:, None] * k / 7
    return out.to(torch.uint8), dec

def _to565(c):
    q = torch.stack([torch.round(c[:, 0] * 31 / 255).clamp(0, 31), torch.round(c[:, 1] * 63 / 255).clamp(0, 63),
                     torch.round(c[:, 2] * 31 / 255).clamp(0, 31)], 1).long()
    r, g, b = q.unbind(1)
    full = torch.stack([(r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2)], 1).float()
    return (r << 11) | (g << 5) | b, full

def _fit(p, w, e0, e1):                           # indices and error for two endpoints
    v0, f0 = _to565(e0); v1, f1 = _to565(e1)
    pal = torch.stack([f0, f1, (2 * f0 + f1) / 3, (f0 + 2 * f1) / 3], 1)
    d = ((p[:, :, None] - pal[:, None]) ** 2).sum(-1)
    best, idx = d.min(2)
    return (best * w).sum(1), idx, v0, v1, pal

def _bc1(p, w):                                   # blocks,16,3 and pixel weights
    ws = w.sum(1, keepdim=True)
    mean = (p * w[..., None]).sum(1) / ws
    q = p - mean[:, None]
    cov = torch.einsum('bi,bij,bik->bjk', w, q, q)
    axis = q[torch.arange(len(p), device=p.device), (q ** 2).sum(-1).mul(w).argmax(1)] + 1e-3
    for _ in range(6):
        axis = torch.einsum('bjk,bk->bj', cov, axis); axis = axis / axis.norm(dim=1, keepdim=True).clamp(min=1e-6)
    t = torch.einsum('bij,bj->bi', q, axis)
    e0 = (mean + axis * t.amax(1, keepdim=True)).clamp(0, 255); e1 = (mean + axis * t.amin(1, keepdim=True)).clamp(0, 255)
    err, idx, v0, v1, pal = _fit(p, w, e0, e1)
    share = torch.tensor([1., 0., 2 / 3, 1 / 3], device=p.device)
    for _ in range(3):                            # least squares on the chosen indices, kept only where better
        a = share[idx]; b = 1 - a
        aa = (w * a * a).sum(1); bb = (w * b * b).sum(1); ab = (w * a * b).sum(1)
        ax = torch.einsum('bi,bij->bj', w * a, p); bx = torch.einsum('bi,bij->bj', w * b, p)
        det = aa * bb - ab * ab
        ok = det.abs() > 1e-4; det = torch.where(ok, det, 1.)
        n0 = torch.where(ok[:, None], (ax * bb[:, None] - bx * ab[:, None]) / det[:, None], e0).clamp(0, 255)
        n1 = torch.where(ok[:, None], (bx * aa[:, None] - ax * ab[:, None]) / det[:, None], e1).clamp(0, 255)
        r = _fit(p, w, n0, n1); better = r[0] < err
        err = torch.where(better, r[0], err); idx = torch.where(better[:, None], r[1], idx)
        v0 = torch.where(better, r[2], v0); v1 = torch.where(better, r[3], v1); pal = torch.where(better[:, None, None], r[4], pal)
        e0 = torch.where(better[:, None], n0, e0); e1 = torch.where(better[:, None], n1, e1)
    dec = torch.gather(pal, 1, idx[..., None].expand(-1, -1, 3))
    swap = v0 < v1                                # keep colour0 >= colour1: some readers care
    v0, v1 = torch.where(swap, v1, v0), torch.where(swap, v0, v1)
    idx = torch.where(swap[:, None], idx ^ 1, idx)
    idx = torch.where((v0 == v1)[:, None], 0, idx)
    bits = (idx << (2 * torch.arange(16, device=p.device))).sum(1)
    out = torch.stack([v0 & 255, v0 >> 8, v1 & 255, v1 >> 8, bits & 255, (bits >> 8) & 255, (bits >> 16) & 255, (bits >> 24) & 255], 1)
    return out.to(torch.uint8), dec

def bc3(b):
    """blocks,16,4 float -> bytes, decoded blocks"""
    a, ad = _bc4(b[..., 3])
    c, cd = _bc1(b[..., :3], b[..., 3] / 255 + .02)
    return torch.cat([a, c], 1).cpu().numpy().tobytes(), torch.cat([cd, ad[..., None]], 2)

def bc5(b):
    """blocks,16,2 float -> bytes, decoded blocks"""
    r, rd = _bc4(b[..., 0]); g, gd = _bc4(b[..., 1])
    return torch.cat([r, g], 1).cpu().numpy().tobytes(), torch.stack([rd, gd], 2)

class Pack:
    """keys: list of (kind, id, w, h) for every picture; names: list of PCX names; scale: how many times larger the pictures are."""
    def __init__(self, path, keys, names, dev, scale=4):
        self.path, self.tmp, self.dev, self.scale = str(path), str(path) + '.tmp', dev, scale
        self.keys = sorted(keys); self.entries = {}
        self.names = b''.join(n.encode('ascii') + b'\0' for n in names)
        self.f = open(self.tmp, 'wb')
        self.f.write(bytes(32 + 32 * len(self.keys))); self.f.write(self.names)
        self.queue = []; self.queued = 0
        self.err = {0: [0., 0.], 1: [0., 0.], 2: [0., 0.], 'mask': [0., 0.]}

    def _put(self, data):
        self.f.write(bytes(-self.f.tell() % 16)); at = self.f.tell(); self.f.write(data); return at

    def add(self, kind, ident, rgba, mask=None):
        """rgba: H,W,4 uint8 (scale times the size). mask: H,W,2 uint8 (team, shadow) or None. Encoded in large groups."""
        if mask is not None and not mask.any(): mask = None
        assert rgba.shape[0] % self.scale == 0 and rgba.shape[1] % self.scale == 0
        self.queue.append((kind, ident, np.ascontiguousarray(whole(rgba)), None if mask is None else np.ascontiguousarray(whole(mask)), rgba.shape[1] // self.scale, rgba.shape[0] // self.scale))
        self.queued += rgba.shape[0] * rgba.shape[1]
        if self.queued >= 1 << 21: self.flush()

    def _encode(self, pics, coder, C):
        """Several pictures in one go: -> per picture (bytes, error sum, count)."""
        src = torch.cat([_blocks(torch.from_numpy(p).to(self.dev).float()) for p in pics])
        parts = [coder(src[i:i + 65536]) for i in range(0, len(src), 65536)]
        data = b''.join(p[0] for p in parts); dec = torch.cat([p[1] for p in parts])
        if C == 4:                                 # colour loss is measured where the picture can be seen
            seen = src[..., 3] > 127
            err = (((dec[..., :3] - src[..., :3]) ** 2).sum(-1) * seen).sum(1); n = seen.sum(1) * 3.
        else:
            err = ((dec - src) ** 2).sum((1, 2)); n = torch.full_like(err, 32.)
        err, n = err.double().cpu().numpy(), n.double().cpu().numpy()
        out = []; at = 0
        for p in pics:
            k = p.shape[0] * p.shape[1] // 16
            out.append((data[at * 16:(at + k) * 16], err[at:at + k].sum(), n[at:at + k].sum())); at += k
        return out

    def flush(self):
        if not self.queue: return
        cols = self._encode([q[2] for q in self.queue], bc3, 4)
        masked = [q[3] for q in self.queue if q[3] is not None]
        masks = iter(self._encode(masked, bc5, 2) if masked else [])
        for (kind, ident, rgba, mask, w, h), (data, err, n) in zip(self.queue, cols):
            e = self.err[kind]; e[0] += err; e[1] += n
            opaque = mask is None and bool((rgba[..., 3] == 255).all())
            col = self._put(data); msk = 0
            if mask is not None:
                data, err, n = next(masks); msk = self._put(data)
                e = self.err['mask']; e[0] += err; e[1] += n
            self.entries[kind, ident] = struct.pack('<HHHHIIQQ', kind, ident, w, h, int(opaque), 0, col, msk)
        self.queue = []; self.queued = 0

    def psnr(self):
        return {k: (10 * np.log10(255 ** 2 / max(e / n, 1e-9)) if n else None) for k, (e, n) in self.err.items()}

    def close(self):
        self.flush()
        missing = [k for k in self.keys if k[:2] not in self.entries]
        if missing: raise RuntimeError(f'{len(missing)} pictures were never made, first {missing[:4]}')
        self.f.seek(0)
        self.f.write(struct.pack('<8sIIIIII', b'LEDHDART', 1, self.scale, len(self.keys), 32 + 32 * len(self.keys), len(self.names), 0))
        for k in self.keys: self.f.write(self.entries[k[:2]])
        self.f.close(); os.replace(self.tmp, self.path)

def read(path):
    """For checks: {(kind, id): (rgba, mask or None)} as numpy, and the names."""
    d = open(path, 'rb').read()
    magic, ver, scale, count, noff, nsize, _ = struct.unpack_from('<8sIIIIII', d)
    assert magic == b'LEDHDART' and ver == 1
    idx = {}
    for i in range(count):
        kind, ident, w, h, flags, _, col, msk = struct.unpack_from('<HHHHIIQQ', d, 32 + 32 * i)
        idx[kind, ident] = (w * scale, h * scale, col, msk)
    return d, idx, d[noff:noff + nsize].decode().split('\0')[:-1]

def decode(d, entry):
    w, h, col, msk = entry; W, H = -(-w // 4) * 4, -(-h // 4) * 4
    def bc4(b):
        a0 = b[:, 0].astype(float); a1 = b[:, 1].astype(float)
        bits = sum(b[:, 2 + i].astype(np.uint64) << np.uint64(8 * i) for i in range(6))
        code = np.stack([(bits >> np.uint64(3 * i)) & np.uint64(7) for i in range(16)], 1).astype(int)
        six = a0 <= a1
        pal = np.stack([a0, a1] + [np.where(six, ((5 - i) * a0 + i * a1) / 5 if i < 5 else 0, ((7 - i) * a0 + i * a1) / 7) for i in range(1, 7)], 1)
        pal[six, 7] = 255
        return np.take_along_axis(pal, code, 1)
    def img(v): C = v.shape[2]; return v.reshape(H // 4, W // 4, 4, 4, C).transpose(0, 2, 1, 3, 4).reshape(H, W, C)[:h, :w]
    b = np.frombuffer(d, np.uint8, W * H, col).reshape(-1, 16)
    c0 = b[:, 8] | (b[:, 9].astype(int) << 8); c1 = b[:, 10] | (b[:, 11].astype(int) << 8)
    def rgb(v): r, g, bl = v >> 11, (v >> 5) & 63, v & 31; return np.stack([(r << 3) | (r >> 2), (g << 2) | (g >> 4), (bl << 3) | (bl >> 2)], 1).astype(float)
    f0, f1 = rgb(c0.astype(int)), rgb(c1.astype(int))
    pal = np.stack([f0, f1, (2 * f0 + f1) / 3, (f0 + 2 * f1) / 3], 1)
    bits = b[:, 12:16].astype(np.uint32); bits = bits[:, 0] | (bits[:, 1] << 8) | (bits[:, 2] << 16) | (bits[:, 3] << 24)
    idx = np.stack([(bits >> np.uint32(2 * i)) & 3 for i in range(16)], 1).astype(int)
    col_ = np.take_along_axis(pal, idx[..., None], 1)
    rgba = np.clip(img(np.concatenate([col_, bc4(b[:, :8])[..., None]], 2)) + .5, 0, 255).astype(np.uint8)
    mask = None
    if msk:
        m = np.frombuffer(d, np.uint8, W * H, msk).reshape(-1, 16)
        mask = np.clip(img(np.stack([bc4(m[:, :8]), bc4(m[:, 8:])], 2)) + .5, 0, 255).astype(np.uint8)
    return rgba, mask
