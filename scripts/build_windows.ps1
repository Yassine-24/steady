# Run from the repository root in PowerShell with VS 2022 and 7-Zip.
$ErrorActionPreference = "Stop"
$saved = @{}
foreach ($name in 'PATH', 'QSG_RHI_BACKEND', 'QT_QUICK_BACKEND', 'QT_PLUGIN_PATH', 'QML_IMPORT_PATH', 'QML2_IMPORT_PATH') {
    $saved[$name] = [Environment]::GetEnvironmentVariable($name, 'Process')
}
try {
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
    # Stage into a new directory so leftover Qt DLLs cannot mask missing dependencies.
    $stage = Join-Path $env:TEMP ("steady-preview-" + [guid]::NewGuid())
    New-Item -Type Directory -Path $stage | Out-Null
    try {
        $payload = Join-Path $stage 'Steady'
        $bundle = Join-Path $payload 'App'
        New-Item -ItemType Directory -Path $bundle -Force | Out-Null
        Copy-Item build/Release/Steady.exe $bundle
        windeployqt --release --qmldir ui --no-translations --no-compiler-runtime "$bundle/Steady.exe"
        if ($LASTEXITCODE) { throw 'Qt deployment failed' }

        # Include the official redistributable installer without installing it
        # or copying individual development-machine runtime libraries.
        $redist = Join-Path $payload 'VC_redist.x64.exe'
        $locator = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
        $local = $null
        if (Test-Path $locator) {
            $vs = & $locator -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
            if ($vs) {
                $local = Get-ChildItem "$vs/VC/Redist/MSVC/*/vc_redist.x64.exe" -File -ErrorAction SilentlyContinue |
                    Sort-Object { $_.VersionInfo.FileVersionRaw } -Descending | Select-Object -First 1
            }
        }
        if ($local) {
            Copy-Item -LiteralPath $local.FullName -Destination $redist
        } else {
            curl.exe -fLsS --retry 3 'https://aka.ms/vc14/vc_redist.x64.exe' -o $redist
            if ($LASTEXITCODE) { throw 'Could not retrieve the Microsoft runtime installer' }
        }
        $publisher = Get-AuthenticodeSignature -LiteralPath $redist
        if ($publisher.Status -ne 'Valid' -or $publisher.SignerCertificate.Subject -notmatch 'CN=Microsoft Corporation(,|$)') {
            throw 'Could not confirm the Microsoft signature on the x64 runtime installer'
        }
        Write-Host "Verified Microsoft runtime installer $((Get-Item $redist).VersionInfo.FileVersion)"
        Copy-Item scripts/Windows-Start.txt "$payload/Start here.txt"
        New-Item -ItemType Directory -Force dist | Out-Null
        $zip = Join-Path $stage 'Steady-windows-x64.zip'
        Push-Location $stage
        try {
            7z a -tzip -mx=5 $zip Steady | Out-Null
            if ($LASTEXITCODE) { throw 'Could not create preview archive' }
        } finally {
            Pop-Location
        }

        $fresh = Join-Path $stage 'Fresh install'
        7z x -y "-o$fresh" $zip | Out-Null
        if ($LASTEXITCODE) { throw 'Preview archive extraction failed' }
        $installed = Join-Path $fresh 'Steady'
        if ((Get-FileHash "$installed/VC_redist.x64.exe").Hash -ne (Get-FileHash $redist).Hash) {
            throw 'Redistributable did not survive packaging'
        }
        $env:PATH = "$env:SystemRoot\System32;$env:SystemRoot"
        $env:QT_PLUGIN_PATH = $null
        $env:QML_IMPORT_PATH = $null
        $env:QML2_IMPORT_PATH = $null
        $check = Start-Process "$installed/App/Steady.exe" -WorkingDirectory $fresh -ArgumentList "--check" -PassThru -Wait
        if ($check.ExitCode -ne 0) { throw 'Packaged smoke test failed' }
        Write-Host 'Verified extracted Windows preview with the system PATH'
        Copy-Item $zip 'dist/Steady-windows-x64.zip' -Force
        (Get-FileHash $zip).Hash + '  Steady-windows-x64.zip' |
            Set-Content dist/Steady-windows-x64.sha256 -Encoding ascii
    } finally {
        Remove-Item -LiteralPath $stage -Recurse -Force
    }
} finally {
    foreach ($name in $saved.Keys) {
        [Environment]::SetEnvironmentVariable($name, $saved[$name], 'Process')
    }
}
