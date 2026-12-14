# FollowTheVice 0.8.0

Experimental offline story-mode lyric integration for GTA VI using FollowTheLyrics and VISE (HUD ABI 1.4+). This release adds an opt-in fixed world anchor projected through the game's HUD native. It is not a depth-tested 3D decal or surface renderer. No game files or third-party loaders are distributed.

## Installation

Install a compatible VISE runtime separately. Download the Windows x64 release ZIP, extract it, and copy FollowTheVice.asi into the VISE plugin directory documented for your runtime. Install FollowTheVice-FTL-addon.zip through the FollowTheLyrics add-on manager. Enable the add-on and play synchronized lyrics. Do not mix loaders or use online.

## Surface typography

The surface renderer uses a Windows-installed Arial Black italic face for bold retro sign lettering. Glyphs are rasterized and projected through a fixed surface tangent plane. Wall labels rotate with the wall instead of facing the camera. The nominal text height is 3.2 metres (width capped at 24 metres). This is still an overlay, not a game material or depth-tested decal; collision checks only test the anchor. HUD and air anchors remain camera-facing.

## Building-first placement

Automatic surface placement searches seven camera-relative rays, including raised and side-facing probes. Walls are preferred over ground. Only the active timed lyric is visible; a separate location for the upcoming line is prepared when time permits. The renderer smooths position and size between ticks, and resets smoothing on deliberate anchor changes. Text is approximately twice as large in world mode, with a viewport width limit. For best results update both the ASI and FTL add-on.

## Surface placement preview

Enable Automatic surface placement in the FTL Games settings. It takes precedence over the fixed world anchor switch. The plugin probes static geometry along the camera direction, then probes downward ahead of the camera if no suitable surface is found. If neither probe finds a suitable wall or ground surface, it uses an air anchor. An active lyric stays at its original coordinate even when out of view. A new anchor is chosen only for a new lyric or manual repositioning. Ctrl+F8 also forces a new placement. Optional occlusion checks run approximately every 400 ms and hide the label if a static obstacle blocks its anchor. Collision queries can be unavailable; disable occlusion for diagnosis. Surface labels follow their detected plane; floating labels remain camera-facing. Road materials and billboards are not specifically identified.

## World anchor preview

Enable Experimental world-anchored lyrics in the FTL Games settings while in story mode. Look toward open space: the first active lyric creates an anchor 14 metres along the camera direction. Walk around or rotate the camera; later lines reuse that point. Ctrl+F8 places a new anchor (when VISE keyboard events are available). Alternatively switch the setting off and on. Off-screen anchors are hidden. World mode is limited to game build 1.0.2.1; other builds use HUD mode. Geometry occlusion and surface alignment are not implemented.

## Testing

Disable the FTL add-on, launch story mode, and run `py test_feed.py` from the extracted release. Test phrases should appear in the lower-middle region if HUD callbacks work. Stop with Ctrl+C. Inspect `%LOCALAPPDATA%/FollowTheVice/state.txt` and the VISE loader log for diagnostics. Do not run both feed writers simultaneously.

## Build

Use Visual Studio 2022 C++ Build Tools, CMake 3.24+, and the VISE SDK.

```powershell
cmake -S . -B build -A x64 -DVISE_SDK_INCLUDE_DIR="C:/VISE/sdk/include"
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

GitHub Actions builds and tests the Windows plugin and publishes the package as an experimental prerelease. Game runtime compatibility remains unverified. The next milestone is depth-tested rendering and surface extent validation.

## Timing and fixed anchors

Version 0.6 uses the FTL overlay clock and sung-end timing when available, falling back to the public playback event API. The feed clears during instrumental gaps and pause. An active lyric never relocates merely because the camera moves away; the next lyric uses its reserved anchor even if it is now outside the view. Ctrl+F8 explicitly resets placement. The overlay clock adapter depends on FTL internals and may fall back on other versions.

## 0.7 rendering and timing

Surface placement excludes ground and searches static geometry and object collision for vertical surfaces, including possible signs. Elevated fixed air anchors are the fallback. Visibility uses the final rendered camera rather than the gameplay camera. Occlusion checks include foreground entities and several points on the wall; these are sampled checks, not depth-buffer rendering. Text uses higher-resolution glyph rasterization, not SVG. Word reveal follows FTL character timestamps when available and otherwise estimates timing across the line. The line remains centered on its original anchor.

## 0.8 surface patches

Wall text is divided into eight patches with independently sampled collision geometry, visibility and occlusion. Curved collision surfaces can bend the text; this does not reproduce arbitrary render meshes. Glyph coverage is antialiased rather than thresholded. A short feed read grace period prevents transient file replacement flicker; explicit off messages still clear immediately. Occlusion remains sampled, not depth-buffer based.
