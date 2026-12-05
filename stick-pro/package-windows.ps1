# SPDX-License-Identifier: GPL-2.0-or-later
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$InstallDir,
    [Parameter(Mandatory=$true)][string]$CompilerBin,
    [Parameter(Mandatory=$true)][string]$OutputDir
)
$ErrorActionPreference='Stop'
$src=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$install=(Resolve-Path $InstallDir).Path
$compiler=(Resolve-Path $CompilerBin).Path
New-Item -ItemType Directory -Force $OutputDir | Out-Null
$out=(Resolve-Path $OutputDir).Path
$stage=Join-Path $out 'StickPro-Preview'
if(Test-Path $stage){throw "Staging directory already exists: $stage"}
if(!(Test-Path (Join-Path $install 'bin\StickPro.exe'))){throw 'Native build missing'}
New-Item -ItemType Directory -Path $stage | Out-Null
# Keep the installation tree and Qt/KDE runtime layout. Omit only build-time
# headers, import libraries and debug symbols. Do not flatten plugin paths.
& robocopy $install $stage /E /XJ /R:2 /W:2 /NFL /NDL /NP /XD "$install\include" "$install\lib\cmake" "$install\lib\pkgconfig" "$install\share\ECM" /XF *.a *.lib *.pdb *.cmake *.pc
if($LASTEXITCODE -ge 8){throw "Runtime copy failed: $LASTEXITCODE"}
$bin=Join-Path $stage 'bin'
foreach($dll in @('libc++.dll','libunwind.dll','libwinpthread-1.dll','libssp-0.dll','libomp.dll')){
    if(Test-Path (Join-Path $bin $dll)){continue}
    foreach($dir in @($compiler,(Join-Path (Split-Path $compiler) 'x86_64-w64-mingw32\bin'))){
        $candidate=Join-Path $dir $dll
        if(Test-Path $candidate){Copy-Item $candidate $bin;break}
    }
}
foreach($item in @('bin\StickPro.exe','bin\StickPro.com','bin\krita.dll','bin\Qt5Core.dll','bin\Qt5Gui.dll','bin\Qt5Widgets.dll','share\krita','lib\kritaplugins')){
    if(!(Test-Path (Join-Path $stage $item))){throw "Required runtime item missing: $item"}
}
# The KDE dependency bundle's Qt plugin layout can differ between revisions.
# Derive its relative location from the installed Windows platform plugin.
$platforms=@(Get-ChildItem $stage -Recurse -File -Filter qwindows.dll | Where-Object {$_.Directory.Name -eq 'platforms'})
if($platforms.Count -ne 1){throw "Expected one Qt Windows platform plugin, found $($platforms.Count)"}
$pluginRoot=$platforms[0].Directory.Parent.FullName
$pluginRelative=[IO.Path]::GetRelativePath($stage,$pluginRoot).Replace('\','/')
@('[Paths]','Prefix = ..',"Plugins = $pluginRelative",'Translations = bin/translations') | Set-Content (Join-Path $bin 'qt.conf') -Encoding ascii
# Preserve upstream notices and link the exact corresponding source.
foreach($item in @('AUTHORS','COPYING','COPYING-CMAKE-SCRIPTS','LICENSES','STICK_PRO.md')){
    Copy-Item (Join-Path $src $item) $stage -Recurse -Force
}
$sha=(& git -C $src rev-parse HEAD).Trim()
if($LASTEXITCODE -ne 0 -or $sha -notmatch '^[0-9a-f]{40}$'){throw 'Cannot identify source revision'}
@("Stick Pro experimental Windows development build","Source: https://github.com/KaniEGY/Stick-Pro/tree/$sha","Based on KDE Krita. Not an official Krita release.","Use a disposable Windows profile. Not approved for public redistribution.","Audio effects may be disabled when Qt Multimedia is unavailable.") | Set-Content (Join-Path $stage 'PREVIEW-READ-ME.txt') -Encoding utf8
if(Test-Path (Join-Path $src 'dependency-revisions.log')){Copy-Item (Join-Path $src 'dependency-revisions.log') $stage}
$header=Get-Content (Join-Path $src 'libs\ui\StickProVersion.h') -Raw
if($header -notmatch '#define STICKPRO_VERSION "([0-9]+\.[0-9]+\.[0-9]+)"'){throw 'Missing Stick Pro version'}
$Matches[1] | Set-Content (Join-Path $stage 'stick-pro-version.txt') -Encoding ascii
Copy-Item (Join-Path $PSScriptRoot 'stick-pro-update.ps1') $stage
Write-Host "Staged runtime: $stage"
