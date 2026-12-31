"""python tests/join_test.py JOIN_TEST_EXE: src/join.c against a pretend router on 127.0.0.1. Nothing leaves this PC."""
import os, re, socket, struct, subprocess, sys, threading
exe = os.path.abspath(sys.argv[1]); bad = subprocess.run([exe, 'codes']).returncode
SERVICE = 'urn:schemas-upnp-org:service:WANIPConnection:1'
def run(name, state, upnp=True, address='203.0.113.7', refuse=(), lease_error=False, port=None, code=True, ask=None):
    """refuse: (public port, error) pairs, port 0 for every port. ask: the host presses the button, and the stand-in for Google and Cloudflare answers (1) or not (0)"""
    global bad
    stop = threading.Event(); opened = {}; calls = []; udp = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); udp.bind(('127.0.0.1', 0)); web = socket.create_server(('127.0.0.1', 0)); pmp = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); pmp.bind(('127.0.0.1', 0)); stun = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); stun.bind(('127.0.0.1', 0)); asked = []
    for s in (udp, web, pmp, stun): s.settimeout(0.1)
    def finder():
        while not stop.is_set():
            try: d, a = udp.recvfrom(2000)
            except OSError: continue
            if upnp and b'InternetGatewayDevice:1' in d: udp.sendto(b'HTTP/1.1 200 OK\r\nST: x\r\nLOCATION: http://127.0.0.1:%d/d.xml\r\n\r\n' % web.getsockname()[1], a)
    def helper():
        while not stop.is_set():
            try: d, a = stun.recvfrom(2000)
            except OSError: continue
            asked.append(d); x = struct.unpack('>I', socket.inet_aton('203.0.113.7'))[0] ^ 0x2112a442
            if ask: stun.sendto(b'\1\1' + struct.pack('>H', 12) + d[4:20] + struct.pack('>HHBBHI', 0x20, 8, 0, 1, 1234, x), a)
    def answer(s):
        s.settimeout(2); d = b''
        while b'\r\n\r\n' not in d: d += s.recv(4096)
        h, b = d.split(b'\r\n\r\n', 1); m = re.search(rb'(?i)content-length: *(\d+)', h)
        while m and len(b) < int(m[1]): b += s.recv(4096)
        t = b.decode(); get = lambda k: (re.search('<%s>([^<]*)<' % k, t) or [0, ''])[1]; status, body = 200, ''
        if h.startswith(b'GET /d.xml'): body = '<root><service><serviceType>%s</serviceType><controlURL>/c</controlURL></service></root>' % SERVICE
        elif b'#GetExternalIPAddress' in h: body = '<NewExternalIPAddress>%s</NewExternalIPAddress>' % address
        elif b'#AddPortMapping' in h:
            p = int(get('NewExternalPort')); e = next((x for q, x in refuse if q in (0, p)), 725 if lease_error and get('NewLeaseDuration') != '0' else 0); calls.append((p, get('NewProtocol'), get('NewInternalPort'), get('NewInternalClient'), e))
            if e: status, body = 500, '<errorCode>%d</errorCode>' % e
            else: opened[p] = 1
        elif b'#DeletePortMapping' in h: opened.pop(int(get('NewExternalPort')), 0); calls.append(('closed', get('NewProtocol')))
        s.sendall(('HTTP/1.1 %d X\r\nContent-Length: %d\r\n\r\n%s' % (status, len(body), body)).encode()); s.close()
    def server():
        while not stop.is_set():
            try: s, a = web.accept()
            except OSError: continue
            try: answer(s)
            except OSError: s.close()
    ts = [threading.Thread(target=f, daemon=True) for f in (finder, server, helper)]; [t.start() for t in ts]
    r = subprocess.run([exe, str(udp.getsockname()[1]), str(pmp.getsockname()[1]), str(stun.getsockname()[1])] + (['ask'] if ask is not None else []), capture_output=True, text=True, timeout=60); stop.set(); [t.join() for t in ts]; [s.close() for s in (udp, web, pmp, stun)]
    m = (list(re.finditer(r'state (\d) port (\d+) code (\S+)', r.stdout)) or [None])[-1]; wrong = []
    if bool(asked) != (ask is not None): wrong.append('the server on the internet was asked %d times' % len(asked))
    if any(len(d) != 20 or d[:8] != b'\0\1\0\0\x21\x12\xa4\x42' for d in asked): wrong.append('more than the bare question was sent')
    if '203.0.113.7' in r.stdout + r.stderr or '192.168.' in r.stdout + r.stderr: wrong.append('an address is in the log')
    if r.returncode or not m: wrong.append('the program failed')
    if not m: pass
    elif int(m[1]) != state: wrong.append('state %s, not %d' % (m[1], state))
    elif port and int(m[2]) != port: wrong.append('port %s, not %d' % (m[2], port))
    elif (m[3] != 'none') != code: wrong.append('code ' + m[3])
    if opened: wrong.append('a port stayed open: %s' % opened)
    if any(c[0] != 'closed' and c[1:4] != ('TCP', '47621', '127.0.0.1') for c in calls): wrong.append('asked for something else: %s' % calls)
    print('%-44s %s' % (name, 'good' if not wrong else 'FAILED: ' + '; '.join(wrong) + '\n' + r.stdout + r.stderr)); bad |= bool(wrong)
OPEN, BY_HAND, SHARED, NO_ANSWER = 2, 3, 4, 5
run('the router opens the port', OPEN, port=47621)
run('port taken by another PC: the next one', OPEN, refuse=[(47621, 718)], port=47622)
run('a router that knows no time limit', OPEN, lease_error=True, port=47621)
run('a router that refuses', BY_HAND, refuse=[(0, 606)], port=47621)
run('an address shared by the provider', SHARED, address='100.64.1.2', code=False)
run('a second router in front', SHARED, address='192.168.0.9', code=False)
run('no router answers', NO_ANSWER, upnp=False, code=False)
run('the host asks for the address', BY_HAND, upnp=False, ask=1, port=47621)
run('the host asks, nobody answers', NO_ANSWER, upnp=False, ask=0, code=False)
print('join codes:', 'FAILED' if bad else 'all good'); sys.exit(bad != 0)
