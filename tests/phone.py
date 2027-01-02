"""A pretended iPhone for tests/host.cpp, with the 'cryptography' package and plistlib as the second opinion.
usage: phone.py <host program> <work folder>"""
import hashlib, os, plistlib, socket, struct, subprocess, sys, threading, time
from cryptography.hazmat.primitives.asymmetric import x25519, ed25519, padding
from cryptography.hazmat.primitives.asymmetric.utils import Prehashed
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
from cryptography.exceptions import InvalidTag
import re
host, work = sys.argv[1:3]
HOME, KIND = ('127.0.0.1', socket.AF_INET) if os.environ.get('FOUR') else ('::1', socket.AF_INET6)    # FOUR: over IPv4, as through the car's hotspot
raw = lambda k: k.public_bytes(serialization.Encoding.Raw, serialization.PublicFormat.Raw)
sha = lambda *p: hashlib.sha512(b''.join(p)).digest()
hkdf = lambda key, salt, info: HKDF(hashes.SHA512(), 32, salt.encode(), info.encode()).derive(key)
label = lambda s: b'\0\0\0\0' + s.encode()
N = int(re.search(r'N_HEX\[\] = "(\w+)"', open(os.path.join(os.path.dirname(__file__), '../src/crypto.c')).read()).group(1), 16)
def tlv(*items):
    o = b''
    for t, v in items:
        while True:
            o += bytes([t, min(len(v), 255)]) + v[:255]; last, v = len(v) >= 255, v[255:]
            if not v: break
    return o
def untlv(b):
    o, i, last = {}, 0, None
    while i < len(b):
        t, n = b[i], b[i+1]; v = b[i+2:i+2+n]; i += 2+n
        o[t] = o[t]+v if last == t else v
        last = t if n == 255 else None
    return o
class Led:
    """The line of events of a phone that also takes what the car says to accessories: see src/guide.h"""
    def __init__(s, e): s.e = e; s.iap = b''; s.rest = []; s.out = None
    def __getattr__(s, n): return getattr(s.e, n)
    def one(s):
        m = s.e.message()
        if m[0].startswith('POST'):
            b = plistlib.loads(m[2])
            if b['type'] == 'iAPSendMessage': s.iap += b['params']['data']; return
        s.rest.append(m)
    def message(s):
        while not s.rest: s.one()
        return s.rest.pop(0)
    def packet(s, control, body=b'', session=10, kind=b'asyn'):
        b = bytes([0xff, 0x5a])+struct.pack('>H', len(body)+10 if body else 9)+bytes([control, s.seq, s.seen, session if body else 0]); b += bytes([-sum(b) & 255])
        if body: b += body+bytes([-sum(body) & 255])
        s.out.send(struct.pack('>I4sQ4sQI', 32+len(b), kind, 0, b'comm', 77, 0)+b, 100)
    def say(s, id, *parts):
        b = b''.join(struct.pack('>HH', 4+len(v), k)+v for k, v in parts); s.seq = s.seq+1 & 255; s.packet(0x40, struct.pack('>HHH', 0x4040, 6+len(b), id)+b)
    def heard(s):
        while True:
            if s.iap[:2] == b'\xff\x5a' and len(s.iap) >= 4 and len(s.iap) >= (n := struct.unpack('>H', s.iap[2:4])[0]):
                b, s.iap = s.iap[:n], s.iap[n:]; assert not sum(b[:9]) & 255 and not sum(b[9:]) & 255
                return b[4], b[5], b[9:-1]
            s.one()
    def told(s, id):
        t = b''
        while True:
            c, seq, b = s.heard(); assert c == 0x40
            if not b: continue
            s.seen = seq; t += b
            if len(t) >= struct.unpack('>H', t[2:4])[0]: break
        assert t[:2] == b'@@' and struct.unpack('>H', t[4:6])[0] == id, t[:6].hex()
        o, t = {}, t[6:]
        while t: n, k = struct.unpack('>HH', t[:4]); o[k] = t[4:n]; t = t[n:]
        return o
    def route(s, l, z):
        m = l.ask('SETUP', '/1', {'streams': [{'type': 130, 'clientTypeUUID': 'E9459FD0-BCAD-4C45-820F-1E72447EF2F2', 'seed': 1 << 63}]})['streams']
        assert m[0]['type'] == 130 and m[0]['streamID'] == 1
        stranger(m[0]['dataPort']); s.out = Line(m[0]['dataPort']); k = lambda w: hkdf(z, f'DataStream-Salt{1 << 63}', f'DataStream-{w}-Encryption-Key'); s.out.on(k('Output'), k('Input'))
        while len(s.iap) < 6: s.one()
        assert s.iap[:6] == bytes([0xff, 0x55, 2, 0, 0xee, 0x10]); s.iap = b''; s.seq = 40; s.seen = 0
        s.out.send(struct.pack('>I4sQ4sQI', 38, b'sync', 0, b'comm', 77, 0)+bytes([0xff, 0x55, 2, 0, 0xee, 0x10]))
        while len(s.out.plain) < 32: s.out.more()
        assert s.out.plain[4:8] == b'rply' and s.out.plain[20:28] == struct.pack('>Q', 77)
        while True:         # a marker more may still be under way
            while s.iap[:2] == b'\xff\x55': s.iap = s.iap[6:]
            if s.iap: break
            s.one()
        c, seq, b = s.heard(); assert c == 0x80 and b[0] == 1 and b[4:10] == bytes(6)
        s.seen = seq; s.packet(0xc0, bytes([1, 4, 2, 0, 0, 0, 0, 0, 0, 0, 10, 0, 2])); c, seq, b = s.heard(); assert c == 0x40 and not b
        s.say(0x1d00); a = s.told(0x1d01); assert a[6] == bytes.fromhex('52005203') and a[7] == bytes.fromhex('520152025204') and 24 not in a and 30 in a
        s.say(0x1d03, (6, b'')); a = s.told(0x1d01); assert 24 in a and len(a[6]) == 8 and 30 in a
        s.say(0x1d02); s.say(0xaa00); assert len(s.told(0xaa01)[0]) > 300
        s.say(0xaa02, (0, bytes(20))); assert len(s.told(0xaa03)[0]) == 128
        s.say(0xaa05); assert set(s.told(0x5200)) == {1, 2, 3, 4}
        two = lambda v: struct.pack('>H', v); four = lambda v: struct.pack('>I', v)
        s.say(0x5202, (1, two(3)), (3, b'\2'), (4, 'Nowa Łąka\0'.encode()))
        s.say(0x5201, (1, b'\1'), (5, struct.pack('>Q', 1798800000)), (6, struct.pack('>Q', 1500)), (7, four(12400)), (8, b'12\0'), (9, b'\0'), (10, four(350)), (11, b'350\0'), (12, b'\2'), (13, two(3)+two(4)), (20, b'\1'), (21, two(60)))
        part = lambda k, v: struct.pack('>HH', 4+len(v), k)+v
        s.say(0x5204, (1, two(5)), (2, part(0, two(0))+part(1, b'\0')+part(2, two(0))+part(3, two(1000))+part(0, two(1))+part(1, b'\1')+part(2, two(90))+part(3, two(90)))); s.say(0x5201, (16, two(5)), (18, b'\1'))
        time.sleep(.6); s.say(0x5201, (1, b'\0')); s.packet(0x10); time.sleep(.2)
