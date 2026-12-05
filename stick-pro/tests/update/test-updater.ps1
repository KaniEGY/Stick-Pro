# SPDX-License-Identifier: GPL-2.0-or-later
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.IO.Compression,System.IO.Compression.FileSystem
$helper=(Resolve-Path (Join-Path $PSScriptRoot '../../stick-pro-update.ps1')).Path
$root=Join-Path ([IO.Path]::GetTempPath()) ('stickpro-test-'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory $root | Out-Null
try {
  $dest=Join-Path $root 'destination with spaces'
  New-Item -ItemType Directory $dest | Out-Null
  function New-TestArchive([string]$name,[string]$version,[string]$extra=''){
    $path=Join-Path $root $name
    $z=[IO.Compression.ZipFile]::Open($path,[IO.Compression.ZipArchiveMode]::Create)
    try {
      $files=@{'bin/StickPro.exe'='test-exe';'bin/krita.dll'='test-engine';'bin/Qt5Core.dll'='test-qt';'stick-pro-update.ps1'='test-helper';'stick-pro-version.txt'=$version}
      foreach($key in $files.Keys){
        $entry=$z.CreateEntry("StickPro-Preview/$key")
        $writer=[IO.StreamWriter]::new($entry.Open())
        try{$writer.Write($files[$key])}finally{$writer.Dispose()}
      }
      if($extra){
        $entry=$z.CreateEntry($extra)
        $writer=[IO.StreamWriter]::new($entry.Open())
        try{$writer.Write('unexpected')}finally{$writer.Dispose()}
      }
    }finally{$z.Dispose()}
    return $path
  }
  function Invoke-Case([string]$path,[string]$version,[bool]$success,[string]$digest=''){
    if(!$digest){$digest=(Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash}
    $worked=$false
    try{ & $helper -Archive $path -DestinationParent $dest -Version $version -Sha256 $digest; $worked=$true }catch{Write-Host "Installer rejected package: $_"}
    if($worked -ne $success){throw "Unexpected result for $path"}
    if(@(Get-ChildItem -LiteralPath $dest -Force -Filter '.stickpro-update-*').Count){throw 'Staging cleanup failed'}
  }
  $valid=New-TestArchive 'valid.zip' '1.2.3'
  Invoke-Case $valid '1.2.3' $true
  $existing=Join-Path $dest 'StickPro-v1.2.3/bin/StickPro.exe'
  if((Get-Content -LiteralPath $existing -Raw) -ne 'test-exe'){throw 'Installation content mismatch'}
  Invoke-Case $valid '1.2.3' $false
  Invoke-Case $valid '1.2.4' $false
  Invoke-Case $valid '1.2.5' $false ('0'*64)
  $evil=New-TestArchive 'traversal.zip' '1.2.6' 'StickPro-Preview/../../outside.txt'
  Invoke-Case $evil '1.2.6' $false
  $evil=New-TestArchive 'reserved.zip' '1.2.7' 'StickPro-Preview/bin/CON.txt'
  Invoke-Case $evil '1.2.7' $false
  $evil=New-TestArchive 'duplicate.zip' '1.2.8' 'StickPro-Preview/BIN/STICKPRO.EXE'
  Invoke-Case $evil '1.2.8' $false
  if(Test-Path (Join-Path $root 'outside.txt')){throw 'Archive traversal wrote outside the install folder'}
  if(@(Get-ChildItem -LiteralPath $dest -Directory).Count -ne 1){throw 'Failed update created a version folder'}
  if((Get-Content -LiteralPath $existing -Raw) -ne 'test-exe'){throw 'Old version modified'}
  Write-Host 'All updater installation tests passed'
}finally{Remove-Item -LiteralPath $root -Recurse -Force}
