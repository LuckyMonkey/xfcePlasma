"""life.py PHONE-SCREEN -- x11vnc options: does the phone shape come and go, and do windows return to their places?"""
import json, os, subprocess, sys, time
import numpy as np
from rfb import Client
tool = sys.argv[1]; opts = sys.argv[sys.argv.index('--') + 1:]
def sh(c): return subprocess.run(c, shell=True, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True).stdout
def size(): return sh("xrandr --query | awk '/\\*/{print $1;exit}'").strip() + ' root ' + sh("xwininfo -root | awk '/Width/{w=$2}/Height/{print w\"x\"$2}'").strip()
def wins():
    r = {}
    for l in sh('wmctrl -l').splitlines():
        i, _, _, n = l.split(None, 3)
        g = sh(f"xwininfo -id {i} -frame | awk '/Absolute upper-left/{{print $4}} /Width:/{{print $2}} /Height:/{{print $2}}'").split()
        st = sh(f'xprop -id {i} _NET_WM_STATE'); s = '+'.join(k for k, v in (('max', 'MAXIMIZED_VERT'), ('min', 'HIDDEN')) if v in st)
        if 'xfce4-panel' not in n: r[n] = (','.join(g) if s != 'min' else '', s)
    return r
def prep():
    sh('wmctrl -r slow -b add,maximized_vert,maximized_horz; xdotool search --name "^two$" windowminimize; wmctrl -a one'); time.sleep(1.5)
def check(label, want, got): print(('PASS ' if want == got else 'FAIL ') + label, '' if want == got else f'\n   before {want}\n   after  {got}', flush=True)
def shot(c, name):
    from PIL import Image
    f = c.fb; Image.fromarray(np.stack([f >> 16 & 255, f >> 8 & 255, f & 255], -1).astype('uint8')).save(f'/out/{name}.png')
srv = subprocess.Popen(['x11vnc', '-display', ':1', '-nopw', '-listen', '127.0.0.1', '-no6', '-rfbport', '5901', '-forever', '-shared', '-o', '/tmp/x11vnc.log'] + opts + ['-afteraccept', f'{tool} on', '-gone', os.environ.get('GONE', f'{tool} gone')], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
time.sleep(3); prep(); before, s0 = wins(), size(); print('start', s0, before)
tag = os.path.basename(tool)
def end(label): time.sleep(5); check(label + ': screen', s0, size()); check(label + ': windows', before, wins())
c = Client(); time.sleep(6); print('with phone', size(), 'viewer', c.w, c.h, 'dead' if c.dead else '', wins()); shot(c, tag + '-phone')
sh('wmctrl -a two'); time.sleep(2); shot(c, tag + '-phone-two'); c.bye(); end('goodbye after opening a minimized window')
prep(); c = Client(); time.sleep(5); c.drop(); end('reset without goodbye')
c = Client(); time.sleep(5); d = Client(); time.sleep(3); on = size(); print('two viewers', on, c.dead, d.dead); c.bye(); time.sleep(4); check('two viewers, one leaves: stays in phone shape', on, size()); d.bye(); end('two viewers, both gone')
c = Client(); d = Client(); time.sleep(6); print('two at once', size()); c.drop(); d.drop(); end('two at once, both reset')
c = Client(); time.sleep(5); sh(f'{tool} on 560x1214'); time.sleep(3); print('resized', size(), 'viewer', c.w, c.h)
check('resize in the middle reaches the viewer', True, '560x1214' in size() and (c.w, c.h) == (560, 1214)); c.bye(); end('resize in the middle')
c = Client(); time.sleep(5); q = subprocess.Popen(['python3', '/lab/windows.py', 'late', '200', '100', '900', '500', 'ffffff']); time.sleep(4); w = wins().get('late'); print('window opened on the phone', w); shot(c, tag + '-late'); c.bye(); time.sleep(5); print('after', wins().get('late')); q.kill(); time.sleep(1); check('opened window: others', before, wins())
c = Client(); time.sleep(5); srv.terminate(); srv.wait(); sh(f'{tool} off'); end('service stopped while the phone looks')
sh('wmctrl -a two'); time.sleep(2); print('two, opened again (began as 310,147,1000,600 inside its frame)', sh('wmctrl -lG | grep two').split()[2:6]); print('left behind:', sh(f'ls /tmp/run | grep phone; pgrep -af "{tag}|sleep 43200|xprop -spy"').split('\n'))
