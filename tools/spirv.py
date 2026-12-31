"""Makes src/spirv.h, the shaders of the Vulkan renderer, from the same text that Direct3D uses (src/hlsl_frame.h, src/hlsl_art.h, src/modern.h).
Only needed after a change of those files; players build with the finished src/spirv.h.
    python tools/spirv.py --dxc path/to/dxc.exe [--cl cl]     needs Microsoft's DirectX Shader Compiler and a C compiler
    python tools/spirv.py --check                             tells whether src/spirv.h still belongs to the shaders; needs neither"""
import argparse, ast, hashlib, os, re, struct, subprocess, sys, tempfile
SRC = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'src')
OUT = os.path.join(SRC, 'spirv.h')
SHADERS = [('shader', 'vs', 'vs'), ('shader', 'ps_pal', 'ps'), ('shader', 'ps_hd', 'ps'), ('shader', 'ps_out', 'ps'),
           ('code', 'vs_art', 'vs'), ('code', 'vs_cell', 'vs'), ('code', 'vs_full', 'vs'),
           ('code', 'ps_art', 'ps'), ('code', 'ps_film', 'ps'), ('code', 'ps_over', 'ps'), ('code', 'ps_modern', 'ps')]
CHANGES = [  # what Vulkan has to be told: the constants come with the commands, and the second colour of a pixel is for mixing
    ('cbuffer C:register(b0){float4 a,m,h;};', 'struct K_{float4 a,m,h;};[[vk::push_constant]] K_ k_; static float4 a=k_.a,m=k_.m,h=k_.h;'),
    ('cbuffer C:register(b1){float2 size;uint base;uint scene;float3 gain;float look;};', 'struct K_{float2 size;uint base;uint scene;float3 gain;float look;};[[vk::push_constant]] K_ k_; static float2 size=k_.size; static uint base=k_.base,scene=k_.scene; static float3 gain=k_.gain; static float look=k_.look;'),
    ('struct O{float4 c:SV_Target0;float4 k:SV_Target1;};', 'struct O{[[vk::location(0),vk::index(0)]] float4 c:SV_Target0;[[vk::location(0),vk::index(1)]] float4 k:SV_Target1;};')]

def digest():
    h = hashlib.sha256()
    for n in ('hlsl_frame.h', 'hlsl_art.h', 'modern.h'): h.update(open(os.path.join(SRC, n), 'rb').read().replace(b'\r\n', b'\n'))
    return h.hexdigest()

def text(cl, name):
    header = 'hlsl_frame.h' if name == 'shader' else 'hlsl_art.h'
    with tempfile.TemporaryDirectory() as d:
        c = os.path.join(d, 'x.c'); open(c, 'w').write('#include "%s"\n' % header)
        s = subprocess.run([cl, '/nologo', '/EP', '/I' + SRC, c], capture_output=True, text=True).stdout
    s = s[s.index('static const char %s[]' % name):]
    out = ''.join(ast.literal_eval(t) for t in re.findall(r'"(?:[^"\\\n]|\\.)*"', s))
    for a, b in CHANGES: out = out.replace(a, b)
    return out

def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('--dxc'); p.add_argument('--cl', default='cl'); p.add_argument('--check', action='store_true'); a = p.parse_args()
    if a.check:
        ok = digest() in open(OUT).read(2000); print('src/spirv.h is up to date' if ok else 'the shaders have changed: run tools/spirv.py --dxc ...'); return 0 if ok else 1
    if not a.dxc: p.error('--dxc is needed')
    o = ['/* Made by tools/spirv.py from hlsl_frame.h, hlsl_art.h and modern.h: do not change by hand. The same shaders as in Direct3D, as SPIR-V for Vulkan.',
         '   SHA-256 of the sources: %s */' % digest()]
    with tempfile.TemporaryDirectory() as d:
        for name in ('shader', 'code'): open(os.path.join(d, name + '.hlsl'), 'w').write(text(a.cl, name))
        for name, entry, kind in SHADERS:
            f = os.path.join(d, 'x.spv'); cmd = [a.dxc, '-spirv', '-fspv-target-env=vulkan1.1', '-fvk-use-dx-layout', '-fvk-s-shift', '20', '0', '-HV', '2018', '-O3', '-T', kind + '_6_0', '-E', entry, '-Fo', f, os.path.join(d, name + '.hlsl')]
            if kind == 'vs': cmd.insert(1, '-fvk-invert-y')
            r = subprocess.run(cmd, capture_output=True, text=True)
            if r.returncode: print(entry, r.stderr[:3000]); return 1
            if 'warning' in r.stderr: print(entry, r.stderr[:600])
            b = open(f, 'rb').read(); w = struct.unpack('<%dI' % (len(b) // 4), b); print('%-10s %6d bytes' % (entry, len(b)))
            o.append('static const uint32_t %s_%s[] = {' % ('spv_frame' if name == 'shader' else 'spv', entry))
            o += [','.join('0x%x' % x if x > 9 else str(x) for x in w[i:i + 32]) + ',' for i in range(0, len(w), 32)]; o.append('};')
    open(OUT, 'w', newline='\n').write('\n'.join(o) + '\n'); return 0
sys.exit(main())
