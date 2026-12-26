"""Runs a 4x model over pictures. Weights are loaded as data only (weights_only), so a model file cannot run code."""
import numpy as np, torch
from spandrel import ModelLoader

class Upscaler:
    def __init__(self, path):
        self.dev = 'cuda' if torch.cuda.is_available() else 'cpu'
        sd = torch.load(path, map_location='cpu', weights_only=True)
        self.net = ModelLoader(device=self.dev).load_from_state_dict(sd).eval()
        if self.dev == 'cuda': self.net.half()

    @torch.inference_mode()
    def __call__(self, rgb, pad=16):
        x = np.pad(rgb, ((pad, pad), (pad, pad), (0, 0)), 'reflect' if min(rgb.shape[:2]) > pad else 'edge')
        t = torch.from_numpy(x.copy()).to(self.dev).permute(2, 0, 1)[None]; t = (t.half() if self.dev == 'cuda' else t.float()) / 255
        y = self.net(t)[0].float().clamp(0, 1).permute(1, 2, 0).cpu().numpy(); p = pad * 4
        return (y[p:-p, p:-p] * 255 + .5).astype(np.uint8)
