# SPDX-License-Identifier: GPL-2.0-or-later
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$Stage,
    [Parameter(Mandatory=$true)][string]$DiagnosticDir
)
$ErrorActionPreference='Stop'
$stage=(Resolve-Path $Stage).Path
$bin=Join-Path $stage 'bin'
New-Item -ItemType Directory -Force $DiagnosticDir | Out-Null
$diag=(Resolve-Path $DiagnosticDir).Path
# Test the staged bundle without build-tree or global Qt dependency paths.
$env:PATH="$bin;$env:SystemRoot\System32;$env:SystemRoot"
foreach($key in @('QT_PLUGIN_PATH','QT_QPA_PLATFORM_PLUGIN_PATH','QML_IMPORT_PATH','QML2_IMPORT_PATH','KRITA_PLUGIN_PATH','PYTHONPATH','PYTHONHOME','XDG_DATA_DIRS','KIS_TEST_PREFIX_PATH')){
    Remove-Item "Env:$key" -ErrorAction SilentlyContinue
}
$env:QT_QPA_PLATFORM='windows'
$env:QT_OPENGL='software'
$env:QT_LOGGING_RULES='*.debug=false'
$env:QT_DEBUG_PLUGINS='1'
function Invoke-BoundedProcess {
    param([string]$Name,[string]$Exe,[string]$Arguments,[int]$Seconds=120)
    $process=Start-Process -FilePath $Exe -ArgumentList $Arguments -WorkingDirectory $bin -RedirectStandardOutput (Join-Path $diag "$Name-out.log") -RedirectStandardError (Join-Path $diag "$Name-err.log") -PassThru
    try{
        if(!$process.WaitForExit($Seconds*1000)){throw "$Name timed out"}
        if($process.ExitCode -ne 0){throw "$Name failed: exit $($process.ExitCode)"}
    }finally{
        if(!$process.HasExited){Stop-Process -Id $process.Id -Force -ErrorAction SilentlyContinue}
        $process.Dispose()
    }
}
# Use a tiny BMP with known pixels; no Python, external image, or extra DLL required.
$input=Join-Path $diag 'input.bmp'
$output=Join-Path $diag 'export.png'
$fs=[IO.File]::Open($input,[IO.FileMode]::Create)
$bw=[IO.BinaryWriter]::new($fs)
try{
    $bw.Write([byte]66);$bw.Write([byte]77)
    $bw.Write([int]70);$bw.Write([int]0);$bw.Write([int]54)
    $bw.Write([int]40);$bw.Write([int]2);$bw.Write([int]2)
    $bw.Write([int16]1);$bw.Write([int16]24);$bw.Write([int]0)
    $bw.Write([int]16);$bw.Write([int]2835);$bw.Write([int]2835);$bw.Write([int]0);$bw.Write([int]0)
    $bw.Write([byte[]](0,0,255,0,255,0,0,0,255,0,0,255,255,255,0,0))
}finally{$bw.Dispose()}
$console=Join-Path $bin 'StickPro.com'
Invoke-BoundedProcess -Name version -Exe $console -Arguments '--version' -Seconds 45
Invoke-BoundedProcess -Name export -Exe $console -Arguments ('--nosplash --export --export-filename "{0}" "{1}"' -f $output,$input)
if(!(Test-Path $output)){throw 'Native export did not create a PNG'}
$bytes=[IO.File]::ReadAllBytes($output)
if($bytes.Length -lt 33 -or [BitConverter]::ToString($bytes,0,8) -ne '89-50-4E-47-0D-0A-1A-0A' -or [BitConverter]::ToString($bytes,16,8) -ne '00-00-00-02-00-00-00-02'){throw 'Exported PNG signature or dimensions invalid'}
Write-Host 'Native BMP open and PNG export passed'
# Verify the real GUI creates a visible top-level window, without asserting
# that automated startup is equivalent to a manual drawing/tablet test.
$gui=Start-Process -FilePath (Join-Path $bin 'StickPro.exe') -ArgumentList '--nosplash' -WorkingDirectory $bin -RedirectStandardOutput (Join-Path $diag 'gui-out.log') -RedirectStandardError (Join-Path $diag 'gui-err.log') -PassThru
try{
    $ready=$false
    for($i=0;$i -lt 90;$i++){
        Start-Sleep -Seconds 1
        $gui.Refresh()
        if($gui.HasExited){throw "GUI exited before startup: $($gui.ExitCode)"}
        if($gui.MainWindowHandle -ne [IntPtr]::Zero -and $gui.Responding){
            Write-Host "Native window: $($gui.MainWindowTitle)"
            if($gui.MainWindowTitle -match 'Stick Pro|Krita|StickPro'){$ready=$true;break}
        }
    }
    if(!$ready){throw 'Main editor window not detected'}
    Start-Sleep -Seconds 5
    $gui.Refresh()
    if($gui.HasExited -or !$gui.Responding){throw 'GUI stopped responding after startup'}
    Write-Host 'Native GUI startup passed'
    # Best-effort screenshot from the actual runner desktop, not a mockup.
    try{
        Add-Type -AssemblyName System.Windows.Forms,System.Drawing
        $screen=[Windows.Forms.Screen]::PrimaryScreen.Bounds
        $bitmap=[Drawing.Bitmap]::new($screen.Width,$screen.Height)
        $graphics=[Drawing.Graphics]::FromImage($bitmap)
        try{
            $graphics.CopyFromScreen($screen.Location,[Drawing.Point]::Empty,$screen.Size)
            $bitmap.Save((Join-Path $diag 'native-window.png'),[Drawing.Imaging.ImageFormat]::Png)
        }finally{$graphics.Dispose();$bitmap.Dispose()}
    }catch{Write-Warning "Desktop screenshot unavailable: $_"}
}finally{
    if(!$gui.HasExited){
        $null=$gui.CloseMainWindow()
        if(!$gui.WaitForExit(15000)){Stop-Process -Id $gui.Id -Force}
    }
    $gui.Dispose()
}
