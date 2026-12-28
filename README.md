# Steady

Steady is an offline desktop utility for people who want more control over involuntary pointer movement. It combines adjustable smoothing, click protection, on-demand dragging, and two guided calibration paths. The first target is Apple Silicon on macOS 14.4 or later.

**Development preview.** Steady starts paused. The Lab and calibration run inside the window without granting system access. System input correction is experimental. Do not rely on drag cancellation for consequential work until it has been tested with your apps.

## Try it

1. Open **Steady Lab**. Compare the orange simulated movement and blue filtered movement. Change the filter, frequency, amplitude, and strength. The tuned notch knows the simulated frequency and is available only in the Lab.
2. Choose **Try targets**. Click the rings with the small dot. View first-click accuracy and average time to a successful click in **Activity**.
3. Open **Calibration** and choose Quick or Comprehensive. Click Start and hold inside the target for ten seconds. Quick adds a target round. Comprehensive also includes tracing, clicks, and two drag placements. Try A and B and save either one or keep your settings.
4. Use **Profiles** to copy a setup, switch to another profile, or reset. Each profile shares its settings between mouse and trackpad. Steady saves settings and up to 20 result summaries per profile in a local JSON file under the app data directory. Raw calibration positions stay in memory during the exercise.
5. For the optional Mac system trial, choose **Try for 30s**. It adjusts movement only. Click protection and assisted dragging require full assistance. Allow Accessibility in System Settings if you want Steady to modify pointer events. You may need to reopen the app after granting access. First test on a disposable file. Check that the pointer, hover, and click agree.

### If Steady still asks for access

Use the waveform menu to quit every earlier copy. In **Settings**, use **Show in Finder** to select the running copy. In System Settings → Privacy & Security → Accessibility, check that the entry points to that copy. If the entry is stale, remove just Steady with the minus button and add that app with the plus button. Return to Steady and choose **Check again**. You may need to quit from the waveform menu and reopen the same app. Closing the window leaves Steady running.

Steady checks Accessibility trust and the ability to post pointer events separately. If posting remains blocked, allow the system-wide pointer control the app requires. Returning to Steady refreshes the status without starting assistance. The Lab and both calibration paths work without those permissions.

## Recovery

- Use the menu bar or **Control + Option + S** to pause or resume. Change shortcut letters in Settings. Escape pauses while the Steady window has focus.
- Use **Control + Option + D** or **Drag next item** for one assisted drag. Click to pick up, move, then click again to drop. Pause requests cancellation. A destination app may still accept a drop. Verify with a disposable item first.
- Closing the window keeps the menu bar controls available. Choose **Quit Steady** there to exit. Remove the app from Accessibility settings to revoke access.
- The input layer retries an unexpected timeout once when no drag is in progress. A failed retry or interruption during a drag leaves assistance paused. No manual pause is automatically reversed.

## Build for macOS

Use Xcode, CMake 3.24 or newer, Ninja, and the Qt 6.12 desktop SDK with Qt Quick, Controls, SVG, Widgets and Test. The preview uses Qt 6.12.1 for macOS. Set QT_ROOT to the SDK folder containing bin, lib, and qml.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="$QT_ROOT" -DCMAKE_OSX_ARCHITECTURES=arm64
cmake --build build
ctest --test-dir build --output-on-failure
open build/Steady.app
```

The GUI tests use disposable profiles and send events to the Qt test window only. Set `-DSTEADY_OFFSCREEN_FLOWS=ON` at configure time to run the interaction suite on a virtual screen, as in Windows CI. The app startup and packaged smoke checks still use the native platform. A separate process can run the packaged screen check with `Steady.app/Contents/MacOS/Steady --check`. The Mac lifecycle test `--window-check` closes and reopens the test window twice, checks that each page presents a frame, and verifies normal quit. It never binds shortcuts or controls the system pointer.

On macOS the 2D interface uses Qt Quick's software renderer to reduce the memory required for display buffers. For a comparison with Metal, run the app with `QSG_RHI_BACKEND=metal`.

Package a local preview with the official Qt SDK and Python 3. Use a new destination. The build tree has a separate development bundle identifier to keep test copies out of the installed app's privacy entry.

For system tests, set `STEADY_SIGN_IDENTITY` to your Apple Development identity and reuse it for updates. For example, `export STEADY_SIGN_IDENTITY="Apple Development"` works with a single matching identity. If unset or set to `-`, the script builds **Steady (Ad Hoc)** with its own bundle identifier. An ad-hoc rebuild can require a fresh grant. Keep one signed installation for everyday testing. See [Apple's explanation of code identity](https://developer.apple.com/documentation/technotes/tn3127-inside-code-signing-requirements). Neither option notarizes the app for distribution.

```sh
mkdir -p dist
python3 scripts/package_mac.py build "$QT_ROOT" dist/Steady.app
python3 scripts/archive_mac.py dist/Steady.app dist
cd dist && shasum -a 256 -c Steady-macOS-arm64.sha256
```

The preview lists bundled frameworks and plugins in `Contents/Resources/Dependencies`. With the official 6.12.1 SDK, the same directory includes the upstream SPDX inventories for Qt Base, Qt Declarative and Qt SVG. These inventories cover the broader SDK.

## Portable engine tests

```sh
cmake -S . -B build-core -DCORE_ONLY=ON
cmake --build build-core
ctest --test-dir build-core --output-on-failure
```

The C++20 engine in `core/` accepts timestamped coordinates. The Qt interface and the native input adapter use the same filters. The Mac event tap runs on a dedicated thread. Chart drawing, frequency estimation, and file writes stay outside the event callback.

## Release status

See [validation](VALIDATION.md) for the manual checks and acceptance criteria. No clinical or real-world efficacy claim is made. A project license and third-party notices need confirmation before general distribution. Qt is a separate dependency with [module-specific terms](https://doc.qt.io/qt-6/licensing.html).

## Windows preview

Use Visual Studio 2022 with the Desktop C++ workload, CMake, PowerShell and 7-Zip. Run `./scripts/build_windows.ps1` at the repository root. With no QT_ROOT it downloads and verifies pinned Qt 6.12.1 MSVC archives. The script builds the x64 desktop app, runs the engine and window tests, and creates `dist/Steady-windows-x64.zip` and its SHA-256 checksum. It verifies Microsoft's signature on the included x64 runtime installer. It extracts a clean copy and launches the app with the developer SDK removed from the search path. The installer is never run by the build script.

The installer comes from Visual Studio or the [official Microsoft download](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist?view=msvc-170). Review the [Microsoft redistribution terms](https://learn.microsoft.com/en-us/cpp/windows/redistributing-visual-cpp-files?view=msvc-170) and [Qt deployment guidance](https://doc.qt.io/qt-6/windows-deployment.html) before distributing a binary.

For a local test, extract the ZIP, install the included runtime if needed and open `Steady/App/Steady.exe`. Use Ctrl + Alt + S to pause and Ctrl + Alt + D to arm a drag. The Win32 adapter is experimental. Work in ordinary desktop windows. Windows can restrict input to elevated windows and silently remove stalled hooks. Mouse and precision touchpad checks, scaled displays, Narrator, recovery and latency still need Windows hardware validation. The build workflow does not publish a release.
