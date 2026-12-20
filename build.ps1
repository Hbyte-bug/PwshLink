$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$src = Join-Path $root 'src'
$out = Join-Path $root 'build'
New-Item -ItemType Directory -Force -Path $out | Out-Null
$files = Get-ChildItem -LiteralPath $src -Filter '*.cpp' | ForEach-Object { $_.FullName }
$exe = Join-Path $out 'pwshclink.exe'
& g++ -std=c++17 -O2 -Wall -Wextra -municode -DNOMINMAX -DWIN32_LEAN_AND_MEAN -static-libgcc -static-libstdc++ -o $exe @files -luser32
if ($LASTEXITCODE -ne 0) { throw "g++ failed: $LASTEXITCODE" }
Copy-Item -LiteralPath (Join-Path $root 'scripts\pwshclink-server.ps1') -Destination $out -Force
Write-Output "Built $exe"
Get-Item -LiteralPath $exe | Select-Object FullName,Length | Format-List | Out-String
