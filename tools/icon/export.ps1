<#
.SYNOPSIS
Draws assets/snag.ico and assets/icon.png with AppleUIKit. Only needed when the icon changes; dev.ps1 then embeds it.

.DESCRIPTION
Reads AppleUIKit's checkout and changes nothing there. The first time takes a few minutes, to build it into build/icon.
A window appears for a second or two, on the second monitor where there is one, without taking the front.

.EXAMPLE
./tools/icon/export.ps1
#>
param([string]$AppleUIKit = 'C:/custom/code/AppleUIKit')
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
$root = [IO.Path]::GetFullPath("$PSScriptRoot/../..")
$build = "$root/build/icon"
cmake -S $PSScriptRoot -B $build -G Ninja "-DAPPLEUIKIT=$AppleUIKit" -DCMAKE_BUILD_TYPE=Release `
    -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_LINKER_TYPE=LLD | Out-Null
cmake --build $build --target composer
Remove-Item "$build/capture.png" -ErrorAction Ignore
$env:AUI_DEV_MONITOR = 'secondary'
# 4 shows a window without taking the front, which Start-Process cannot.
$shell = New-Object -ComObject WScript.Shell
$shell.CurrentDirectory = $build
try { $shell.Run("`"$build/composer.exe`"", 4, $true) | Out-Null } finally { $env:AUI_DEV_MONITOR = $null }
& "$PSScriptRoot/package.ps1" -Capture "$build/capture.png" -Output "$root/assets/snag.ico" -Png "$root/assets/icon.png"
"The icon is in $root/assets."
