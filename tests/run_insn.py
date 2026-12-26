"""Compares translated instructions with the processor: python tests/run_insn.py LED.exe OUTDIR
Run it where cl is the 32-bit x86 compiler ("x86 Native Tools" prompt). Without a game, use the program that tests/standin.py writes."""
import os, re, subprocess, sys
exe, out = map(os.path.abspath, sys.argv[1:3]); top = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); os.makedirs(out, exist_ok=True)
r = subprocess.run([sys.executable, '-B', os.path.join(top, 'tools', 'recomp', 'recomp.py'), exe, out, '--insn-tests'], capture_output=True, text=True); print('\n'.join(l for l in r.stdout.split('\n') if not l.startswith('flags')), r.stderr)
if r.returncode: sys.exit(1)
test = os.path.join(out, 'insn_test.exe')
r = subprocess.run(['cl', '-nologo', '-O1', '-MT', '-W1', '-I' + os.path.join(top, 'src'), '-I' + out, '-Fo' + out + os.sep, '-Fe' + test, os.path.join(top, 'tests', 'insn_test.c'), os.path.join(top, 'src', 'fpu.c'), '-link', '-BASE:0x10000000', '-DYNAMICBASE:NO', '-FIXED', '-SAFESEH:NO'], capture_output=True, text=True)
if r.returncode: print(r.stdout, r.stderr); sys.exit(1)
ps = [subprocess.Popen([test, exe, str(k), '8'], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True) for k in range(8)]; bad = runs = 0
for k, p in enumerate(ps):
    try: text = p.communicate(timeout=100)[0]
    except subprocess.TimeoutExpired: p.kill(); text = p.communicate()[0] + 'did not end'
    m = re.search(r'runs (\d+), skipped \d+, FAILED (\d+)', text); runs += int(m[1]) if m else 0
    if p.returncode or not m or m[2] != '0': bad += 1; print('part %d, exit %s\n%s' % (k, p.returncode, '\n'.join(text.split('\n')[:40] + text.split('\n')[-3:])))
print('%d comparisons, %d of 8 parts failed' % (runs, bad)); sys.exit(bad != 0)
