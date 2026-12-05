# SPDX-License-Identifier: GPL-2.0-or-later
[CmdletBinding()]
param(
  [Parameter(Mandatory=$true)][string]$DependencyPrefix,
  [string]$BuildDir = "",
  [string]$InstallDir = "",
  [int]$Jobs = 4,
  [switch]$Qt6,
  [switch]$ConfigureOnly
)
$ErrorActionPreference = "Stop"
$src = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$deps = (Resolve-Path $DependencyPrefix).Path
if (-not $BuildDir) { $BuildDir = Join-Path $src "build-stick-pro" }
if (-not $InstallDir) { $InstallDir = Join-Path $src "install-stick-pro" }
$opts = @("-DCMAKE_BUILD_TYPE=Release", "-DCMAKE_PREFIX_PATH=$deps", "-DCMAKE_INSTALL_PREFIX=$InstallDir", "-DENABLE_UPDATERS=OFF", "-DBUILD_TESTING=OFF", "-DKRITA_ENABLE_PCH=OFF", "-DHIDE_SAFE_ASSERTS=OFF")
if ($Qt6) { $opts += @("-DBUILD_WITH_QT6=ON", "-DALLOW_UNSTABLE=QT6") }
else { $opts += "-DBUILD_WITH_QT6=OFF" }
cmake -S $src -B $BuildDir -G Ninja @opts
if ($LASTEXITCODE -ne 0) { throw "Krita configure failed; check dependency prefix and toolchain." }
if ($ConfigureOnly) { return }
cmake --build $BuildDir --parallel $Jobs
if ($LASTEXITCODE -ne 0) { throw "Native build failed." }
cmake --install $BuildDir
if ($LASTEXITCODE -ne 0) { throw "Installation failed." }
$exe = Join-Path $InstallDir "bin\StickPro.exe"
if (-not (Test-Path $exe -PathType Leaf)) { throw "StickPro.exe missing after installation." }
Write-Host "Development executable: $exe (use a disposable Windows profile; not a public release)."
