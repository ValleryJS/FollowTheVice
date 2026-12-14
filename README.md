# FollowTheVice 0.1.0

Experimental offline story-mode lyric integration for GTA VI using FollowTheLyrics and VISE (HUD ABI 1.4+). This release is a screen-space proof of concept, not environmental projection. No game files or third-party loaders are distributed.

## Installation

Install a compatible VISE runtime separately. Download the Windows x64 release ZIP, extract it, and copy FollowTheVice.asi into the VISE plugin directory documented for your runtime. Install FollowTheVice-FTL-addon.zip through the FollowTheLyrics add-on manager. Enable the add-on and play synchronized lyrics. Do not mix loaders or use online.

## Testing

Disable the FTL add-on, launch story mode, and run `py test_feed.py` from the extracted release. Test phrases should appear in the lower-middle region if HUD callbacks work. Stop with Ctrl+C. Inspect `%LOCALAPPDATA%/FollowTheVice/state.txt` and the VISE loader log for diagnostics. Do not run both feed writers simultaneously.

## Build

Use Visual Studio 2022 C++ Build Tools, CMake 3.24+, and the VISE SDK.

```powershell
cmake -S . -B build -A x64 -DVISE_SDK_INCLUDE_DIR="C:/VISE/sdk/include"
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

GitHub Actions builds and tests the Windows plugin and publishes the package as an experimental prerelease. Game runtime compatibility remains unverified. The next milestone is a world-anchored renderer.
