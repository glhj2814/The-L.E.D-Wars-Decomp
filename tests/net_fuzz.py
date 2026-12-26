"""Sends damaged traffic to a game hosted on this PC (127.0.0.1 only): python tests/net_fuzz.py PORT DATASUM
With "host" as the second argument it plays a host that sends damaged messages to whoever joins."""
import random, socket, struct, sys, time
port = int(sys.argv[1]); R = random.Random(7); at = ('127.0.0.1', port); MAGIC = 0x4e44454c; stat = {}
def conn():
    for _ in range(40):
        try: s = socket.create_connection(at, 1); s.settimeout(0.05); return s
        except OSError: time.sleep(0.25)
    return None
def frame(kind, body, to=0, frm=0, n=None): return struct.pack('<HHII', len(body) if n is None else n, kind, frm, to) + body
if sys.argv[2:] == ['host']:
    l = socket.socket(); l.bind(at); l.listen(1); l.settimeout(20); c, _ = l.accept(); c.settimeout(5); R = random.Random(); print('fuzz host: hello', c.recv(100).hex())
    c.sendall(frame(2, struct.pack('<I', 2), 2, 1)); time.sleep(0.5); n = 0; w = lambda k: R.randrange(k); name = lambda k: R.randbytes(k)
    try:
        for n in range(4000):
            t = R.choice([0x65, 0x66, 0x68, 0x69]); b = struct.pack('<I', t)
            if t == 0x65: b += name(12) + struct.pack('<III', w(9), w(8), 1 + w(8))
            if t == 0x66: b += R.randbytes(32) + name(96) + struct.pack('<8H', *[w(4) for _ in range(8)]) + struct.pack('<HH', w(8), 1 + w(8))
            if t == 0x68: b += struct.pack('<HH', w(8), w(4))
            if t == 0x69: b += (R.choice([b'2ISLAND.MAP', b'a' * 25 + b'.map', b'NOTHERE.map', b'']) + bytes(32))[:32]
            c.sendall(frame(4, b, 2, 1)); c.sendall(frame(5, struct.pack('<I', w(256)), 0, w(9) + 3)[:0]); time.sleep(0.002)
        c.sendall(frame(4, struct.pack('<II', 0x6a, 1), 0, 1)); time.sleep(3)
    except OSError as e: print('fuzz host: cut off after', n, e)
    print('fuzz host: sent', n + 1, 'messages'); sys.exit()
u = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
s = conn(); print('fuzz: host found' if s else 'fuzz: no host'); s and s.close()
def pull(s):
    try: return s.recv(4096)
    except OSError: return b''
start = time.time(); i = 0
while time.time() - start < 14:
    i += 1; u.sendto(R.randbytes(R.randrange(0, 200)), at); u.sendto(struct.pack('<III', MAGIC, 1, 1) + R.randbytes(R.choice([84, 83, 85, 0])), at)
    s = conn()
    if not s: break
    how = R.randrange(6)
    try:
        if how == 0: s.sendall(R.randbytes(R.randrange(1, 9000)))
        elif how == 1: s.sendall(frame(1, struct.pack('<III', MAGIC, R.choice([0, 1, 2]), R.getrandbits(32)))); how = 'refused' if pull(s)[2:4] == b'\x03\x00' else 'cut'
        elif how == 2: s.sendall(frame(4, struct.pack('<I', R.randrange(256)) + R.randbytes(R.randrange(200))))
        elif how == 3: s.sendall(frame(1, b'x' * 12, n=65535) + R.randbytes(20000))
        elif how == 4: s.sendall(struct.pack('<H', 12)); time.sleep(0.02)
        else:                                        # a correct hello, learnt from nobody: the checksum is given on the command line
            s.sendall(frame(1, struct.pack('<III', MAGIC, 1, int(sys.argv[2], 16) if len(sys.argv) > 2 else 0))); w = pull(s)
            if w[2:4] == b'\x02\x00':
                how = 'inside'
                for _ in range(R.randrange(1, 5)):
                    t = R.choice([5, 0x64, 0x64, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6a, 0x6e, 0x6f, 0x70, R.randrange(0xc8, 0xe5)]); size = R.choice([0, 4, 8, 16, 20, 28, 36, 152, 2047, 2048]); s.sendall(frame(4, (struct.pack('<I', t) + R.randbytes(size))[:size], R.choice([0, 1, 2, 3, 99]), R.getrandbits(8)))
    except OSError: pass
    stat[how] = stat.get(how, 0) + 1
    if R.random() < 0.9: s.close()
print('fuzz: %d connections, by kind: %s' % (i, stat))
