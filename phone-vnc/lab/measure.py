"""measure.py NAME [--idle S] [--lag S] [--hover S] [--rounds N] [--buttons x,x,x] -- x11vnc options
Taps the task list as a phone does and compares the client's picture with the real one."""
import argparse, json, os, subprocess, sys, threading, time
import numpy as np
from rfb import Client
i = sys.argv.index('--'); opts = sys.argv[i+1:]
p = argparse.ArgumentParser(); p.add_argument('name'); p.add_argument('--idle', type=float, default=0); p.add_argument('--lag', type=float, default=0)
p.add_argument('--hover', type=float, default=0); p.add_argument('--rounds', type=int, default=2); p.add_argument('--buttons', default='230,430,630')
p.add_argument('--png'); p.add_argument('--y', type=int, default=746); p.add_argument('--quiet', action='store_true'); p.add_argument('--hz', type=float, default=8)
a = p.parse_args(sys.argv[1:i]); B = [int(x) for x in a.buttons.split(',')]
def real():
    d = subprocess.run(['xwd', '-root', '-silent'], stdout=subprocess.PIPE).stdout
    while len(d) < 9999: d = subprocess.run(['xwd', '-root', '-silent'], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL).stdout
    h = np.frombuffer(d[:100], '>u4').astype(int)
    return rows(np.frombuffer(d[-h[12] * h[5]:], 'u1').reshape(h[5], h[12]), h[4], h[11] // 8)
def rows(d, w, n):  # 3 or 4 bytes for each dot
    p = d[:, :w * n].reshape(len(d), w, n).astype(np.uint32); return p[..., 0] | p[..., 1] << 8 | p[..., 2] << 16
def bad(x, y): return 100.0 if x.shape != y.shape else float((x != y).mean() * 100)
srv = subprocess.Popen(['x11vnc', '-display', ':1', '-nopw', '-listen', '127.0.0.1', '-no6', '-rfbport', '5901', '-forever', '-shared', '-o', '/tmp/x11vnc.log'] + opts, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
import atexit; atexit.register(srv.kill)
def cpu():
    f = open(f'/proc/{srv.pid}/stat').read().rsplit(') ', 1)[1].split(); return (int(f[11]) + int(f[12])) / os.sysconf('SC_CLK_TCK')
for _ in range(60):
    try: c = Client(lag=a.lag); break
    except OSError: time.sleep(.25)
time.sleep(5); t0, c0 = time.time(), cpu(); time.sleep(max(5, a.idle)); idlecpu = (cpu() - c0) / (time.time() - t0) * 100
table = []; busy0, bt = cpu(), time.time()
def one(act, label, watch=5.2):
    first = real(); c.log = [(time.time(), c.fb.copy())]; c.keep = True; seen = []; stop = []
    def sample():
        last = None
        while not stop:
            t = time.time(); r = real()
            if last is None or not np.array_equal(r, last): seen.append((t, r)); last = r
            time.sleep(1 / a.hz)
    th = threading.Thread(target=sample); th.start(); t = time.time(); act(); time.sleep(max(0, watch - (time.time() - t)))
    stop.append(1); th.join(); c.keep = False; end = real(); log = c.log
    def at(L, u): 
        x = [e for e in L if e[0] <= u]; return (x or L)[-1][1]
    marks = {m: round(bad(at(log, t + m), at(seen, t + m)), 2) for m in (.2, .5, 1, 2, 5)}
    def settled(L):
        w = None
        for u, f in reversed(L):
            if bad(f, end) > 0.02: break
            w = u
        return None if w is None else round(max(0, w - t), 2)
    table.append(dict(what=label, real=settled(seen), client=settled(log), wrong=marks, moved=round(bad(first, end), 1)))
    if a.png and label.startswith('tap 2'):
        from PIL import Image
        for n, f in (('client', log[-1][1]), ('real', end)): Image.fromarray(np.stack([f >> 16 & 255, f >> 8 & 255, f & 255], -1).astype('uint8')).save(f'{a.png}-{n}.png')
    c.log = []
if a.quiet:
    one(lambda: subprocess.run(['wmctrl', '-a', 'one']), 'raised by a program, no tap')
    if a.idle: time.sleep(a.idle)
    one(lambda: subprocess.run(['wmctrl', '-a', 'two']), 'raised by a program, no tap')
else:
    for r in range(a.rounds):
        for n, x in enumerate(B):
            if a.idle and (r or n): time.sleep(a.idle)
            one(lambda: c.tap(x, a.y, a.hover), f'tap {n + 1}')
            if n == 2:  # a second tap minimizes, a third brings back: the slow window paints 1.5 s later
                one(lambda: c.tap(x, a.y, a.hover), 'tap 3 minimize'); one(lambda: c.tap(x, a.y, a.hover), 'tap 3 restore slow')
busy = (cpu() - busy0) / (time.time() - bt) * 100
ok = [r['client'] - (r['real'] or 0) for r in table if r['client'] is not None]
never = sum(r['client'] is None for r in table)
f = lambda x: f'{x:.2f}'
worst = [max(r['wrong'][m] for r in table) for m in (.2, .5, 1, 2, 5)]
print(f"{a.name:34} late median {f(np.median(ok)) if ok else '-'} max {f(max(ok)) if ok else '-'} never {never}/{len(table)} wrong% {worst} cpu idle {idlecpu:.1f} busy {busy:.1f} {c.dead or ''}", flush=True)
if os.environ.get('V'):
    for r in table: print('   ', json.dumps(r))
c.bye(); srv.terminate(); srv.wait()
