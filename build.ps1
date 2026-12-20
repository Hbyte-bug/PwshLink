$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$src = Join-Path $root 'src'
$out = Join-Path $root 'build'
New-Item -ItemType Directory -Force -Path $out | Out-Null

$coreNames = @('main.cpp','editor.cpp','shell.cpp','history.cpp','completion.cpp','util.cpp','syntax.cpp','colors.cpp')
$core = $coreNames | ForEach-Object { Join-Path $src $_ }
$exe = Join-Path $out 'pwshclink.exe'
& g++ -std=c++17 -O2 -Wall -Wextra -municode -DNOMINMAX -DWIN32_LEAN_AND_MEAN -static-libgcc -static-libstdc++ -o $exe @core -luser32
if ($LASTEXITCODE -ne 0) { throw "core g++ failed: $LASTEXITCODE" }
Copy-Item -LiteralPath (Join-Path $root 'scripts\pwshclink-server.ps1') -Destination $out -Force
Write-Output "Built $exe"

$imguiRoot = Join-Path $root 'imgui'
$imgui = @(
    (Join-Path $imguiRoot 'imgui.cpp'),
    (Join-Path $imguiRoot 'imgui_draw.cpp'),
    (Join-Path $imguiRoot 'imgui_tables.cpp'),
    (Join-Path $imguiRoot 'imgui_widgets.cpp'),
    (Join-Path $imguiRoot 'backends\imgui_impl_win32.cpp'),
    (Join-Path $imguiRoot 'backends\imgui_impl_dx11.cpp')
)
$gui = @((Join-Path $src 'color_gui.cpp'), (Join-Path $src 'colors.cpp'), (Join-Path $src 'util.cpp')) + $imgui
$guiExe = Join-Path $out 'pwshclink-color.exe'
& g++ -std=c++17 -O2 -Wall -Wextra -municode -DUNICODE -D_UNICODE -DNOMINMAX -DWIN32_LEAN_AND_MEAN -static-libgcc -static-libstdc++ -I (Join-Path $imguiRoot '') -I (Join-Path $imguiRoot 'backends') -o $guiExe @gui -ld3d11 -ldxgi -ld3dcompiler -ldwmapi -lgdi32 -luser32 -luuid
if ($LASTEXITCODE -ne 0) { throw "gui g++ failed: $LASTEXITCODE" }
Write-Output "Built $guiExe"
Get-Item -LiteralPath $exe,$guiExe | Select-Object FullName,Length | Format-Table -AutoSize | Out-String
