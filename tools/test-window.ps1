<#
.SYNOPSIS
Tests the real windows without disturbing the owner: on the second monitor, with posted messages.

.DESCRIPTION
Uses no mouse, keyboard or clipboard, does not take the front. The windows cover the second monitor for a few
seconds. Leaves a picture of each step in the folder, without anything of the owner's in it.

.EXAMPLE
./tools/test-window.ps1 -Program build/release/snag.exe -Out build/window
#>
param(
    [Parameter(Mandatory)][string]$Program,
    [Parameter(Mandatory)][string]$Out
)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing, System.Windows.Forms
Add-Type -ReferencedAssemblies System.Windows.Forms, System.Windows.Forms.Primitives, System.Drawing.Primitives, System.ComponentModel.Primitives @"
using System; using System.Runtime.InteropServices; using System.Windows.Forms;
public static class SnagTest {
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr FindWindowW(string name, string title);
    [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr h, uint message, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint flags);
    [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
}
// Something to take a screenshot of, in front but never active.
public class SnagTestForm : Form {
    protected override bool ShowWithoutActivation { get { return true; } }
    protected override CreateParams CreateParams {
        get { var p = base.CreateParams; p.ExStyle |= 0x08000088; return p; } // NOACTIVATE, TOOLWINDOW, TOPMOST
    }
}
"@
[SnagTest]::SetProcessDPIAware() | Out-Null
$second = [System.Windows.Forms.Screen]::AllScreens | Where-Object { -not $_.Primary } | Select-Object -First 1
if (-not $second) { throw 'The window test needs a second monitor.' }
$area = $second.Bounds
$middleX = [int]($area.Width / 2); $middleY = [int]($area.Height / 2)
New-Item -ItemType Directory -Force $Out | Out-Null
$Out = [IO.Path]::GetFullPath($Out)
$shots = Join-Path $Out 'shots'
if (Test-Path $shots) { Remove-Item -Recurse -Force $shots }

$Down = 0x0201; $Up = 0x0202; $Move = 0x0200; $RightDown = 0x0204; $RightUp = 0x0205; $Key = 0x0100; $Wheel = 0x020A
$XDown = 0x020B; $XUp = 0x020C

function Get-Position([int]$X, [int]$Y) { [IntPtr](($Y -shl 16) -bor ($X -band 0xffff)) }
function Send([uint32]$Message, [long]$W = 0, [IntPtr]$L = [IntPtr]::Zero) {
    [SnagTest]::PostMessageW($script:window, $Message, [IntPtr]$W, $L) | Out-Null
}
function Send-Drag([int]$X1, [int]$Y1, [int]$X2, [int]$Y2, [switch]$Hold) {
    Send $Down 1 (Get-Position $X1 $Y1)
    Send $Move 1 (Get-Position (($X1 + $X2) / 2) (($Y1 + $Y2) / 2))
    Send $Move 1 (Get-Position $X2 $Y2)
    if (-not $Hold) { Send $Up 0 (Get-Position $X2 $Y2) }
}
function Start-Snag([string[]]$Arguments) {
    $start = [Diagnostics.ProcessStartInfo]::new([IO.Path]::GetFullPath($Program))
    $start.RedirectStandardOutput = $true
    foreach ($argument in $Arguments + @('--test', ($area.X + $middleX), ($area.Y + $middleY))) { $start.ArgumentList.Add($argument) }
    $script:process = [Diagnostics.Process]::Start($start)
    $process.StandardOutput.ReadLine() | Out-Null  # It is shown now.
    $script:window = [SnagTest]::FindWindowW('snag-test', 'snag')
    if ($window -eq [IntPtr]::Zero) { throw 'No window appeared.' }
}
function Wait-End([string]$What) {
    if (-not $process.WaitForExit(3000)) { throw "$What did not end the program." }
    if ($process.ExitCode -ne 0) { throw "It ended with $($process.ExitCode) after: $What." }
}
function Get-Picture([string]$Name) {
    Start-Sleep -Milliseconds 220  # The toolbar's mark has stopped gliding.
    $bitmap = [System.Drawing.Bitmap]::new($area.Width, $area.Height)
    $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
    $dc = $graphics.GetHdc()
    [SnagTest]::PrintWindow($window, $dc, 2) | Out-Null  # PW_RENDERFULLCONTENT
    $graphics.ReleaseHdc($dc)
    $graphics.Dispose()
    $bitmap.Save((Join-Path $Out "$Name.png"))
    $bitmap
}
function Assert-Color($Bitmap, [int]$X, [int]$Y, [string]$Expected, [string]$What) {
    $color = $Bitmap.GetPixel($X, $Y)
    $found = '{0:x2}{1:x2}{2:x2}' -f $color.R, $color.G, $color.B
    if ($found -ne $Expected) { throw "${What}: $found instead of $Expected at $X,$Y. Pictures in $Out." }
}
function Get-Shot([string]$What) {
    Wait-End $What
    $files = @(Get-ChildItem $shots -Recurse -File)
    if ($files.Count -ne 1) { throw "$($files.Count) files instead of 1 after: $What." }
    if ($files[0].Directory.Name -ne (Get-Date -Format 'yyyy-MM') -or $files[0].Name -notmatch '^\w+_\w{10}\.png$') {
        throw "Wrong name: $($files[0].FullName)."
    }
    Copy-Item $files[0].FullName (Join-Path $Out "$What.png")
    $script:shotName = $files[0].Name
    $stream = [IO.MemoryStream]::new([IO.File]::ReadAllBytes($files[0].FullName))
    Remove-Item -Recurse -Force $shots
    [System.Drawing.Bitmap]::new($stream)
}
function Assert-Size($Bitmap, [int]$Width, [int]$Height, [string]$What) {
    if ($Bitmap.Width -ne $Width -or $Bitmap.Height -ne $Height) {
        throw "${What}: $($Bitmap.Width)x$($Bitmap.Height) instead of ${Width}x$Height."
    }
}

function New-Form([int]$X, [int]$Y, [int]$Width, [int]$Height, [int]$Red, [int]$Green, [int]$Blue) {
    $form = [SnagTestForm]@{ FormBorderStyle = 'None'; StartPosition = 'Manual' }
    $form.BackColor = [System.Drawing.Color]::FromArgb($Red, $Green, $Blue)
    $form.Location = [System.Drawing.Point]::new($area.X + $X, $area.Y + $Y)
    $form.Size = [System.Drawing.Size]::new($Width, $Height)
    $form.Show(); $form.Refresh()
    $form
}

# The backdrop keeps what the owner has open out of the pictures.
$backdrop = New-Form 0 0 $area.Width $area.Height 0x60 0x60 0x68
# Something for the toolbar's glass to blur.
$content = [System.Drawing.Bitmap]::new($area.Width, $area.Height)
$graphics = [System.Drawing.Graphics]::FromImage($content)
$graphics.Clear($backdrop.BackColor)
$graphics.FillRectangle([System.Drawing.Brushes]::White, 700, 0, 260, 120)
$graphics.FillEllipse([System.Drawing.Brushes]::Orange, 930, 10, 90, 90)
$graphics.FillRectangle([System.Drawing.Brushes]::MediumSlateBlue, 1040, 20, 120, 60)
$font = [System.Drawing.Font]::new('Segoe UI', 14)
foreach ($y in 5, 32, 59, 86) { $graphics.DrawString('The quick brown fox jumps over the lazy dog, twice', $font, [System.Drawing.Brushes]::Black, 710, $y) }
$graphics.DrawString('Snag reads this: 0x80070005', $font, [System.Drawing.Brushes]::White, 40, 950)
$graphics.Dispose()
$backdrop.BackgroundImage = $content; $backdrop.Refresh()
$form = New-Form 300 200 1300 700 0x20 0x90 0x60
$plain = '209060'
try {
    foreach ($i in 1..10) { [System.Windows.Forms.Application]::DoEvents(); Start-Sleep -Milliseconds 20 }

    # Zoom. A click goes to draw mode and starts in the middle, wherever the message says.
    Start-Snag 'zoom'
    Send $Down 1 (Get-Position 5 5)
    foreach ($x in 0, 50, 100, 150, 200) { Send $Move 1 (Get-Position ($middleX + $x) $middleY) }
    Send $Up
    Assert-Color (Get-Picture 'zoom-line') ($middleX + 100) $middleY 'ff0000' 'The line is missing'
    # Zooming in draw mode keeps what is under the pointer: here a point of the line.
    Send $Wheel (120 -shl 16) (Get-Position ($area.X + $middleX + 100) ($area.Y + $middleY))
    Assert-Color (Get-Picture 'zoom-wheel') ($middleX + 100) $middleY 'ff0000' 'The line moved while zooming'
    if ([SnagTest]::GetForegroundWindow() -eq $window) { throw 'The test took the front.' }
    # A tool from its key and one from the toolbar: the arrow, left of the middle.
    Send $Key 0x33
    Send-Drag 500 300 700 400
    Send $Down 1 (Get-Position ($middleX - 58) 36); Send $Up 0 (Get-Position ($middleX - 58) 36)
    Send-Drag 500 700 700 700
    $picture = Get-Picture 'zoom-tools'
    Assert-Color $picture 600 300 'ff0000' 'The rectangle is missing'
    Assert-Color $picture 550 700 'ff0000' 'The arrow is missing'
    Assert-Color $picture 685 704 'ff0000' 'The arrow has no head'
    # The colours: another hue for the arrow just placed, then black over a part of it.
    Send $Key 0x38
    $bar = 14 + 48 + 10 + 14 + 160 + 10 + 11; $popover = $middleX + 142
    Send-Drag ($popover - 50) $bar ($popover - 115 + 230 / 3) $bar
    $picture = Get-Picture 'zoom-colors'
    $color = $picture.GetPixel(550, 700)
    if ($color.G -lt 250 -or $color.R -gt 8 -or $color.B -gt 8) { throw "The arrow is $color instead of green." }
    Assert-Color $picture 600 300 'ff0000' 'The rectangle changed its colour too'
    Send $Key 0x36
    Send-Drag 560 640 640 690
    Assert-Color (Get-Picture 'zoom-black') 600 660 '000000' 'The area is not black'
    # Typed text, in the green just picked. Escape ends the typing, not the program.
    Send $Key 0x37
    Send $Down 1 (Get-Position 800 850); Send $Up 0 (Get-Position 800 850)
    foreach ($letter in "Look here: 1, 2, 3`rand there".ToCharArray()) { Send 0x0102 ([int]$letter) }
    Get-Picture 'zoom-typing' | Out-Null
    Send $Key 0x1B
    if ($process.WaitForExit(200)) { throw 'Escape closed it instead of ending the text.' }
    Send-Drag 850 850 950 800
    $picture = Get-Picture 'zoom-text'
    $green = 0
    foreach ($x in 900..1150) { foreach ($y in 780..830) { $color = $picture.GetPixel($x, $y); if ($color.G -gt 250 -and $color.R -lt 9 -and $color.B -lt 9) { $green++ } } }
    if ($green -lt 200) { throw "The text is missing: $green green pixels." }
    # The right button leaves draw mode and only the second one closes.
    Send $RightDown; Send $RightUp
    if ($process.WaitForExit(200)) { throw 'The first right click closed it.' }
    Send $Key 0x1B
    Wait-End 'Escape'

    # A click takes the window under the pointer.
    Start-Snag 'shot', '--folder', $shots
    Send $Move 0 (Get-Position 700 500)
    $picture = Get-Picture 'shot-window'
    Assert-Color $picture 350 850 $plain 'The window under the pointer is darker'
    Send $Down 1 (Get-Position 700 500); Send $Up 0 (Get-Position 700 500)
    $shot = Get-Shot 'result-window'
    Assert-Size $shot 1300 700 'The window'
    Assert-Color $shot 0 0 $plain 'The outline is in the picture'
    if ($shotName -notlike 'pwsh_*') { throw "$shotName does not name the program." }

    # Drawing first, then a region, backwards, from inside the drawn rectangle.
    Start-Snag 'shot', '--folder', $shots
    Send $Key 0x33
    Send-Drag 500 400 900 700
    Send $Key 0x34
    Send-Drag 550 650 800 450
    Send $Key 0x32
    Send-Drag 550 450 600 600
    Assert-Color (Get-Picture 'shot-draw') 575 525 'ff0000' 'The line is missing'
    # The right button removes what is under it, and undo brings it back: here a pixelated area over the edge.
    Send $Key 0x35
    Send-Drag 1500 850 1700 1000
    $picture = Get-Picture 'shot-pixelate'
    if ($picture.GetPixel(1596, 950) -eq $picture.GetPixel(1550, 880)) { throw 'Nothing is pixelated.' }
    Send $RightDown; Send $RightUp
    Assert-Color (Get-Picture 'shot-removed') 1599 890 $plain 'The pixelated area is still there'
    Send $Key 0x39
    Send-Drag 1500 850 1510 840  # Not held any more, so this draws a second one.
    Send $Key 0x31
    Send-Drag 1650 950 1650 1000  # Moves the first.
    Send-Drag 1700 1050 1750 1070 # Its corner.
    Send $Move 0 (Get-Position 1000 600)
    Get-Picture 'shot-changed' | Out-Null
    # A wheel notch enlarges the magnifier.
    Send $Wheel (120 -shl 16) (Get-Position ($area.X + 1000) ($area.Y + 600))
    Get-Picture 'shot-magnifier' | Out-Null
    Send $Key 0x32
    Send $RightDown; Send $RightUp  # Back to selecting.
    Send-Drag 950 750 451 351 -Hold
    $picture = Get-Picture 'shot-region'
    Assert-Color $picture 1200 820 '19734c' 'Outside the region is not darker'
    Send $RightDown; Send $RightUp  # Only the region is dropped.
    Send $Up 0 (Get-Position 451 351)
    if ($process.WaitForExit(200)) { throw 'The right button did not drop the region.' }
    Send-Drag 950 750 451 351
    $shot = Get-Shot 'result-region'
    Assert-Size $shot 500 400 'The region'
    Assert-Color $shot 200 49 'ff0000' 'The drawn rectangle is not in the picture'
    Assert-Color $shot 10 10 $plain 'Something else is in the picture'

    # A side button takes the monitor, and without a selection the right button closes.
    Start-Snag 'shot', '--folder', $shots
    Send $XDown (2 -shl 16) (Get-Position 700 500); Send $XUp (2 -shl 16) (Get-Position 700 500)
    Assert-Size (Get-Shot 'result-monitor') $area.Width $area.Height 'The monitor'
    Start-Snag 'shot', '--folder', $shots
    Send $RightDown; Send $RightUp
    Wait-End 'The right button'
    if (Test-Path $shots) { throw 'A cancelled screenshot was saved.' }

    # The colour, both ways.
    foreach ($case in @(0, $plain), @(8, '32, 144, 96')) {
        Start-Snag 'color'
        Send $Move 0 (Get-Position 700 500)
        Get-Picture 'color' | Out-Null
        Send $Down (1 -bor $case[0]) (Get-Position 700 500); Send $Up $case[0] (Get-Position 700 500)
        Wait-End 'A click'
        $text = $process.StandardOutput.ReadLine()
        if ($text -ne $case[1]) { throw "The colour is '$text' instead of '$($case[1])'." }
    }

    # The text of a region.
    Start-Snag 'text'
    Send-Drag 20 930 500 1000 -Hold
    Get-Picture 'text-region' | Out-Null
    Send $Up 0 (Get-Position 500 1000)
    $text = $process.StandardOutput.ReadLine()
    Wait-End 'The region'
    if ($text -ne 'Snag reads this: 0x80070005') { throw "The text is '$text'." }

    # Listening: keys nobody has, and posted messages instead of pressing them. No icon in a test.
    $settings = Join-Path $Out 'listen.ini'
    $keys = 'Ctrl+Alt+Shift+F21', 'Ctrl+Alt+Shift+F22', 'Ctrl+Alt+Shift+F23', ''
    function Set-Shortcuts([string[]]$Keys) {
        Set-Content $settings "[shortcuts]`nshot=$($Keys[0])`ntext=$($Keys[1])`ncolor=$($Keys[2])`nzoom=$($Keys[3])`n[screenshots]`nfolder=$shots\" -Encoding unicode
    }
    Set-Shortcuts $keys
    $start = [Diagnostics.ProcessStartInfo]::new([IO.Path]::GetFullPath($Program))
    $start.RedirectStandardOutput = $true
    foreach ($argument in 'listen', '--settings', $settings, '--test', ($area.X + $middleX), ($area.Y + $middleY)) { $start.ArgumentList.Add($argument) }
    $listener = [Diagnostics.Process]::Start($start)
    $answer = $listener.StandardOutput.ReadLine()
    if ($answer -ne 'ready') { throw "It does not listen: $answer" }
    $listenWindow = [SnagTest]::FindWindowW('snag-listen-test', 'snag')
    [SnagTest]::PostMessageW($listenWindow, 0x0312, [IntPtr]0, [IntPtr]::Zero) | Out-Null  # WM_HOTKEY of shot
    foreach ($i in 1..100) {
        $window = [SnagTest]::FindWindowW('snag-test', 'snag')
        if ($window -ne [IntPtr]::Zero) { break }
        Start-Sleep -Milliseconds 20
    }
    if ($window -eq [IntPtr]::Zero) { throw 'The shortcut started nothing.' }
    Start-Sleep -Milliseconds 100
    Send $Down 1 (Get-Position 700 500); Send $Up 0 (Get-Position 700 500)
    foreach ($i in 1..100) {
        if ([SnagTest]::FindWindowW('snag-test', 'snag') -eq [IntPtr]::Zero) { break }
        Start-Sleep -Milliseconds 20
    }
    if (@(Get-ChildItem $shots -Recurse -File).Count -ne 1) { throw 'The screenshot of the shortcut is not in the folder of the settings.' }
    Remove-Item -Recurse -Force $shots
    # Saving the settings is enough. A key can only be taken once.
    $keys[1] = 'nonsense'; $keys[2] = $keys[0]
    Set-Shortcuts $keys
    $answer = $listener.StandardOutput.ReadLine()
    if ($answer -notmatch 'text: nonsense is not .*color: .* is already used') { throw "The problems are '$answer'." }
    # A second one ends at once and leaves the first alone.
    $again = [Diagnostics.Process]::Start($start)
    if (-not $again.WaitForExit(3000)) { $again.Kill(); throw 'Two are listening.' }
    [SnagTest]::PostMessageW($listenWindow, 0x0010, [IntPtr]0, [IntPtr]::Zero) | Out-Null  # WM_CLOSE
    if (-not $listener.WaitForExit(3000) -or $listener.ExitCode -ne 0) { throw 'It did not stop listening.' }
} finally {
    if ($listener -and -not $listener.HasExited) { $listener.Kill() }
    if ($process -and -not $process.HasExited) { $process.Kill() }
    $form.Dispose(); $backdrop.Dispose()
}
'windows: passed'
