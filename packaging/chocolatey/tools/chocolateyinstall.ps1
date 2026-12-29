$ErrorActionPreference = 'Stop'

$packageName = 'bloody-web'
$toolsDir = Split-Path -Parent $MyInvocation.MyCommand.Definition
$url64 = 'https://github.com/poise52/bloody-web/releases/download/v0.1.0/bloody-web-windows-x86_64.exe'
$checksum64 = '0000000000000000000000000000000000000000000000000000000000000000'
$filePath = Join-Path $toolsDir 'bloody-web.exe'

Get-ChocolateyWebFile `
  -PackageName $packageName `
  -FileFullPath $filePath `
  -Url64bit $url64 `
  -Checksum64 $checksum64 `
  -ChecksumType64 'sha256'
