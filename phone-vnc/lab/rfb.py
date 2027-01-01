"""A small VNC client: raw and copyrect pictures, size changes, taps. It keeps what a phone would show."""
import select, socket, struct, threading, time
import numpy as np
class Client:
    def __init__(s, host='127.0.0.1', port=5901, lag=0.0, resize=True, copy=True):
        s.k = socket.create_connection((host, port), 10); s.k.settimeout(None); s.lag = lag; s.quit = False
        s.resizes = []; s.log = []; s.keep = False; s.updates = 0; s.bytes = 0; s.dead = None
        s.rd(12); s.k.sendall(b'RFB 003.008\n'); n = s.rd(1)[0]; assert 1 in s.rd(n); s.k.sendall(b'\1'); assert s.rd(4) == b'\0' * 4
        s.k.sendall(b'\1'); w, h = struct.unpack('>HH', s.rd(4)); s.rd(16); s.rd(struct.unpack('>I', s.rd(4))[0]); s.new(w, h)
        s.k.sendall(struct.pack('>BxxxBBBBHHHBBBxxx', 0, 32, 24, 0, 1, 255, 255, 255, 16, 8, 0))
        enc = ([1] if copy else []) + [0, -239, -232] + ([-223] if resize else [])
        s.k.sendall(struct.pack('>BxH', 2, len(enc)) + b''.join(struct.pack('>i', e) for e in enc))
        s.lock = threading.Lock(); s.ask(0); s.t = threading.Thread(target=s.run, daemon=True); s.t.start()
    def rd(s, n):
        b = bytearray()
        while len(b) < n:
            if s.quit: raise EOFError
            if not select.select([s.k], [], [], .1)[0]: continue
            d = s.k.recv(min(1 << 20, n - len(b)))
            if not d: raise EOFError
            b += d
        return bytes(b)
    def new(s, w, h): s.w, s.h = w, h; s.fb = np.zeros((h, w), np.uint32)
    def ask(s, inc): s.k.sendall(struct.pack('>BBHHHH', 3, inc, 0, 0, s.w, s.h))
    def run(s):
        try:
            while True:
                m = s.rd(1)[0]
                if m == 0:
                    size = False; n = struct.unpack('>xH', s.rd(3))[0]
                    for _ in range(n):
                        x, y, w, h, e = struct.unpack('>HHHHi', s.rd(12))
                        if e == 0:
                            d = s.rd(w * h * 4); s.bytes += len(d)
                            s.fb[y:y+h, x:x+w] = np.frombuffer(d, '<u4').reshape(h, w) & 0xffffff
                        elif e == 1:
                            a, b = struct.unpack('>HH', s.rd(4)); s.fb[y:y+h, x:x+w] = s.fb[b:b+h, a:a+w].copy()
                        elif e == -239: s.rd(w * h * 4 + (w + 7) // 8 * h)
                        elif e == -232: pass
                        elif e == -223: s.new(w, h); size = True; s.resizes.append((time.time(), w, h))
                        else: raise ValueError(e)
                    s.updates += 1
                    if s.keep: s.log.append((time.time(), s.fb.copy()))
                    if s.lag: time.sleep(s.lag)
                    s.ask(0 if size else 1)
                elif m == 1: s.rd(3 + 2); 
                elif m == 2: pass
                elif m == 3: s.rd(struct.unpack('>xxxI', s.rd(7))[0])
        except Exception as e: s.dead = repr(e)
    def point(s, x, y, b=0): s.k.sendall(struct.pack('>BBHH', 5, b, x, y))
    def tap(s, x, y, hover=0):
        if hover: s.point(x, y); time.sleep(hover)
        s.point(x, y, 1); time.sleep(.05); s.point(x, y, 0)
    def drop(s):
        "leave without goodbye: a reset, as when the phone's network goes"
        s.quit = True; s.t.join()  # a socket that another thread still reads is not closed
        s.k.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack('ii', 1, 0)); s.k.close()
    def bye(s):
        try: s.k.shutdown(2)
        except OSError: pass
        s.k.close()
