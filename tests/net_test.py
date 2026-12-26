"""Network test on one PC: starts a host and one or more joining copies on 127.0.0.1 and compares their game state tick by tick.
python tests/net_test.py EXE GAMEDIR OUTDIR [--clients N] [--map 2ISLAND.MAP] [--ms 60000] [--play 40] [--evil TICK] [--leave MS] [--hostleave MS] [--address] [--kill MS] [--stall FROM_MS FOR_MS] [--fuzz] [--pictures] [--wait N: the host expects N more players, so the lobby stays open for 40 s] [--first 129] [--ai N] [--speed 10] [--hd DIR] [--extra SCRIPTFILE]"""
import argparse, os, re, subprocess, sys, time
p = argparse.ArgumentParser(); p.add_argument('exe'); p.add_argument('game'); p.add_argument('out')
p.add_argument('--clients', type=int, default=1); p.add_argument('--map', default='2ISLAND.MAP'); p.add_argument('--ms', type=int, default=60000); p.add_argument('--play', type=int, default=40)
p.add_argument('--evil', type=int); p.add_argument('--leave', type=int); p.add_argument('--hostleave', type=int); p.add_argument('--address', action='store_true'); p.add_argument('--extra'); p.add_argument('--first', default=''); p.add_argument('--port', default='47621'); p.add_argument('--hd'); p.add_argument('--pictures', action='store_true'); p.add_argument('--wait', type=int, default=0); p.add_argument('--stall', nargs=2, type=int); p.add_argument('--fuzz', action='store_true'); p.add_argument('--dump', type=int); p.add_argument('--kill', type=int); p.add_argument('--ai', type=int, default=0); p.add_argument('--speed', type=int)
o = p.parse_args(); out = os.path.abspath(o.out); os.makedirs(out, exist_ok=True)
look = [(60, 0, 640), (240, 4, 1152), (0, 3, 864), (144, 1, 768), (60, 2, 640), (30, 0, 640), (240, 3, 640), (120, 4, 640)]   # frame limit, art style, width
procs = []
for i in range(o.clients + 1):
    d = os.path.join(out, 'pc%d' % i); os.makedirs(d, exist_ok=True); fps, style, width = look[i]
    s = ['100 hold 27 1', '2500 hold 27 0', '2600 set 5=%d' % style, '2600 set 28=1']
    if i == 1: s += ['2700 set 18=0', '2700 set 15=0', '2700 set 30=0']           # one copy without music, sound effects and smooth movement
    if i == 0 and o.first:           # a single-player mission before the network game
        s += ['3000 cmd %s' % o.first, '5000 pmove 563 446', '5200 down', '5400 up', '14000 key 79', '14600 pmove 480 440', '15000 down', '15200 up', '18000 key 13', '20500 key 27', '23000 cmd 113']
    else: s.append('3000 cmd 113')
    for k in range(5): s.append('%d gshot %s' % (12000 + k * (o.ms - 14000) // 5, os.path.join(d, 'shot%d.bmp' % k).replace('\\', '/')))
    if o.leave and i == o.clients: s += ['%d key 79' % (o.leave - 1000), '%d shot %s/leave.bmp' % (o.leave - 300, d.replace('\\', '/')), '%d pmove 480 440' % (o.leave - 200), '%d down' % o.leave, '%d up' % (o.leave + 200)]
    if o.hostleave and i == 0: s += ['%d key 79' % (o.hostleave - 1000), '%d pmove 480 440' % (o.hostleave - 200), '%d down' % o.hostleave, '%d up' % (o.hostleave + 200)]
    if o.extra: s += [l for l in open(o.extra).read().split('\n') if l]
    s.append('%d quit' % o.ms); s.sort(key=lambda l: int(l.split()[0])); open(os.path.join(d, 'script.txt'), 'w').write('\n'.join(s) + '\n')
    e = dict(os.environ, LEDWARS_USERDIR=d, LEDWARS_DIR=os.path.abspath(o.game), LEDWARS_SCRIPT=os.path.join(d, 'script.txt'), LEDWARS_LOG=os.path.join(d, 'log.txt'), LEDWARS_FPS=str(fps), LEDWARS_WIDTH=str(width), LEDWARS_NETBIND='127.0.0.1', LEDWARS_NETPORT=o.port, LEDWARS_NETHASH='1', LEDWARS_NETPLAY=str(o.play), LEDWARS_NETADDR='127.0.0.1')
    if o.pictures: e['LEDWARS_NETSHOTS'] = d
    if o.address: e['LEDWARS_NETASK'] = '127.0.0.1'
    e['LEDWARS_NETTEST'] = 'host %d %s' % (o.clients + o.wait, o.map) if i == 0 else 'address' if o.address else 'join'
    if o.ai: e['LEDWARS_NETAI'] = str(o.ai)
    if o.speed: e['LEDWARS_NETSPEED'] = str(o.speed)
    if o.dump is not None: e['LEDWARS_NETDUMP'] = '%d %s' % (o.dump, os.path.join(d, 'units.bin'))
    if o.hd: e['LEDWARS_HDDIR'] = os.path.abspath(o.hd)
    if o.evil and i == o.clients: e['LEDWARS_NETEVIL'] = str(o.evil)
    procs.append(subprocess.Popen([os.path.abspath(o.exe)], env=e)); time.sleep(0.3)
end = time.time() + o.ms / 1000 + 25
if o.stall:                                          # freeze the last copy for a while, as a dragged window or a busy PC would
    import ctypes; nt = ctypes.WinDLL('ntdll'); h = ctypes.c_void_p(int(procs[-1]._handle)); time.sleep(o.stall[0] / 1000); nt.NtSuspendProcess(h); time.sleep(o.stall[1] / 1000); nt.NtResumeProcess(h); print('froze the last copy for %d ms' % o.stall[1])
if o.fuzz:
    time.sleep(7); m = re.search(r'data (\w{8})', open(os.path.join(out, 'pc0', 'log.txt'), errors='replace').read())
    subprocess.run([sys.executable, os.path.join(os.path.dirname(os.path.abspath(__file__)), 'net_fuzz.py'), o.port, m[1] if m else '0'])
if o.kill: time.sleep(o.kill / 1000); procs[-1].kill(); print('killed the last copy')
for q in procs:
    try: print('pid', q.pid, 'exit', q.wait(max(1, end - time.time())))
    except subprocess.TimeoutExpired: q.kill(); print('pid', q.pid, 'STOPPED: did not end by itself')
runs = []
for i in range(o.clients + 1):
    log = open(os.path.join(out, 'pc%d' % i, 'log.txt'), errors='replace').read(); h = {}; game = 1
    for m in re.finditer(r'nethash (\d+) (.*) width', log): game += m[1] == '0' and (game, 0) in h; h.setdefault((game, int(m[1])), m[2])
    runs.append(h); print('pc%d: %d ticks, last %s, units/buildings at end: %s' % (i, len(h), max(h, default=None), h[max(h)].split(' n ')[1] if h else None))
    for l in log.split('\n'):
        if 'net' in l and 'nethash' not in l or 'FATAL' in l or 'exception' in l: print('   ', l[:170])
bad = 0
for i in range(1, len(runs)):
    both = sorted(set(runs[0]) & set(runs[i])); diff = [t for t in both if runs[0][t] != runs[i][t]]; bad += len(diff) or not both
    print('pc0 and pc%d: %d common ticks, %d differ' % (i, len(both), len(diff)))
    if diff: t = diff[0]; print('  first at', t, '\n   ', runs[0][t], '\n   ', runs[i][t])
print('distinct states seen:', len(set(runs[0].values()))); sys.exit(bad != 0)
