# SPDX-License-Identifier: GPL-3.0-only
# Build the application first. Use an empty installation prefix for each release.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Build,
    [Parameter(Mandatory)][string]$WixBin,
    [Parameter(Mandatory)][string]$Output,
    [string]$Config = 'RelWithDebInfo',
    [switch]$SkipInstall
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path "$PSScriptRoot/../../..").Path
$Build = (Resolve-Path -LiteralPath $Build).Path
$WixBin = (Resolve-Path -LiteralPath $WixBin).Path
$Output = [IO.Path]::GetFullPath($Output)
$env:Path = "$WixBin;$env:Path"

function Read-FermataSetting([string]$Name) {
    $pattern = '^set\(' + $Name + ' "([^"]*)"\)'
    $match = Select-String -LiteralPath "$Build/CPackConfig.cmake" -Pattern $pattern
    if (!$match) { throw "Missing $Name in CPack configuration" }
    return $match.Matches[0].Groups[1].Value
}

function Invoke-FermataTool([string]$Tool, [string[]]$Arguments) {
    & $Tool @Arguments
    if ($LASTEXITCODE) { throw "$Tool failed with exit code $LASTEXITCODE" }
}

$dirs = Read-FermataSetting 'CPACK_INSTALLED_DIRECTORIES'
if (!$dirs.EndsWith(';.')) { throw 'Configure CMake with -DMUE_PACK_INSTALL_DIR=ON' }
$stage = $dirs.Split(';')[0]
$version = Read-FermataSetting 'CPACK_PACKAGE_VERSION'
$name = "MuseScoreFermata-$version-win64"
$exe = "$stage/bin/MuseScoreFermata5.exe"
$work = "$Build/fermata-package"
if (!$SkipInstall) {
    # The desktop target can run the install step after linking. Accept its
    # matching executable, but never mix a different build into this payload.
    if ((Test-Path -LiteralPath $stage) -and (Get-ChildItem -LiteralPath $stage -Force)) {
        if (!(Test-Path -LiteralPath $exe) -or
            (Get-FileHash -LiteralPath $exe).Hash -ne (Get-FileHash -LiteralPath "$Build/$Config/MuseScoreFermata5.exe").Hash) {
            throw 'Use a clean CMAKE_INSTALL_PREFIX for this build.'
        }
    }
    Invoke-FermataTool cmake @('--install', $Build, '--config', $Config)
    Invoke-FermataTool windeployqt @('--release', '--no-compiler-runtime', '--dir', $stage, '--libdir', "$stage/bin",
        '--qmldir', "$root/src",
        '--qmldir', "$root/muse/framework", '--plugindir', "$stage/bin", '--qml-deploy-dir', "$stage/qml",
        '--translationdir', "$stage/translations", $exe)
    $qt = Split-Path (Get-Command windeployqt).Source -Parent
    Copy-Item -LiteralPath "$qt/../plugins/platforms/qoffscreen.dll" -Destination "$stage/bin/platforms"
    Set-Content -LiteralPath "$stage/bin/qt.conf" -Value "[Paths]`nPrefix = ..`nPlugins = bin" -Encoding ascii
    Copy-Item -LiteralPath "$root/LICENSE.txt" -Destination $stage
}
foreach ($file in @($exe, "$stage/bin/platforms/qwindows.dll", "$stage/bin/platforms/qoffscreen.dll",
                    "$stage/bin/Qt6Core.dll", "$stage/qml/QtQuick/qmldir", "$stage/LICENSE.txt")) {
    if (!(Test-Path -LiteralPath $file)) { throw "Incomplete installation, missing $file" }
}
if (Test-Path -LiteralPath "$stage/bin/MuseScoreStudio5.exe") { throw 'Mixed upstream and Fermata payload' }
New-Item -ItemType Directory -Force -Path $Output,$work | Out-Null
# The MNX dependency also installs C++ headers, a static library and a
# pkg-config file with absolute build paths. Keep those in the build tree.
$ignore = '/(include/mnxdom/|lib/mnxdom[.]lib$|lib/pkgconfig/mnxdom[.]pc$)'
Invoke-FermataTool cpack @('--config', "$Build/CPackConfig.cmake", '-C', $Config, '-G', 'WIX',
    '-D', "CPACK_IGNORE_FILES=$ignore",
    '-B', $work, '-D', "CPACK_WIX_ROOT=$WixBin", '-D', "CPACK_PACKAGE_FILE_NAME=$name")
$msi = "$Output/$name.msi"
Copy-Item -LiteralPath "$work/$name.msi" -Destination $msi
Invoke-FermataTool "$WixBin/candle.exe" @('-nologo', '-ext', 'WixBalExtension', "-dVersion=$version",
    "-dPackage=$msi", "-dIcon=$root/share/icons/FermataAppIcon.ico", "-dLicense=$PSScriptRoot/Installer/LICENSE.rtf",
    '-out', "$work/FermataBundle.wixobj", "$PSScriptRoot/Installer/FermataBundle.wxs")
$setup = "$Output/$name-setup.exe"
Invoke-FermataTool "$WixBin/light.exe" @('-nologo', '-ext', 'WixBalExtension', '-spdb', '-out', $setup, "$work/FermataBundle.wixobj")
$archive = "$Output/$name.zip"
Invoke-FermataTool tar.exe @('-a', '-cf', $archive, '-C', $stage, '--exclude', './include/mnxdom',
    '--exclude', './lib/mnxdom.lib', '--exclude', './lib/pkgconfig/mnxdom.pc', '.')
Get-FileHash -Algorithm SHA256 -LiteralPath $msi,$setup,$archive | ForEach-Object {
    "$($_.Hash.ToLowerInvariant())  $(Split-Path $_.Path -Leaf)"
} | Set-Content -LiteralPath "$Output/SHA256SUMS.txt" -Encoding ascii
