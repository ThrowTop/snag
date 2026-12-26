<#
.SYNOPSIS
Builds, tests and measures snag. Needs clang, cmake (4.3+) and ninja on PATH.

.DESCRIPTION
Successful steps print one line; a failed one prints its errors. Every task but stop builds first, and stops a
running snag of this repository, because it locks the program.

.EXAMPLE
./dev.ps1                  # build/release/snag.exe
./dev.ps1 -Task test       # drawing and output, then the real windows on the second monitor (a few seconds)
./dev.ps1 -Task startup    # how long until the first picture; shows each mode 30 times on the second monitor
./dev.ps1 -Task launch     # start zoom as the shortcut does
./dev.ps1 -Task picture    # the toolbar in README.md, after a change to how it looks
./dev.ps1 -Task stop       # end a running one
./dev.ps1 -Task rebuild    # from nothing
#>
[CmdletBinding()]
param(
    [ValidateSet('build', 'rebuild', 'test', 'startup', 'launch', 'picture', 'stop')] [string]$Task = 'build',
    [switch]$NoWindows  # test without the real windows, where there is no second monitor
)
$ErrorActionPreference = 'Stop'
$build = Join-Path $PSScriptRoot 'build/release'
$program = Join-Path $build 'snag.exe'

function Invoke-Quiet([string]$Label, [string]$Program, [string[]]$Arguments) {
    $watch = [Diagnostics.Stopwatch]::StartNew()
    $lines = & $Program @Arguments 2>&1
    if ($LASTEXITCODE -ne 0) { $lines | Out-Host; throw "$Label failed ($LASTEXITCODE)." }
    $lines | Select-String 'warning:' | Out-Host
    '{0}: {1:0.0} s' -f $Label, $watch.Elapsed.TotalSeconds
}

function Stop-Snag {
    Get-Process -Name snag -ErrorAction Ignore | Where-Object Path -eq ([IO.Path]::GetFullPath($program)) |
        ForEach-Object { $_.Kill(); $_.WaitForExit() }
}

function Measure-Startup {
    Add-Type -AssemblyName System.Windows.Forms
    $second = [System.Windows.Forms.Screen]::AllScreens | Where-Object { -not $_.Primary } | Select-Object -First 1
    if (-not $second) { throw 'The measurement needs a second monitor.' }
    'milliseconds since the process started, median of 30 (the middle 80%)'
    $steps = 'code runs', 'screen copied', 'picture shown', 'on the desktop'
    foreach ($mode in 'zoom', 'shot', 'text', 'color') {
        $runs = foreach ($run in 1..30) {
            $start = [Diagnostics.ProcessStartInfo]::new($program, "$mode --test $($second.Bounds.X + 10) $($second.Bounds.Y + 10)")
            $start.RedirectStandardOutput = $true
            $process = [Diagnostics.Process]::Start($start)
            , [double[]]($process.StandardOutput.ReadLine() -split ' ')
            $process.Kill(); $process.WaitForExit()
        }
        $parts = foreach ($step in 0..3) {
            $sorted = $runs | ForEach-Object { $_[$step] } | Sort-Object
            '{0} {1:0.0} ({2:0.0} to {3:0.0})' -f $steps[$step], (($sorted[14] + $sorted[15]) / 2), $sorted[3], $sorted[26]
        }
        "${mode}: $($parts -join ', ')"
    }
}

Push-Location $PSScriptRoot
try {
    Stop-Snag
    if ($Task -eq 'stop') { return }
    if ($Task -eq 'rebuild' -and (Test-Path $build)) { Remove-Item -Recurse -Force $build }
    if (-not (Test-Path "$build/.work/build.ninja")) { Invoke-Quiet 'configure' cmake @('--preset', 'release') }
    $targets = switch ($Task) { 'test' { 'snag', 'snag-tests' } 'picture' { 'snag-picture' } default { 'snag' } }
    Invoke-Quiet 'build' cmake (@('--build', '--preset', 'release', '--target') + $targets)
    switch ($Task) {
        'test' {
            & "$build/snag-tests.exe"
            if ($LASTEXITCODE -ne 0) { throw 'snag-tests failed.' }
            if (-not $NoWindows) { & "$PSScriptRoot/tools/test-window.ps1" -Program $program -Out "$PSScriptRoot/build/window" }
        }
        'picture' {
            & "$build/snag-picture.exe" "$PSScriptRoot/screenshots/toolbar.png"
            if ($LASTEXITCODE -ne 0) { throw 'The picture could not be made.' }
        }
        'startup' { Measure-Startup }
        'launch' { Start-Process $program zoom }
    }
} finally { Pop-Location }
