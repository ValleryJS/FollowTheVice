import os
import sys
import time
from pathlib import Path

root = Path(os.environ['LOCALAPPDATA']) / 'FollowTheVice'
root.mkdir(parents=True, exist_ok=True)

def put(rows):
    tmp = root / 'live.txt.tmp'
    tmp.write_text('\n'.join(rows) + '\n', encoding='utf-8')
    try:
        os.replace(tmp, root / 'live.txt')
    except PermissionError:
        pass

(root / 'control.txt').write_text('enabled=1\nworld=' + ('1' if '--world' in sys.argv else '0') + '\nsurfaces=' + ('1' if '--surfaces' in sys.argv else '0') + '\nocclusion=' + ('0' if '--no-occlusion' in sys.argv else '1') + '\nend\n', encoding='utf-8')
phrases = ['Welcome to Vice City', 'Neon lights above the coast', 'The city never sleeps']
try:
    for n in range(600):
        i = (n // 30) % len(phrases)
        put([str(n), str(i), '0', '-1', phrases[i], phrases[(i+1)%len(phrases)], '#F6E3FF', str((i+1)%len(phrases))])
        time.sleep(.1)
finally:
    put(['off'])
