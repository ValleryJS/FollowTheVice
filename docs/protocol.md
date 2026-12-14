# Local feed protocol

Windows directory: %LOCALAPPDATA%/FollowTheVice. UTF-8 files. Writer replaces live.txt atomically. Seven newline-delimited fields: heartbeat sequence, lyric ID, chorus (0/1), sung words (-1 unknown), current text, upcoming text, #RRGGBB colour. A single off line clears the renderer. The plugin rejects stale (>3 seconds) or oversized (>16 KiB) input. Control file supports enabled=0 or enabled=1 and optional world=1 (world anchor) or world=0 (HUD), and optional surfaces=1 (automatic surface placement), occlusion=0 (disable sampled visibility checks), followed by end. state.txt reports version, renderer, status, world_supported, surface, blocked, normal and optional anchor coordinates, followed by end. The wire format follows FollowTheCyber, but the MVP has its own directory and does not change Cyberpunk integration.

Version 0.4 adds an optional eighth line: the upcoming lyric ID. The current ID includes the track key and line index. Older seven-line feeds remain readable but do not support advance reservation.

Version 0.6 appends optional fields 9–12: playback position, lyric start, lyric end (seconds), and clock source (overlay or events).

Version 0.7 uses the existing fourth line (sung word count) for progressive reveal; -1 retains the entire line for legacy feeds.
