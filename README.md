# Steady

Steady is an offline desktop utility for people who want more control over involuntary pointer movement. It combines adjustable smoothing, click protection, on-demand dragging, and two guided calibration paths. The first target is Apple Silicon on macOS 14.4 or later.

**Development preview.** Steady starts paused. The Lab and calibration run inside the window without granting system access. System input correction is experimental. Do not rely on drag cancellation for consequential work until it has been tested with your apps.

## Try it

1. Open **Steady Lab**. Compare the orange simulated movement and blue filtered movement. Change the filter, frequency, amplitude, and strength. The tuned notch knows the simulated frequency and is available only in the Lab.
2. Choose **Try targets**. Click the rings with the small dot. View first-click accuracy and average time to a successful click in **Activity**.
3. Open **Calibration** and choose Quick or Comprehensive. Click Start and hold inside the target for ten seconds. Quick adds a target round. Comprehensive also includes tracing, clicks, and two drag placements. Try A and B and save either one or keep your settings.
4. Use **Profiles** to copy a setup, switch to another profile, or reset. Each profile shares its settings between mouse and trackpad. Steady saves settings and up to 20 result summaries per profile in a local JSON file under the app data directory. Raw calibration positions stay in memory during the exercise.
5. For the optional Mac system trial, choose **Try for 30s**. It adjusts movement only. Click protection and assisted dragging require full assistance. Allow Accessibility in System Settings if you want Steady to modify pointer events. You may need to reopen the app after granting access. First test on a disposable file. Check that the pointer, hover, and click agree.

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

The GUI tests use disposable profiles and send events to the Qt test window only. Set `-DSTEADY_OFFSCREEN_FLOWS=ON` at configure time to run the interaction suite on a virtual screen, as in Windows CI. The app startup and packaged smoke checks still use the native platform. A separate process can run the packaged screen check with `Steady.app/Contents/MacOS/Steady --check`.

Create a local, ad-hoc signed preview with the official Qt SDK and Python 3. The destination must be new.

```sh
mkdir -p dist
python3 scripts/package_mac.py build "$QT_ROOT" dist/Steady.app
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

Use Visual Studio 2022 with the Desktop C++ workload, CMake, PowerShell and 7-Zip. Run `./scripts/build_windows.ps1` at the repository root. With no QT_ROOT it downloads and verifies pinned Qt 6.12.1 MSVC archives. The script builds the x64 desktop app, runs the same engine and window tests, and checks the packaged executable in dist.

On a separate test machine, install the x64 Visual C++ runtime before using the unpacked preview. Use Ctrl + Alt + S to pause and Ctrl + Alt + D to arm a drag. The Win32 adapter is experimental. Work in ordinary desktop windows. Windows can restrict input to elevated windows and silently remove stalled hooks. Mouse and precision touchpad checks, scaled displays, Narrator, recovery and latency still need Windows hardware validation. The build workflow does not publish a release.