class Line:
    def __init__(s, port):
        s.s = socket.create_connection((HOME, port)); s.s.settimeout(8); s.k = None; s.box = s.plain = b''; s.cseq = 0
    def on(s, write, read): s.k = (ChaCha20Poly1305(write), ChaCha20Poly1305(read)); s.i = s.o = 0
    def send(s, b, pieces=0):
        if s.k:
            o = b''
            for i in range(0, len(b), 0x4000):
                part = b[i:i+0x4000]; h = struct.pack('<H', len(part)); o += h + s.k[0].encrypt(struct.pack('<IQ', 0, s.o), part, h); s.o += 1
            b = o
        for i in range(0, len(b), pieces or len(b)): s.s.sendall(b[i:i+(pieces or len(b))]); pieces and time.sleep(.001)
    def more(s):
        d = s.s.recv(65536)
        if not d: raise EOFError
        if not s.k: s.plain += d; return
        s.box += d
        while len(s.box) >= 2:
            n = struct.unpack('<H', s.box[:2])[0]
            if len(s.box) < 18+n: break
            s.plain += s.k[1].decrypt(struct.pack('<IQ', 0, s.i), s.box[2:18+n], s.box[:2]); s.i += 1; s.box = s.box[18+n:]
    def message(s):
        while b'\r\n\r\n' not in s.plain: s.more()
        h, s.plain = s.plain.split(b'\r\n\r\n', 1); h = h.decode().split('\r\n'); f = dict(x.split(': ', 1) for x in h[1:])
        n = int(f.get('Content-Length', 0))
        while len(s.plain) < n: s.more()
        b, s.plain = s.plain[:n], s.plain[n:]
        return h[0], f, b
    def ask(s, method, path, body=b'', want=200, pieces=0):
        s.cseq += 1
        if isinstance(body, dict): body = plistlib.dumps(body, fmt=plistlib.FMT_BINARY)
        s.send(f'{method} {path} RTSP/1.0\r\nCSeq: {s.cseq}\r\nContent-Length: {len(body)}\r\n\r\n'.encode()+body, pieces)
        h, f, b = s.message()
        assert h.startswith(f'RTSP/1.0 {want} ') and f['CSeq'] == str(s.cseq), (method, path, h)
        return plistlib.loads(b) if f.get('Content-Type', '').endswith('plist') else b
