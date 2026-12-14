import os
import time
from pathlib import Path
from PyQt6.QtCore import QTimer, Qt
from PyQt6.QtWidgets import QApplication
import math
import re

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
    timer.setTimerType(Qt.TimerType.PreciseTimer)
    timer.start(25)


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


def reveal_count(text, pos, start, end, chars=None):
    words = list(re.finditer(r'\S+', text))
    if not words:
        return 0
    if chars and len(chars) == len(text):
        try:
            return sum(1 for word in words if float(chars[word.start()][0]) <= pos)
        except (ValueError, TypeError, IndexError):
            pass
    if end <= start:
        return len(words)
    return min(len(words), max(0, 1 + int((pos - start) / (end - start) * len(words))))


def overlay_snapshot():
    # Use the same corrected playback clock and lyric cache as the desktop overlay.
    # This is optional because the public add-on API does not expose that clock.
    app = QApplication.instance()
    if app is None:
        return None
    for widget in app.topLevelWidgets():
        if not all(hasattr(widget, name) for name in (
            'track_key', 'lines', 'position', 'current_index', 'sung_end', 'playing', 'state'
        )):
            continue
        try:
            if widget.state != 'ok' or not widget.playing or not widget.lines:
                return ('off',)
            pos = float(widget.position())
            idx = widget.current_index(pos)
            rows = widget.lines
            if idx < 0 or idx >= len(rows):
                return ('off',)
            line = rows[idx]
            following = rows[idx + 1] if idx + 1 < len(rows) else None
            end = float(widget.sung_end(idx))
            if following is not None:
                end = min(end, float(following.time))
            if not math.isfinite(pos) or pos >= end or not clean(line.text):
                return ('off',)
            return (clean(widget.track_key), idx, clean(line.text),
                    clean(following.text) if following else '',
                    idx + 1 if following else None, pos, float(line.time), end, 'overlay',
                    reveal_count(line.text, pos, float(line.time), end, getattr(line, 'chars', None)))
        except (AttributeError, TypeError, ValueError, RuntimeError, IndexError):
            continue
    return None


def event_snapshot():
    if not track or not track.get('playing'):
        return ('off',)
    pos = float(track.get('position', 0)) + time.monotonic() - received
    rows = lines.get(str(track.get('key')), [])
    idx = next((i for i in range(len(rows)-1, -1, -1) if rows[i][0] <= pos), -1)
    if idx < 0:
        return ('off',)
    start, text, end = rows[idx]
    following = rows[idx + 1] if idx + 1 < len(rows) else None
    if end is None or end <= start:
        end = min(following[0] if following else start + 6.0,
                  start + max(2.0, len(text) * .09))
    if following:
        end = min(end, following[0])
    if not math.isfinite(pos) or pos >= end or not text:
        return ('off',)
    return (clean(track.get('key')), idx, text, following[1] if following else '',
            idx + 1 if following else None, pos, start, end, 'events', reveal_count(text, pos, start, end))


def update():
    global beat
    if not settings.get('enabled', True):
        put('live.txt', ['off'])
        return
    try:
        snap = overlay_snapshot()
        if snap is None:
            snap = event_snapshot()
        if snap == ('off',):
            put('live.txt', ['off'])
            return
        key, idx, text, upcoming, next_idx, pos, start, end, source, sung = snap
        beat += 1
        line_id = f'{key}:{idx}'
        next_id = f'{key}:{next_idx}' if next_idx is not None else ''
        put('live.txt', [str(beat), line_id, '0', str(sung), text, upcoming,
                         clean(settings.get('color', '#F6E3FF')), next_id,
                         f'{pos:.3f}', f'{start:.3f}', f'{end:.3f}', source])
    except (TypeError, ValueError, RuntimeError):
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
