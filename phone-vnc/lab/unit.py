"""unit.py: runs the service file's own command line, with a made-up tailscale command, as systemd would."""
import os, re, shlex, subprocess, time
from rfb import Client
here = os.path.dirname(os.path.abspath(__file__)); up = here if os.path.exists(here + '/phone-vnc.service') else here + '/..'
unit = re.sub(r'\\\n\s*', ' ', open(up + '/phone-vnc.service').read())
home = os.environ['HOME']; os.makedirs(home + '/.local/bin', exist_ok=True); os.makedirs('/tmp/fake', exist_ok=True)
subprocess.run(['install', '-m', '755', up + '/phone-screen', home + '/.local/bin/phone-screen'], check=True)
line = re.search(r'^ExecStart=(.*)$', unit, re.M)[1].replace('$$', '$')
env = dict(os.environ, PATH='/tmp/fake:' + os.environ['PATH'])
def tailscale(answer): open('/tmp/fake/tailscale', 'w').write(f'#!/bin/sh\n{answer}\n'); os.chmod('/tmp/fake/tailscale', 0o755)
def start(l): p = subprocess.Popen(shlex.split(l), env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL); time.sleep(4); return p
size = lambda: re.search(r'current (\d+ x \d+)', subprocess.run('xrandr', stdout=subprocess.PIPE, text=True).stdout)[1]
for a, n in (('exit 1', 'Tailscale is down'), ('echo', 'Tailscale says nothing')):
    tailscale(a); p = start(line); print('PASS' if p.poll() == 1 else 'FAIL', n + ': does not start'); p.poll() is None and p.kill()
tailscale('echo 127.0.0.1'); p = start(line)
print(subprocess.run(['ss', '-Hltn', 'sport = :5901'], stdout=subprocess.PIPE, text=True).stdout.split()[3], '(the only address it listens on)')
try: Client(); print('FAIL a stranger got in')
except (EOFError, OSError): print('PASS an address outside Tailscale is turned away')
p.terminate(); p.wait(); p = start(line.replace('-allow 100.', '-allow 127.')); before = size()
c = Client(); d = Client(); time.sleep(5); print('with two viewers', size()); c.bye(); time.sleep(4); one = size(); d.bye(); time.sleep(5)
print('PASS' if (one, size()) == ('480 x 1040', before) else 'FAIL', 'one leaves:', one, 'both gone:', size()); p.terminate(); p.wait()
