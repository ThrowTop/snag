<#
.SYNOPSIS
Draws the toolbar's SF Symbols with AppleUIKit into src/ui/Symbols.pgm, which snag embeds. Only needed when they change.

.DESCRIPTION
Reads AppleUIKit's checkout and Apple's symbol export, changes neither. Takes half a minute: the export is 5 GB.

.EXAMPLE
./tools/symbols/export.ps1
./tools/symbols/export.ps1 -Names pencil, scribble -Out build/try.pgm
#>
param(
    # In the order of Symbol, src/ui/Symbols.h.
    [string[]]$Names = @('cursorarrow', 'scribble.variable', 'rectangle', 'line.diagonal.arrow', 'checkerboard.rectangle', 'rectangle.fill', 'textformat', 'arrow.uturn.backward'),
    [string]$Out = "$PSScriptRoot/../../src/ui/Symbols.pgm",
    [string]$AppleUIKit = 'C:/custom/code/AppleUIKit',
    [string]$Export = 'C:/custom/code/macos27-glass-captures/sf-symbols-native-27.0.1-26A434'
)
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
$work = "$PSScriptRoot/../../build/symbols"
New-Item -ItemType Directory -Force $work | Out-Null
Set-Content "$work/list.txt" $Names
$tool = "$AppleUIKit/tools/symbols/build_catalog.py"
$resources = "$Export/symbol-resources.tar.gz"
python -I $tool names --resources $resources --list "$work/list.txt" --output "$work/names.txt"
python -I $tool catalog --export "$Export/public-attributes-v2.jsonl.gz" --resources $resources `
    --symbol-defaults "$Export/symbol-defaults.jsonl" --names "$work/names.txt" --output "$work/symbols.symcat"
$sources = 'symbols/symbols.cpp', 'symbols/symbol_raster.cpp', 'base/arena.cpp', 'base/string.cpp', 'base/fatal_check.cpp', 'platform/win/memory_win.cpp' |
    ForEach-Object { "$AppleUIKit/src/$_" }
clang++ -std=c++23 -O2 -D_CRT_SECURE_NO_WARNINGS -fno-exceptions -fno-rtti "-I$AppleUIKit/src" "$PSScriptRoot/ExportSymbols.cpp" @sources -o "$work/export.exe"
& "$work/export.exe" "$work/symbols.symcat" $Out @Names
"$($Names.Count) symbols in $([IO.Path]::GetFullPath($Out))"
