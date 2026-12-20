$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$exe = Join-Path $root 'build\pwshclink.exe'
if (-not (Test-Path -LiteralPath $exe)) { throw "Build first: $exe" }
$gui = Join-Path $root 'build\pwshclink-color.exe'
if (-not (Test-Path -LiteralPath $gui)) { throw "Build first: $gui" }
Push-Location -LiteralPath $root
try {

$out = & $exe --version
if ($out -notmatch 'pwshclink 0\.1\.0') { throw "version mismatch: $out" }

$out = & $exe --exec '$x=41; $x+1'
if (($out -join "`n") -notmatch '42') { throw "state test failed: $out" }

$out = @('$y=7', 'Write-Output ($y*6)') | & $exe --plain
if (($out -join "`n") -notmatch '42') { throw "plain test failed: $out" }

$out = & $exe --complete 'Get-Ch'
if ($out -notcontains 'Get-ChildItem') { throw "command completion failed: $out" }

$out = & $exe --complete '.\src\ed'
if ($out -notcontains '.\src\editor.cpp') { throw "path completion failed: $out" }

Write-Host 'PwshClink smoke tests: PASS'
} finally {
    Pop-Location
}
