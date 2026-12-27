# Run from the repository root in PowerShell with VS 2022 and 7-Zip.
$ErrorActionPreference = "Stop"
$qt = $env:QT_ROOT
if (!$qt) {
    $qt = Join-Path $env:TEMP 'steady-qt-6.12.1'
    $base = 'https://download.qt.io/online/qtsdkrepository/windows_x86/desktop/qt6_6121/qt6_6121_msvc2022_64/qt.qt6.6121.win64_msvc2022_64/6.12.1-0-202611180427'
    foreach ($item in Get-Content scripts/qt-windows.sha256) {
        $archive, $digest = $item.Split(' ')
        $path = Join-Path $env:TEMP $archive
        curl.exe -fLsS --retry 3 "$base$archive" -o $path
        if ($LASTEXITCODE -or (Get-FileHash $path).Hash -ne $digest) {throw "Could not verify $archive"}
        7z x -y "-o$qt" "$path" | Out-Null
        if ($LASTEXITCODE) { throw 'Extraction failed' }
    }
    Set-Content "$qt/bin/qt.conf" "[Paths]`nPrefix=.." -Encoding ascii
}
$env:PATH = "$qt/bin;$env:PATH"
$env:QSG_RHI_BACKEND = 'd3d11'
$env:QT_QUICK_BACKEND = 'software'
$offscreen = if ($env:GITHUB_ACTIONS -eq 'true') { 'ON' } else { 'OFF' }
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 "-DCMAKE_PREFIX_PATH=$qt" "-DSTEADY_OFFSCREEN_FLOWS=$offscreen"
if ($LASTEXITCODE) { throw 'Configure failed' }
cmake --build build --config Release --parallel 4
if ($LASTEXITCODE) { throw 'Build failed' }
ctest --test-dir build -C Release --verbose --output-on-failure
if ($LASTEXITCODE) { throw 'Tests failed' }
New-Item -Type Directory -Force dist | Out-Null
Copy-Item build/Release/Steady.exe dist/
windeployqt --release --qmldir ui --no-translations dist/Steady.exe
if ($LASTEXITCODE) { throw 'Qt deployment failed' }
$env:PATH = $env:PATH.Replace("$qt/bin;", "")
$check = Start-Process dist/Steady.exe -ArgumentList "--check" -PassThru -Wait
if ($check.ExitCode -ne 0) { throw 'Packaged smoke test failed' }
