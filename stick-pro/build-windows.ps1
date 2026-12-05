# SPDX-License-Identifier: GPL-2.0-or-later
[CmdletBinding()]
param(
  [Parameter(Mandatory=$true)][string]$DependencyPrefix,
  [string]$BuildDir = "",
  [string]$InstallDir = "",
  [int]$Jobs = 4,
  [string]$CompilerBin = "",
  [string]$LogDir = "",
  [switch]$SkipConfigure,
  [switch]$Qt6,
  [switch]$ConfigureOnly
)
$ErrorActionPreference = "Stop"
if ($Jobs -lt 1) { throw "Jobs must be positive." }
if ($ConfigureOnly -and $SkipConfigure) { throw "Choose ConfigureOnly or SkipConfigure, not both." }
if ($LogDir) { New-Item -ItemType Directory -Force $LogDir | Out-Null }
function Invoke-CMakeStep {
    param([string]$Name,[string[]]$Arguments)
    Write-Host "=== $Name ==="
    if ($LogDir) {
        # Keep live output in GitHub job logs AND a downloadable diagnostic.
        & cmake @Arguments 2>&1 | Tee-Object -FilePath (Join-Path $LogDir "$Name.log")
    } else { & cmake @Arguments }
    if ($LASTEXITCODE -ne 0) { throw "CMake $Name failed with exit code $LASTEXITCODE." }
}
$src = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$deps = (Resolve-Path $DependencyPrefix).Path
if (-not $BuildDir) { $BuildDir = Join-Path $src "build-stick-pro" }
if (-not $InstallDir) { $InstallDir = Join-Path $src "install-stick-pro" }
$opts = @("-DCMAKE_BUILD_TYPE=Release", "-DCMAKE_PREFIX_PATH=$deps", "-DCMAKE_INSTALL_PREFIX=$InstallDir", "-DENABLE_UPDATERS=OFF", "-DBUILD_TESTING=OFF", "-DKRITA_ENABLE_PCH=OFF", "-DHIDE_SAFE_ASSERTS=OFF")
if ($Qt6) { $opts += @("-DBUILD_WITH_QT6=ON", "-DALLOW_UNSTABLE=QT6") }
else { $opts += "-DBUILD_WITH_QT6=OFF" }
if ($CompilerBin) {
    $compilerRoot=(Resolve-Path $CompilerBin).Path
    $cc=Join-Path $compilerRoot "clang.exe"
    $cxx=Join-Path $compilerRoot "clang++.exe"
    if (!(Test-Path $cc) -or !(Test-Path $cxx)) { throw "LLVM-MinGW clang executables missing." }
    & $cxx --version
    if ($LASTEXITCODE -ne 0) { throw "Compiler cannot run." }
    $env:PATH="$compilerRoot;$deps\bin;$env:PATH"
    $opts+=@("-DCMAKE_C_COMPILER=$cc","-DCMAKE_CXX_COMPILER=$cxx","-DCMAKE_C_COMPILER_TARGET=x86_64-w64-windows-gnu","-DCMAKE_CXX_COMPILER_TARGET=x86_64-w64-windows-gnu")
}
if (!$SkipConfigure) {
    Invoke-CMakeStep -Name configure -Arguments (@("-S",$src,"-B",$BuildDir,"-G","Ninja")+$opts)
}
if ($ConfigureOnly) { return }
if (!(Test-Path (Join-Path $BuildDir "CMakeCache.txt"))) { throw "Configure must succeed before building." }
Invoke-CMakeStep -Name compile -Arguments @("--build",$BuildDir,"--parallel","$Jobs")
Invoke-CMakeStep -Name install -Arguments @("--install",$BuildDir)
$exe = Join-Path $InstallDir "bin\StickPro.exe"
if (-not (Test-Path $exe -PathType Leaf)) { throw "StickPro.exe missing after installation." }
Write-Host "Development executable: $exe (use a disposable Windows profile; not a public release)."
