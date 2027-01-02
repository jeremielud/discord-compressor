# Installs the program like a user would, without ffmpeg or Qt in the PATH, compresses a video
# whose path has accents and spaces, takes a picture of the screen, then uninstalls.
$ErrorActionPreference = 'Stop'
$work = "$env:RUNNER_TEMP\Vidéos de Zoé"
New-Item -ItemType Directory -Force $work, "$work\tmp" | Out-Null
# Windows marks folders with a custom icon, such as Videos, as read-only: they are not.
(Get-Item $work).Attributes += 'ReadOnly'
$setup = Get-Item dist\*-setup.exe
Start-Process $setup -ArgumentList '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART' -Wait
$app = "$env:LOCALAPPDATA\Programs\Discord Compressor"
& "$app\ffmpeg.exe" -v error -y -f lavfi -i 'testsrc2=s=1280x720:r=30:d=20,noise=alls=40:allf=t' -f lavfi -i 'sine=d=20' -c:v libx264 -preset ultrafast -b:v 16M -c:a aac "$work\été à la mer.mp4"
Copy-Item "$work\été à la mer.mp4" "$work\second.mp4"

$env:PATH = "$env:SystemRoot\System32;$env:SystemRoot"
$env:TEMP = $env:TMP = "$work\tmp"
$p = Start-Process "$app\discord-compressor.exe" -ArgumentList "`"$work\été à la mer.mp4`"", "`"$work\second.mp4`"" -PassThru
$result = "$work\été à la mer_discord.mp4"
for ($i = 0; $i -lt 180 -and !(Test-Path $result) -and !$p.HasExited; $i++) { Start-Sleep 1 }
Start-Sleep 4
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
$screen = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
$picture = New-Object System.Drawing.Bitmap $screen.Width, $screen.Height
[System.Drawing.Graphics]::FromImage($picture).CopyFromScreen(0, 0, 0, 0, $picture.Size)
$picture.Save("$PWD\screen.png")
$consoles = Get-Process ffmpeg -ErrorAction SilentlyContinue | Where-Object MainWindowHandle -ne 0
if ($p.HasExited) { throw "the program stopped with code $($p.ExitCode)" }
if (!(Test-Path $result)) { throw 'no result after 3 minutes' }
if ($consoles) { throw 'ffmpeg opens a console window' }
$size = (Get-Item $result).Length
if ($size -gt 20e6 -or $size -lt 15e6) { throw "unexpected size: $size" }
Stop-Process $p
Get-Process ffmpeg -ErrorAction SilentlyContinue | Stop-Process
Start-Sleep 2
Start-Process "$app\unins000.exe" -ArgumentList '/VERYSILENT', '/SUPPRESSMSGBOXES' -Wait
Start-Sleep 3
if (Test-Path "$app\discord-compressor.exe") { throw 'still there after uninstalling' }
Write-Output "::notice::Windows: installed, $size bytes, uninstalled"