me, my_id = ed25519.Ed25519PrivateKey.generate(), b'5F2B7A10-0000-4000-8000-00000000ABCD'
def pair(l, code='3939', forge=False):
    m2 = untlv(l.ask('POST', '/pair-setup', tlv((6, b'\1'), (0, b'\0')), pieces=7)); assert m2[6] == b'\2'
    a, pad = int.from_bytes(os.urandom(32), 'big'), lambda n: n.to_bytes(384, 'big')
    A, B = pow(5, a, N), int.from_bytes(m2[3], 'big')
    H = lambda *p: int.from_bytes(sha(*p), 'big')
    k, x, u = H(pad(N), pad(5)), H(m2[2], sha(b'Pair-Setup:', code.encode())), H(pad(A), pad(B))
    S = pow((B-k*pow(5, x, N)) % N, a+u*x, N); K = sha(S.to_bytes((S.bit_length()+7)//8, 'big'))
    M = sha(bytes(p ^ q for p, q in zip(sha(pad(N)), sha(b'\5'))), sha(b'Pair-Setup'), m2[2], pad(A), pad(B), K)
    m4 = untlv(l.ask('POST', '/pair-setup', tlv((6, b'\3'), (3, pad(A)), (4, M))))
    if code != '3939': assert m4 == {6: b'\4', 7: b'\2'}; return
    assert m4 == {6: b'\4', 4: sha(pad(A), M, K)}
    key = ChaCha20Poly1305(hkdf(K, 'Pair-Setup-Encrypt-Salt', 'Pair-Setup-Encrypt-Info'))
    sig = me.sign(hkdf(K, 'Pair-Setup-Controller-Sign-Salt', 'Pair-Setup-Controller-Sign-Info')+my_id+raw(me.public_key()))
    if forge: sig = bytes([sig[0] ^ 1])+sig[1:]
    m6 = untlv(l.ask('POST', '/pair-setup', tlv((6, b'\5'), (5, key.encrypt(label('PS-Msg05'), tlv((1, my_id), (3, raw(me.public_key())), (10, sig)), b'')))))
    if forge: assert m6 == {6: b'\6', 7: b'\2'}; return
    assert m6[6] == b'\6'
    s = untlv(key.decrypt(label('PS-Msg06'), m6[5], b''))
    ed25519.Ed25519PublicKey.from_public_bytes(s[3]).verify(s[10], hkdf(K, 'Pair-Setup-Accessory-Sign-Salt', 'Pair-Setup-Accessory-Sign-Info')+s[1]+s[3])
    return s[1], s[3]
def verify(l, car, stranger=False):
    e = x25519.X25519PrivateKey.generate()
    m2 = untlv(l.ask('POST', '/pair-verify', tlv((6, b'\1'), (3, raw(e.public_key()))))); assert m2[6] == b'\2'
    z = e.exchange(x25519.X25519PublicKey.from_public_bytes(m2[3])); key = ChaCha20Poly1305(hkdf(z, 'Pair-Verify-Encrypt-Salt', 'Pair-Verify-Encrypt-Info'))
    s = untlv(key.decrypt(label('PV-Msg02'), m2[5], b'')); assert s[1] == car[0]
    ed25519.Ed25519PublicKey.from_public_bytes(car[1]).verify(s[10], m2[3]+car[0]+raw(e.public_key()))
    who = ed25519.Ed25519PrivateKey.generate() if stranger else me
    m4 = untlv(l.ask('POST', '/pair-verify', tlv((6, b'\3'), (5, key.encrypt(label('PV-Msg03'), tlv((1, my_id), (10, who.sign(raw(e.public_key())+my_id+m2[3]))), b'')))))
    if stranger: assert m4 == {6: b'\4', 7: b'\2'}; return
    assert m4 == {6: b'\4'}
    l.on(hkdf(z, 'Control-Salt', 'Control-Write-Encryption-Key'), hkdf(z, 'Control-Salt', 'Control-Read-Encryption-Key'))
    return z
def auth(l):
    e = x25519.X25519PrivateKey.generate(); mine = raw(e.public_key())
    b = l.ask('POST', '/auth-setup', b'\1'+mine); theirs = b[:32]; n = struct.unpack('>I', b[32:36])[0]
    assert b[36:36+n] == open(work+'/data/cert.p7b', 'rb').read(); m = struct.unpack('>I', b[36+n:40+n])[0]; sig = b[40+n:]; assert m == len(sig) == 128
    z = e.exchange(x25519.X25519PublicKey.from_public_bytes(theirs)); d = lambda s: hashlib.sha1(s+z).digest()[:16]
    sig = Cipher(algorithms.AES(d(b'AES-KEY')), modes.CTR(d(b'AES-IV'))).decryptor().update(sig)
    pub = serialization.load_pem_private_key(open(work+'/data/key.pem', 'rb').read(), None).public_key()
    pub.verify(sig, hashlib.sha1(theirs+mine).digest(), padding.PKCS1v15(), Prehashed(hashes.SHA1()))
def stranger(port):
    """Another device takes the line first: it is closed at once. Only over IPv4, where this computer has a second address"""
    s = socket.socket(KIND, socket.SOCK_STREAM); s.settimeout(3); to = HOME
    if KIND != socket.AF_INET: s.close(); return
    try: s.bind(('127.0.0.2', 0))                         # Linux has them all
    except OSError:                                       # a Mac: its own address in the network, if it has one. Nothing is sent
        u = socket.socket(KIND, socket.SOCK_DGRAM)
        try: u.connect(('192.0.2.1', 9)); to = u.getsockname()[0]
        except OSError: s.close(); return print('no second address: a stranger is not tried')
        finally: u.close()
    s.connect((to, port))
    try: assert s.recv(1) == b'', 'a stranger is let in'
    except ConnectionResetError: pass
    s.close(); print('a stranger is refused')
def picture(size):
    f = work+f'/{size}.mp4'
    subprocess.check_call(['ffmpeg', '-v', 'error', '-y', '-f', 'lavfi', '-i', f'testsrc=size={size}:rate=10:duration=1', '-pix_fmt', 'yuv420p', '-c:v', 'libx264', '-profile:v', 'high', f])
    b = open(f, 'rb').read(); i = b.index(b'avcC'); box = b[i-4:i-4+struct.unpack('>I', b[i-4:i])[0]]
    p = subprocess.check_output(['ffprobe', '-v', 'error', '-show_entries', 'packet=pos,size', '-of', 'csv=p=0', f]).decode().split()
    return box, [b[int(q):int(q)+int(s)] for s, q in (x.strip(',').split(',') for x in p)]
canvas = 912 if os.environ.get('LIVE_TILE') else 748        # wide enough for the tile's larger picture
def config(height, body=b'', x=0):
    header = bytearray(128)
    struct.pack_into('<IB', header, 0, len(body), 1)
    struct.pack_into('<ff', header, 16, canvas, 856)
    struct.pack_into('<ffff', header, 32, x, 0, 748 if height == 856 else canvas, height)
    return header + body
def stream(port, z, id, size, spoil=False):
    s = socket.create_connection((HOME, port)); key = ChaCha20Poly1305(hkdf(z, f'DataStream-Salt{id}', 'DataStream-Output-Encryption-Key'))
    box, pics = picture(size); head = lambda n, op: struct.pack('<IB', n, op)+os.urandom(123)
    b = head(len(box)-8, 1)+box[8:] if spoil else config(856, box[8:])
    for i, p in enumerate(pics):
        h = head(len(p)+16, 0); c = key.encrypt(struct.pack('<IQ', 0, i), p, h)
        if spoil: b += h+bytes(16)+c[16:]
        b += h+c
        if i == 2: b += head(0, 2)
    for i in range(0, len(b), 1500): s.sendall(b[i:i+1500])
    return s, len(pics)
prog = subprocess.Popen([host, work+'/data', '60'], stdout=subprocess.PIPE, text=True)
try:
    port = 0
    while not port:
        t = prog.stdout.readline(); assert t; port = int(t.split()[1]) if t.startswith('port') else 0
    junk = Line(port); junk.s.sendall(b'\0'*20000)
    try: assert not junk.s.recv(10)
    except ConnectionResetError: pass
    l = Line(port); l.ask('OPTIONS', '*'); l.ask('SETUP', '/1', {}, 470); l.ask('POST', '/auth-setup', b'x', 500)
    assert pair(l, '1234') is None and pair(l, forge=True) is None
    car = pair(l); verify(l, car, stranger=True); l.s.close()
    # A second visit: paired already, everything on one line.
    l = Line(port); info = l.ask('GET', '/info', {'qualifier': ['txtAirPlay']}); auth(l); z = verify(l, car); info2 = l.ask('GET', '/info'); assert info == info2
    # Chosen after the last question, and on the cable the phone asks only after it has begun: see host.cpp
    if os.environ.get('ROUTE'): assert l.ask('GET', '/info') != info
    d = {x['type']: x for x in info['displays']}
    tile = bool(os.environ.get('LIVE_TILE'))
    for which, live in ((110, tile), (111, False)):
        screen = d[which]
        assert screen['initialViewArea'] == 0 and screen['adjacentViewAreas'] == ([1] if live else [])
        assert len(screen['viewAreas']) == (2 if live else 1)
        assert all(v['viewAreaTransitionControl'] == live for v in screen['viewAreas'])
    if tile:
        for i, (height, top) in enumerate(((856, 0), (484, 0))):
            area = d[110]['viewAreas'][i]
            assert area['safeArea']['drawUIOutsideSafeArea'] is False      # true takes the round corners away
            for rect, y in ((area, 0), (area['safeArea'], top)):
                assert (rect['originXPixels'], rect['originYPixels'], rect['widthPixels'], rect['heightPixels']) == (0, y, 912 if i else 748, height-y)
    chosen = bool(os.environ.get('CHOSEN')); led = bool(os.environ.get('ROUTE')); view = 'maps:/car/instrumentcluster?showCompass=no&showETA=' + ('no&showSpeedLimit=user&maneuverLayout=rightAligned' if chosen else 'no&showSpeedLimit=user' if led else 'yes&showSpeedLimit=user')
    def check_theme(info, dark):
        assert info['nightMode'] is dark
        assert {screen['type'] for screen in info['displays']} == {110, 111}
        for screen in info['displays']:
            assert screen['uiAppearanceMode'] == screen['mapAppearanceMode'] == int(dark)
    check_theme(info, chosen); assert info['rightHandDrive'] is led
    def theme(dark):
        def appearance(kind, screen):
            return {'type': kind, 'params': {'uuid': d[screen]['uuid'], 'appearanceMode': int(dark), 'appearanceSetting': 0}}
        return [{'type': 'setNightMode', 'params': {'nightMode': dark}},
                appearance('uiAppearanceUpdate', 110),
                appearance('uiAppearanceUpdate', 111),
                appearance('mapAppearanceUpdate', 111)]
    a = d[111]['viewAreas'][0]['safeArea']; assert (a['originXPixels'], a['originYPixels'], a['widthPixels'], a['heightPixels']) == ((110, 53, 580, 408) if chosen else (88, 42, 464, 370)), a
    assert (d[111]['widthPhysical'], d[111]['heightPhysical']) == ((104, 78) if chosen else (110, 83))
    assert (d[110]['widthPixels'], d[110]['heightPixels'], d[111]['widthPixels'], d[111]['heightPixels']) == (912 if tile else 748, 856, *((800, 600) if chosen else (640, 480))) and d[111]['initialURL'].startswith('maps:')
    assert all(x['audioOutputFormats'] == 0x800 for x in info['audioFormats'] if x['type'] == 101)    # of several the phone takes the lowest
    assert info['features'] == 0x6144540380 and info['modes']['appStates'][1]['speechMode'] == -1.0 and len(info['audioFormats']) == 8 and all(x['type'] < 102 and x['audioOutputFormats'] < 0x1000 for x in info['audioFormats']) and len(info['hidDevices'][0]['hidDescriptor']) == 109
    icon = info['oemIcons'][0]; assert info['oemIconVisible'] is True and info['oemIconLabel'] == 'SensusCarPlay' and icon['imageData'][:4] == b'\x89PNG' and struct.unpack('>II', icon['imageData'][16:24]) == (120, 120) == (icon['widthPixels'], icon['heightPixels'])
    l.ask('SETUP', 'rtsp://x/1', b'nope', 400); l.ask('SETUP', '/1', b'bplist00'+b'\xff'*60, 400)
    t = socket.socket(KIND, socket.SOCK_DGRAM); t.bind((HOME, 0)); t.settimeout(5)
    s = l.ask('SETUP', '/1', {'timingPort': t.getsockname()[1], 'features': ['viewAreas', 'altScreen', 'iAPChannel'], 'name': 'Private Name', 'keepAliveLowPower': True}, pieces=11)
    assert 'altScreen' in s['enabledFeatures'] and s['keepAlivePort'] and ('iAPChannel' in s['enabledFeatures']) is led
    q, a = t.recvfrom(99); assert len(q) == 32 and q[1] == 210 and a[1] == s['timingPort']; now = 0xEE00000012345678
    t.sendto(bytes([128, 211, 0, 7])+bytes(4)+q[24:]+struct.pack('>QQ', now, now), a)
    time.sleep(.2); t.sendto(bytes([128, 210, 0, 7])+bytes(20)+b'ABCDEFGH', a)
    while True:
        r = t.recv(99)
        if r[1] == 211: break
    x, y = struct.unpack('>QQ', r[16:]); assert r[8:16] == b'ABCDEFGH' and 0 <= x-now < 1 << 32 and y >= x, (hex(x), hex(now))
    stranger(s['eventPort'])
    e = Line(s['eventPort']); e.on(hkdf(z, 'Events-Salt', 'Events-Read-Encryption-Key'), hkdf(z, 'Events-Salt', 'Events-Write-Encryption-Key'))
    if led: e = Led(e)
    big = 17293822569102704642
    m = l.ask('SETUP', '/1', {'streams': [{'type': 110, 'streamConnectionID': big}]})['streams'][0]
    l.ask('POST', '/command', {'type': 'requestUI'})  # ignored before the session is live
    l.ask('RECORD', '/1')
    said = [e.message() for _ in range(2)]; assert all(x[0] == 'POST /command RTSP/1.0' for x in said)
    said = [plistlib.loads(x[2]) for x in said]; assert [x['type'] for x in said] == ['showUI', 'forceKeyFrame'] and said[0]['params'] == {'uuid': d[111]['uuid'], 'url': view} and d[111]['initialURL'] == said[0]['params']['url']
    initial = theme(chosen)
    assert [plistlib.loads(e.message()[2]) for _ in initial] == initial
    if led: e.route(l, z)
    e.send(b'RTSP/1.0 200 OK\r\nCSeq: 1\r\nContent-Length: 0\r\n\r\nRTSP/1.0 200 OK\r\nCSeq: 2\r\n\r\n'); e.ask('POST', '/command', {'type': 'x'})
    stranger(m['dataPort'])
    s1, n1 = stream(m['dataPort'], z, big, f'{canvas}x856')
    said = []
    changed = theme(not chosen)
    while len(said) < 14 + len(changed): said.append(plistlib.loads(e.message()[2]))
    assert [x for x in said if x['type'] in ('setNightMode', 'uiAppearanceUpdate', 'mapAppearanceUpdate')] == changed
    check_theme(l.ask('GET', '/info'), not chosen)
    at = lambda b: (b[1], b[2] | b[3] << 8, b[4] | b[5] << 8)
    touches = [x['hidReport'] for x in said if x['type'] == 'hidSendReport' and x['uuid'] == '2a2a2a2a' and len(x['hidReport']) == 12]
    # The first finger alone, exactly as before: reports where the second one is not down and at the origin.
    fingers = [at(b) for b in touches if b[6:] == bytes([1, 0, 0, 0, 0, 0])]
    assert fingers[:3] == [(1, 100, 200), (1, 310, 510), (0, 310, 510)] and {'type': 'forceKeyFrame', 'params': {'uuid': d[110]['uuid']}} in said, said
    # Both fingers down at once: the second one carries its own place.
    both = [b for b in touches if b[1] == 1 and b[7] == 1]
    assert both and (both[0][8] | both[0][9] << 8, both[0][10] | both[0][11] << 8) == (600, 400), both
    keys = [x['hidReport'] for x in said if x['type'] == 'hidSendReport' and x['uuid'] == '2a2a2a2c']; assert keys == [b'\3', b'\0', b'\4', b'\0', b'\5', b'\0'], keys
    assert [x['params'] for x in said if x['type'] == 'requestSiri'] == [{'siriAction': 2}, {'siriAction': 3}], said
    m = l.ask('SETUP', '/1', {'streams': [{'type': 111, 'streamConnectionID': 7}, {'type': 100, 'audioType': 'media', 'audioFormat': 0x800, 'streamConnectionID': 9}, {'type': 130}]})['streams']
    assert [x['type'] for x in m] == [111, 100] and m[1]['streamConnectionID'] == 9
    s2, n2 = stream(m[0]['dataPort'], z, 7, '800x600' if chosen else '640x480', spoil=True)
    if chosen:      # the address once more with the first picture, then two steps further away, not at once and not together
        steps, begun, again, over = [], time.time(), False, []
        night = []
        def alive():    # a phone that says nothing for five seconds is gone
            while not over: t.sendto(bytes([128, 210, 0, 7])+bytes(20)+b'ABCDEFGH', a_); time.sleep(1)
        a_ = (HOME, s['timingPort']); threading.Thread(target=alive, daemon=True).start()
        while len(steps) < 2:
            x = plistlib.loads(e.message()[2])
            if x['type'] in ('setNightMode', 'uiAppearanceUpdate', 'mapAppearanceUpdate'): night.append(x)
            if x['type'] == 'showUI': assert not steps and x['params']['url'] == view; again = True
            if x['type'] == 'changeMapZoomLevel': assert x['params'] == {'uuid': d[111]['uuid'], 'zoomDirection': 1}, x; steps.append(time.time()-begun)
        assert night == theme(True), night
        check_theme(l.ask('GET', '/info'), True)
        assert again and steps[0] > 5.5 and steps[1]-steps[0] > .5, steps
        later = []      # chosen while we are with it: the address at once, one step back, and nothing of the size
        while len(later) < 2:
            x = plistlib.loads(e.message()[2])
            if x['type'] in ('showUI', 'changeMapZoomLevel'): later.append(x['params'])
        # The directions alone are another window: the one that is open is closed first, the address comes a moment later
        other = []
        while len(other) < 2:
            x = plistlib.loads(e.message()[2])
            if x['type'] in ('stopUI', 'showUI'): other.append((x['type'], x['params'], time.time()))
        assert other[0][:2] == ('stopUI', {'uuid': d[111]['uuid']}) and other[1][0] == 'showUI' and other[1][1]['url'].startswith('maps:/car/instrumentcluster/instructioncard?') and .3 < other[1][2]-other[0][2] < 1.5, other
        l.ask('POST', '/command', {'type': 'suggestUI', 'params': {'urls': ['maps:/car/instrumentcluster', 'nowplaying://', 'x', '']}})
        over.append(1); assert {'uuid': d[111]['uuid'], 'url': 'maps:/car/instrumentcluster/map?showCompass=no&showETA=yes&showSpeedLimit=user'} in later and {'uuid': d[111]['uuid'], 'zoomDirection': 0} in later, later
        assert [x['widthPixels'] for x in l.ask('GET', '/info')['displays'] if x['type'] == 111] == [800]
        print('OK'); sys.exit()
    if tile:
        uuid = d[110]['uuid']
        scenario = os.getenv('LIVE_TILE')
        def update(index):
            head, headers, body = e.message()
            assert head == 'POST /command RTSP/1.0'
            assert plistlib.loads(body) == {'type': 'updateViewArea', 'params': {
                'uuid': uuid, 'viewAreaIndex': index, 'adjacentViewAreas': [1-index], 'animationDurationMillis': 10}}
            return int(headers['CSeq'])
        def reply(seq=None, status=200):
            cseq = '' if seq is None else f'CSeq: {seq}\r\n'
            e.send(f"RTSP/1.0 {status} Reply\r\n{cseq}\r\n".encode())
        def sync():
            e.ask('POST', '/command', {'type': 'x'})  # the reply was read before the next press
        def request(params):
            l.ask('POST', '/command', {'type': 'requestViewArea', 'params': params})
        # The radio moved to its tile with both streams running and both fingers down.
        for remaining in (1, 0):
            report = plistlib.loads(e.message()[2])
            assert report['type'] == 'hidSendReport' and report['uuid'] == '2a2a2a2a'
            assert report['hidReport'][1] + report['hidReport'][7] == remaining
        first = update(1)                             # radio initiated; no dock press
        reply(900, 400)                               # unrelated and malformed numbers cannot consume a slot
        reply('bad')
        reply(5)                                      # out of order, followed by delayed HID and key frame replies
        for i in range(3, first):
            if i != 5: reply(None, 400 if i == 3 else 200)
        if scenario == 'geometry':
            s1.sendall(config(485))                   # changed rectangle, unchanged coded dimensions
            time.sleep(2.8)
        else:
            reply()                                   # the phone omits CSeq
        sync()
        request({'uuid': d[111]['uuid'], 'viewAreaIndex': 0})
        request({'uuid': uuid})
        request({'uuid': uuid, 'viewAreaIndex': 9})
        if scenario == 'geometry':
            l.ask('POST', '/command', {'type': 'requestUI'})  # icon in the live tile
        else:
            request({'uuid': uuid, 'viewAreaIndex': 0})
        reply(update(0))
        sync()
        request({'uuid': uuid, 'viewAreaIndex': 1})
        last = update(1)
        if scenario == 'early':
            reply(last)
            reply(update(0))  # cancelled Home returns to the real layout
            sync()
        elif scenario in ('timeout', 'silent'):
            s1.sendall(config(484, x=float('nan')) + config(484, x=1))
            restore = update(0)                       # one recovery attempt, even if the radio stays small
            reply()                                   # late success belongs to the shrink
            if scenario == 'timeout':
                reply(restore)
            else:
                time.sleep(2.8)                       # no recovery reply either
                s1.sendall(config(856))               # late confirmation resumes full-screen touch
            sync()
        else:
            reply(last, 400)                          # stay on the original layout, no retries
    assert l.ask('POST', '/feedback') == {'streams': [{'type': 100, 'sampleRate': 44100}]}
    # Music: two channels, highest byte first. The third packet is lost, the fifth comes twice.
    def sound(port, id, n, seq, value, count):
        key = ChaCha20Poly1305(hkdf(z, f'DataStream-Salt{id}', 'DataStream-Output-Encryption-Key')); h = struct.pack('>BBHI4s', 128, 96, seq, 1000+n*count, b'ssrc')
        body = struct.pack(f'>{count}h', *[value+i for i in range(count)]); c = struct.pack('<Q', n); u.sendto(h+key.encrypt(bytes(4)+c, body, h[4:])+c, (HOME, port))
    u = socket.socket(KIND, socket.SOCK_DGRAM); u.bind((HOME, 0)); u.settimeout(5)
    for n in (0, 1, 3, 4, 4): sound(m[1]['dataPort'], 9, n, (65534+n) & 65535, -300+1000*n, 704)
    time.sleep(.4); f = l.ask('POST', '/feedback')['streams'][0]
    assert f['streamConnectionID'] == 9 and f['sampleRate'] == 44100 and 1000 <= f['sampleTime'] < 60000 and f['timestamp'] % 2**64 > now, f
    l.ask('TEARDOWN', '/1', {'streams': [{'type': 100}]})
    # A call: one channel, and the microphone back to our port.
    c = l.ask('SETUP', '/1', {'streams': [{'type': 100, 'audioType': 'telephony', 'audioFormat': 0x400, 'streamConnectionID': 77, 'dataPort': u.getsockname()[1]}]})['streams'][0]
    sound(c['dataPort'], 77, 0, 5, 9000, 320); key = ChaCha20Poly1305(hkdf(z, 'DataStream-Salt77', 'DataStream-Input-Encryption-Key'))
    for n in range(2):
        b = u.recv(3000); assert b[0] == 128 and b[1] == 100 and struct.unpack('>HI', b[2:8]) == (n, n*441) and struct.unpack('<Q', b[-8:])[0] == n, b[:12]
        assert struct.unpack('>441h', key.decrypt(bytes(4)+b[-8:], b[12:-8], b[4:12])) == tuple(range(n*441, n*441+441)) and len(b) < 1300
    l.ask('POST', '/command', {'type': 'requestUI', 'params': {'url': 'videoplayback:'}})
    if not tile:
        l.ask('POST', '/command', {'type': 'requestUI'})
        l.ask('POST', '/command', {'type': 'requestUI', 'params': {'url': ''}})
        l.ask('POST', '/command', {'type': 'requestUI', 'params': {'url': 'x'*3000}})
    l.ask('POST', '/command', {'type': 'disableBluetooth', 'params': {'deviceID': 'AA:BB:CC:DD:EE:FF'}})
    owner = []
    again = [] if led else None      # with a choice made, the address comes once more with the first picture of the map
    while len(owner) < 7:
        x = plistlib.loads(e.message()[2]); (again if led and x['type'] in ('showUI', 'forceKeyFrame') else owner).append(x)
    assert not led or [x['params']['url'] for x in again if x['type'] == 'showUI'] == [view], again
    owner = [x['params']['resources'][0] if x['type'] == 'changeModes' else x['params']['hidReport'] if 'params' in x and 'hidReport' in x['params'] else x.get('hidReport') for x in owner if x['type'] != 'forceKeyFrame']
    assert [(x['resourceID'], x['transferType']) for x in owner if isinstance(x, dict)] == [(2, 3), (2, 4), (2, 3), (2, 1), (2, 2)], owner
    assert owner[0]['unborrowConstraint'] == 500 and owner[3]['takeConstraint'] == 500 and owner[3]['borrowConstraint'] == 100 and owner[5:] == [b'\1', b'\0'], owner
    l.ask('POST', '/command', {'type': 'modesChanged', 'params': {'resources': [{'resourceID': 1, 'entity': 1}, {'resourceID': 2, 'entity': 2, 'permanentEntity': 1}]}})
    l.ask('POST', '/command', {'type': 'duckAudio', 'params': {'durationMs': 250, 'volume': -14.5}}); l.ask('POST', '/command', {'type': 'unduckAudio', 'params': {'durationMs': 250}}); l.ask('POST', '/command', {'type': 'duckAudio', 'params': {'durationMs': -3, 'volume': -900}}); l.ask('POST', '/command', {'type': 'duckAudio'})
    l.ask('POST', '/command', {'type': 'modesChanged', 'params': {'long': 'y'*40000}}); l.ask('TEARDOWN', '/1', {'streams': [{'type': 100}]}); assert l.ask('POST', '/feedback') == b''
    l.ask('TEARDOWN', '/1', {}); l.s.close(); time.sleep(.3)
    # Somebody without the key gets nothing and stops nobody.
    b = Line(port); b.ask('GET', '/info'); b.s.close()
finally:
    time.sleep(.2); open(work+'/data/stop', 'w').close(); out = prog.communicate(timeout=20)[0]; print(out)
assert prog.returncode == 0
for x in ('by -14 dB (1: not said) within 250 ms', 'by -144 dB (1: not said) within 0 ms', 'by 1 dB (1: not said) within 0 ms'): assert x in out, x
assert out.count("asked for Home") == 1
assert out.count("icon asks for settings") == (int(scenario == 'geometry') if tile else 2)
if tile:
    assert out.count("dock asks for full") == int(scenario != 'geometry')
    assert 'status 400 CSeq present value 900' in out and 'CSeq invalid' in out
    assert 'status 400 CSeq absent' in out and 'matched 3 via FIFO' in out
    assert '[view] area 0 accepted: 1' in out and 'VideoConfig canvas 912 x 856' in out
    if scenario == 'early':
        assert 'ACK before HMI' in out and 'radio did not reach area 1' in out
        assert out.count('[view] asked for area') == 4
    elif scenario == 'geometry':
        assert 'area 1 confirmed by VideoConfig' in out and 'area 912 x 485' in out
    else:
        assert f'matched {first} via FIFO' in out and out.count('[view] area 1 accepted: 1') == 1
    if scenario in ('timeout', 'silent'):
        assert 'invalid rectangle' in out and out.count('requesting area 0') == 1
        assert f'expected {restore} head {last} matched {last} via FIFO' in out
        assert out.count('[view] asked for area') == 4
        if scenario == 'silent':
            assert 'full video only, touch paused' in out and 'full area restored by VideoConfig' in out
        else:
            assert out.count('[view] area 0 accepted: 1') == 2
    elif scenario != 'early':
        assert '[view] area 1 accepted: 0' in out and out.count('[view] asked for area') == 3
st = out.rsplit('status ', 1)[1]
assert f'main {n1} {canvas}x856 map {n2} 640x480 broken {n2} audio 6 ended 1' in st and 'paired 1 verified 1 chip 1 session 1 offers 1 live 1 events 1' in st, st
p = struct.unpack('<3520h', open(work+'/data/sound', 'rb').read()[:7040]); music = lambda n: tuple(-300+1000*n+i for i in range(704))
assert p[:1408] == music(0)+music(1) and p[1408:2112] == (0,)*704 and p[2112:3520] == music(3)+music(4) and all(x in out for x in ('borrowed from the phone: 1', 'gets its sound back: 1', 'taken from the phone: 1', 'way 2: 1', 'of the sound: 2, for good 1'))
assert 'Private' not in out and my_id.decode() not in out
for f, want in (('map', f'640,480,{n2}'), ('main', f'{canvas},856,{n1}')):
    n = subprocess.check_output(['ffprobe', '-v', 'error', '-count_frames', '-show_entries', 'stream=nb_read_frames,width,height', '-of', 'csv=p=0', work+f'/data/{f}.h264']).decode().strip()
    assert n == want, (f, n, want)
print('OK')
