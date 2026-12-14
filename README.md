# FollowTheVice 0.4.0

Experimental offline story-mode lyric integration for GTA VI using FollowTheLyrics and VISE (HUD ABI 1.4+). This release adds an opt-in fixed world anchor projected through the game's HUD native. It is not a depth-tested 3D decal or surface renderer. No game files or third-party loaders are distributed.

## Installation

Install a compatible VISE runtime separately. Download the Windows x64 release ZIP, extract it, and copy FollowTheVice.asi into the VISE plugin directory documented for your runtime. Install FollowTheVice-FTL-addon.zip through the FollowTheLyrics add-on manager. Enable the add-on and play synchronized lyrics. Do not mix loaders or use online.

## Building-first placement

Automatic surface placement searches seven camera-relative rays, including raised and side-facing probes. Walls are preferred over ground. Only the active timed lyric is visible; a separate location for the upcoming line is prepared when time permits. The renderer smooths position and size between ticks, and resets smoothing on deliberate anchor changes. Text is approximately twice as large in world mode, with a viewport width limit. For best results update both the ASI and FTL add-on.

## Surface placement preview

Enable Automatic surface placement in the FTL Games settings. It takes precedence over the fixed world anchor switch. The plugin probes static geometry along the camera direction, then probes downward ahead of the camera if no suitable surface is found. If neither probe finds a suitable wall or ground surface, it uses an air anchor. It automatically searches again after an anchor is out of view for a short period. Ctrl+F8 also forces a new placement. Optional occlusion checks run approximately every 400 ms and hide the label if a static obstacle blocks its anchor. Collision queries can be unavailable; disable occlusion for diagnosis. Labels remain camera-facing, not rotated or painted on surfaces. Road materials and billboards are not specifically identified.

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

GitHub Actions builds and tests the Windows plugin and publishes the package as an experimental prerelease. Game runtime compatibility remains unverified. The next milestone is perspective-correct surface typography.
