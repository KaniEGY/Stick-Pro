# SPDX-License-Identifier: GPL-2.0-or-later
# Side-by-side installer: never overwrite a running version or user documents.
[CmdletBinding()]
param(
  [Parameter(Mandatory=$true)][string]$Archive,
  [Parameter(Mandatory=$true)][string]$DestinationParent,
  [Parameter(Mandatory=$true)][ValidatePattern('^(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})$')][string]$Version,
  [Parameter(Mandatory=$true)][ValidatePattern('^[a-fA-F0-9]{64}$')][string]$Sha256
)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.IO.Compression,System.IO.Compression.FileSystem
$parent=(Resolve-Path -LiteralPath $DestinationParent).Path
if(!(Test-Path -LiteralPath $parent -PathType Container)){throw 'Destination is not a folder'}
if((Get-Item -LiteralPath $parent).Attributes -band [IO.FileAttributes]::ReparsePoint){throw 'Destination cannot be a reparse point'}
$target=Join-Path $parent "StickPro-v$Version"
if(Test-Path -LiteralPath $target){throw 'Version already exists; no overwrite'}
$archivePath=(Resolve-Path -LiteralPath $Archive).Path
if((Get-Item -LiteralPath $archivePath).Length -gt 1610612736){throw 'Archive too large'}
# Hash and extract from the SAME read-only handle to prevent a file swap.
$stream=[IO.File]::Open($archivePath,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
$stage=Join-Path $parent ('.stickpro-update-'+[Guid]::NewGuid().ToString('N'))
$created=$false
try{
  $sha=[Security.Cryptography.SHA256]::Create()
  try{$actual=([BitConverter]::ToString($sha.ComputeHash($stream))).Replace('-','').ToLowerInvariant()}finally{$sha.Dispose()}
  if($actual -ne $Sha256.ToLowerInvariant()){throw 'SHA-256 verification failed'}
  $stream.Position=0
  $zip=[IO.Compression.ZipArchive]::new($stream,[IO.Compression.ZipArchiveMode]::Read,$true)
  try{
    if($zip.Entries.Count -gt 100000){throw 'Too many archive entries'}
    $seen=New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
    $total=[long]0
    $prefix=[IO.Path]::GetFullPath($stage)+[IO.Path]::DirectorySeparatorChar
    foreach($entry in $zip.Entries){
      $name=$entry.FullName.Replace('\','/')
      if($name -eq 'StickPro-Preview/'){continue}
      if(!$name.StartsWith('StickPro-Preview/',[StringComparison]::Ordinal)){throw "Unexpected archive root: $name"}
      $rel=$name.Substring('StickPro-Preview/'.Length).TrimEnd('/')
      if(!$rel -or $rel.Length -gt 230){throw 'Invalid entry path'}
      foreach($part in $rel.Split('/')){
        if(!$part -or $part -eq '.' -or $part -eq '..' -or $part -match '[<>:"|?*\x00-\x1f]' -or $part.EndsWith('.') -or $part.EndsWith(' ') -or $part -match '^(CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])(\.|$)'){throw "Unsafe entry: $name"}
      }
      $path=[IO.Path]::GetFullPath((Join-Path $stage $rel))
      if(!$path.StartsWith($prefix,[StringComparison]::OrdinalIgnoreCase) -or !$seen.Add($path)){throw "Unsafe or duplicate path: $name"}
      $unixType=($entry.ExternalAttributes -shr 16) -band 61440
      if($unixType -eq 40960 -or ($entry.ExternalAttributes -band 1024)){throw "Symlink/reparse entry: $name"}
      $total+=$entry.Length
      if($entry.Length -gt 1073741824 -or $total -gt 4294967296){throw 'Expanded archive too large'}
    }
    New-Item -ItemType Directory -Path $stage | Out-Null
    $created=$true
    foreach($entry in $zip.Entries){
      $name=$entry.FullName.Replace('\','/')
      if($name -eq 'StickPro-Preview/'){continue}
      $path=Join-Path $stage ($name.Substring('StickPro-Preview/'.Length).TrimEnd('/'))
      if($name.EndsWith('/')){[IO.Directory]::CreateDirectory($path)|Out-Null;continue}
      [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($path))|Out-Null
      $entryStream=$entry.Open()
      try{
        $out=[IO.File]::Open($path,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None)
        try{
          $buffer=New-Object byte[] 65536
          $written=[long]0
          while(($n=$entryStream.Read($buffer,0,$buffer.Length)) -gt 0){
            $written+=$n
            if($written -gt $entry.Length){throw 'Expanded entry exceeds declared size'}
            $out.Write($buffer,0,$n)
          }
          if($written -ne $entry.Length){throw 'Truncated archive entry'}
        }finally{$out.Dispose()}
      }finally{$entryStream.Dispose()}
    }
  }finally{$zip.Dispose()}
  foreach($file in @('bin\StickPro.exe','bin\krita.dll','bin\Qt5Core.dll','stick-pro-update.ps1','stick-pro-version.txt')){
    if(!(Test-Path -LiteralPath (Join-Path $stage $file) -PathType Leaf)){throw "Missing runtime file: $file"}
  }
  if((Get-Content -LiteralPath (Join-Path $stage 'stick-pro-version.txt') -Raw).Trim() -ne $Version){throw 'Package version mismatch'}
  if(Test-Path -LiteralPath $target){throw 'Version already exists; no overwrite'}
  [IO.Directory]::Move($stage,$target)
  $created=$false
  Write-Host "Installed: $target"
}finally{
  $stream.Dispose()
  if($created -and (Test-Path -LiteralPath $stage)){Remove-Item -LiteralPath $stage -Recurse -Force}
}
