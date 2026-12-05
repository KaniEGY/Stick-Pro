# SPDX-License-Identifier: GPL-2.0-or-later
[CmdletBinding()]
param(
  [Parameter(Mandatory=$true)][string]$DependencyPrefix,
  [string]$BuildDir = "",
  [string]$InstallDir = "",
  [switch]$Qt6
)
$ErrorActionPreference = "Stop"
$src = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$deps = (Resolve-Path $DependencyPrefix).Path
if (-not $BuildDir) { $BuildDir = Join-Path $src "build-stick-pro" }
if (-not $InstallDir) { $InstallDir = Join-Path $src "install-stick-pro" }
$opts = @("-DCMAKE_BUILD_TYPE=Release", "-DCMAKE_PREFIX_PATH=$deps", "-DCMAKE_INSTALL_PREFIX=$InstallDir", "-DENABLE_UPDATERS=OFF", "-DBUILD_TESTING=ON")
if ($Qt6) { $opts += @("-DBUILD_WITH_QT6=ON", "-DALLOW_UNSTABLE=QT6") }
cmake -S $src -B $BuildDir -G Ninja @opts
if ($LASTEXITCODE -ne 0) { throw "Krita configure failed; check dependency prefix and toolchain." }
cmake --build $BuildDir --parallel
if ($LASTEXITCODE -ne 0) { throw "Native build failed." }
cmake --install $BuildDir
if ($LASTEXITCODE -ne 0) { throw "Installation failed." }
Write-Host "Development install: $InstallDir (use a disposable Windows profile; not a public release)."
