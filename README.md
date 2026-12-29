# Steady

Steady is an offline desktop utility for people who want more control over involuntary pointer movement. It combines adjustable smoothing, click protection, on-demand dragging, and two guided calibration paths. The first target is Apple Silicon on macOS 14.4 or later.

**Development preview.** Steady starts paused. The Lab and calibration run inside the window without granting system access. System input correction is experimental. Do not rely on drag cancellation for consequential work until it has been tested with your apps.

## Set up Steady

### macOS

1. Install Xcode and its command-line tools (run `xcode-select --install` if needed), [CMake 3.24 or later](https://cmake.org/download/), [Ninja](https://ninja-build.org/), and Python 3. In the Qt Online Installer, select Qt 6.12.1 for macOS, then choose the desktop kit and the Qt Quick, Quick Controls, SVG, Widgets, Test, and Network modules. Qt’s [official macOS installation guide](https://doc.qt.io/qt-6.12/macos-installation.html) explains how to install it with the Qt Online Installer.
2. Clone this repository and enter the checkout.

   ```sh
   git clone https://github.com/Yassine-24/steady.git
   cd steady
   ```

3. Point `QT_ROOT` to the installed Qt folder. The path must contain `bin`, `lib`, and `qml`.

   ```sh
   export QT_ROOT="$HOME/Qt/6.12.1/macos"
   test -d "$QT_ROOT/qml" || { echo "Set QT_ROOT to your Qt 6.12.1 macOS installation" >&2; exit 1; }
   ```

4. Configure, build, and run the automated checks. Then open the local app.

   ```sh
   cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
     -DCMAKE_PREFIX_PATH="$QT_ROOT" -DCMAKE_OSX_ARCHITECTURES=arm64
   cmake --build build
   ctest --test-dir build --output-on-failure
   open build/Steady.app
   ```

The source build has a separate bundle identifier from the signed preview, so it may ask for Accessibility permission again. To build a signed local preview and installer archive, follow [Build for macOS](#build-for-macos) below.

### Windows

1. Install Visual Studio 2022 with **Desktop development with C++**, plus CMake, PowerShell, and [7-Zip](https://www.7-zip.org/).
2. Clone the repository in PowerShell and enter the checkout.

   ```powershell
   git clone https://github.com/Yassine-24/steady.git
   Set-Location steady
   ```

3. Run the build script. It downloads Qt 6.12.1 MSVC packages, verifies their SHA-256 hashes, builds Steady, runs the tests, and checks a clean extracted preview.

   ```powershell
   ./scripts/build_windows.ps1
   ```

4. Find the preview archive and checksum in `dist/`. Extract `Steady-windows-x64.zip` to a new folder and open `Steady/App/Steady.exe`. See [Start here](scripts/Windows-Start.txt) for the runtime installer and first-run notes.

## Try it

Start in **Settings** and select **Mouse** or **Trackpad**. The selector is manual. Switching modes pauses assistance. Each profile remembers both setups, including smoothing, click options and calibration. Mouse starts at 55% and 5 points of click tolerance. Trackpad starts at 42% and 3 points. Use the minus and plus buttons for adjustments without dragging. Appearance, shortcuts and recent activity are shared across modes within each profile.


1. Open **Steady Lab**. Compare the orange simulated movement and blue filtered movement. Change the filter, frequency, amplitude, and strength. With no saved tune, the Lab matches its notch to the simulation. With a saved tune, the Lab uses your measured frequency.
2. Choose **Try targets**. Click the rings with the small dot. Added shake is optional. View first-click accuracy and average time to a successful click in **Activity**.
3. Open **Calibration** and choose Quick or Full. Click Start once and rest your hand for ten seconds. Quick adds a target round. Full also includes tracing, clicks, and two drag placements. Try A and B and save either one or keep your settings.
4. Use **Profiles** to copy a setup, switch to another profile, or reset. The first launch imports the original profile into Mouse and keeps profiles.json intact. New changes go to profiles-v2.json. Steady saves settings and up to 20 result summaries per profile in a local JSON file under the app data directory. Raw calibration positions stay in memory during the exercise.
5. For the optional Mac system trial, choose **Try for 30s**. It adjusts movement only. Click protection and assisted dragging require full assistance. Allow Accessibility in System Settings if you want Steady to modify pointer events. You may need to reopen the app after granting access. First test on a disposable file. Check that the pointer, hover, and click agree.

### Optional tuned notch

Complete the resting test and save A or B. If both halves of the hold show a consistent repeating pattern, **Stabilization → Tuned notch** becomes available for this device. Choose it to target the measured frequency. Adaptive remains the default. A skipped hold preserves the previous tune. Saving a new hold without a reliable peak clears that tune and falls back to Adaptive if needed.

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

## Benchmarks

See [measured results](docs/RESULTS.md), [target replays](docs/BENCHMARK.md), [irregular input and confirmation](docs/ROBUSTNESS.md), and [calibration and notch](docs/NOTCH.md). Simulated results compare algorithms and presets on identical inputs.

## Release status

See [validation](VALIDATION.md) for the manual checks and acceptance criteria. No clinical or real-world efficacy claim is made. A project license and third-party notices need confirmation before general distribution. Qt is a separate dependency with [module-specific terms](https://doc.qt.io/qt-6/licensing.html).

## Windows preview

Use Visual Studio 2022 with the Desktop C++ workload, CMake, PowerShell and 7-Zip. Run `./scripts/build_windows.ps1` at the repository root. With no QT_ROOT it downloads and verifies pinned Qt 6.12.1 MSVC archives. The script builds the x64 desktop app, runs the engine and window tests, and creates `dist/Steady-windows-x64.zip` and its SHA-256 checksum. It verifies Microsoft's signature on the included x64 runtime installer. It extracts a clean copy and launches the app with the developer SDK removed from the search path. The installer is never run by the build script.

The installer comes from Visual Studio or the [official Microsoft download](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist?view=msvc-170). Review the [Microsoft redistribution terms](https://learn.microsoft.com/en-us/cpp/windows/redistributing-visual-cpp-files?view=msvc-170) and [Qt deployment guidance](https://doc.qt.io/qt-6/windows-deployment.html) before distributing a binary.

For a local test, extract the ZIP, install the included runtime if needed and open `Steady/App/Steady.exe`. Use Ctrl + Alt + S to pause and Ctrl + Alt + D to arm a drag. The Win32 adapter is experimental. Work in ordinary desktop windows. Windows can restrict input to elevated windows and silently remove stalled hooks. Mouse and precision touchpad checks, scaled displays, Narrator, recovery and latency still need Windows hardware validation. The build workflow does not publish a release.
