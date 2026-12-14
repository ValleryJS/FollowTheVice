import os
import time
from pathlib import Path
from PyQt6.QtCore import QTimer

api = None
timer = None
root = None
track = None
lines = {}
received = 0.0
beat = 0
settings = {}


def clean(value):
    return ' '.join(str(value or '').split())[:1000]


def put(name, rows):
    if root is None:
        return
    try:
        root.mkdir(parents=True, exist_ok=True)
        tmp = root / (name + '.tmp')
        tmp.write_text('\n'.join(rows) + '\n', encoding='utf-8')
        os.replace(tmp, root / name)
    except OSError:
        pass


def on_enable(app_api):
    global api, timer, root
    api = app_api
    local = os.environ.get('LOCALAPPDATA')
    if not local:
        api.log('FollowTheVice requires Windows for this version.')
        return
    root = Path(local) / 'FollowTheVice'
    on_settings_changed(api.get_settings())
    timer = QTimer()
    timer.timeout.connect(update)
    timer.start(50)


def on_settings_changed(values):
    global settings
    settings = dict(values)
    put('control.txt', ['enabled=' + ('1' if settings.get('enabled', True) else '0'), 'world=' + ('1' if settings.get('world', False) else '0'), 'surfaces=' + ('1' if settings.get('surfaces', False) else '0'), 'occlusion=' + ('1' if settings.get('occlusion', True) else '0'), 'end'])


def on_track(value):
    global track, received
    track = dict(value) if value else None
    received = time.monotonic()


def on_lyrics(key, value):
    parsed = []
    for row in value:
        try:
            parsed.append((float(row['time']), clean(row['text']), float(row['end']) if row.get('end') is not None else None))
        except (KeyError, TypeError, ValueError):
            continue
    if len(lines) >= 16:
        lines.clear()
    lines[str(key)] = sorted(parsed, key=lambda x: x[0])


def update():
    global beat
    if not track or not track.get('playing') or not settings.get('enabled', True):
        put('live.txt', ['off'])
        return
    try:
        pos = float(track.get('position', 0)) + time.monotonic() - received
        rows = lines.get(str(track.get('key')), [])
        idx = next((i for i in range(len(rows)-1, -1, -1) if rows[i][0] <= pos), -1)
        if idx < 0 or (rows[idx][2] is not None and pos >= rows[idx][2]):
            put('live.txt', ['off'])
            return
        beat += 1
        key = clean(track.get('key'))
        line_id = f'{key}:{idx}'
        next_id = f'{key}:{idx + 1}' if idx + 1 < len(rows) else ''
        put('live.txt', [str(beat), line_id, '0', '-1', rows[idx][1], rows[idx+1][1] if idx+1 < len(rows) else '', clean(settings.get('color', '#F6E3FF')), next_id])
    except (TypeError, ValueError):
        put('live.txt', ['off'])


def on_disable():
    global timer, api, track, root
    if timer is not None:
        timer.stop()
        timer.deleteLater()
        timer = None
    put('live.txt', ['off'])
    lines.clear()
    track = None
    root = None
    api = None
