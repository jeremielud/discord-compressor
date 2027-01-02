# Builds and tests Discord Compressor on Windows, then makes the installer and the portable zip in dist\.
# Needs: Visual Studio 2022 (C++), CMake, Ninja, Python, Inno Setup 6, 7-Zip, Git for Windows.
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$qtVersion = '6.8.3'
$ffmpegVersion = '9.1'
$ffmpegHash = '835b9a733445ba7a56a37a26cf7bde84e2f3ce7da2a8ec984276bb2abb1b922c'

function Run($program) {
    & $program @args
    if ($LASTEXITCODE -ne 0) { throw "$program failed with code $LASTEXITCODE" }
}

$root = Split-Path $PSScriptRoot
Set-Location $root
$deps = "$root\build-deps"
$dist = "$root\dist"
$app = "$dist\Discord Compressor"
New-Item -ItemType Directory -Force $deps | Out-Null
if (Test-Path $dist) { Remove-Item -Recurse -Force $dist }
New-Item -ItemType Directory $app | Out-Null

# Visual C++ environment
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
cmd /c "`"$vs\VC\Auxiliary\Build\vcvars64.bat`" >nul && set" | ForEach-Object {
    $name, $value = $_ -split '=', 2
    if ($name) { Set-Item "env:$name" $value }
}

# Qt and ffmpeg
$qt = "$deps\$qtVersion\msvc2022_64"
if (!(Test-Path "$qt\bin\windeployqt.exe")) {
    Run python -m pip install --quiet aqtinstall==3.3.0
    Run python -m aqt install-qt windows desktop $qtVersion win64_msvc2022_64 -O $deps --archives qtbase qtsvg qttools
}
$ffmpeg = "$deps\ffmpeg-$ffmpegVersion-essentials_build"
if (!(Test-Path $ffmpeg)) {
    $archive = "$deps\ffmpeg.7z"
    Invoke-WebRequest "https://github.com/GyanD/codexffmpeg/releases/download/$ffmpegVersion/ffmpeg-$ffmpegVersion-essentials_build.7z" -OutFile $archive
    if ((Get-FileHash $archive).Hash -ne $ffmpegHash) { throw 'ffmpeg: wrong checksum' }
    Run 7z x -y "-o$deps" $archive | Out-Null
}
$env:PATH = "$qt\bin;$ffmpeg\bin;$env:PATH"

# Build and test
Run cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=cl "-DCMAKE_PREFIX_PATH=$qt"
Run cmake --build build
Run "$env:ProgramFiles\Git\bin\sh.exe" .github/test.sh build

# Gather the program and everything it needs
Copy-Item build\discord-compressor.exe $app
Run windeployqt --release --no-translations --no-system-d3d-compiler --no-opengl-sw --no-compiler-runtime "$app\discord-compressor.exe"
# Network, touch drivers and shader compilers: not used here
foreach ($name in 'tls', 'networkinformation', 'generic', 'Qt6Network.dll', 'dxcompiler.dll', 'dxil.dll') {
    if (Test-Path "$app\$name") { Remove-Item -Recurse "$app\$name" }
}
if (!(Test-Path "$app\imageformats\qsvg.dll")) { throw 'the SVG plugin is missing' }
Copy-Item "$env:VCToolsRedistDir\x64\Microsoft.VC*.CRT\*.dll" $app
Copy-Item "$ffmpeg\bin\ffmpeg.exe", "$ffmpeg\bin\ffprobe.exe" $app
Copy-Item "$ffmpeg\LICENSE" "$app\ffmpeg-LICENSE.txt"
Copy-Item "$ffmpeg\README.txt" "$app\ffmpeg-README.txt"
Copy-Item LICENSE "$app\LICENSE.txt"
Copy-Item windows\THIRD-PARTY.txt $app

# Package
$version = (Get-Item "$app\discord-compressor.exe").VersionInfo.ProductVersion
Run "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe" /Q "/DVersion=$version" "/DApp=$app" "/DOut=$dist" windows\setup.iss
Push-Location $dist
Run 7z a -tzip -mx=9 "Discord_Compressor-$version-windows-portable.zip" 'Discord Compressor' | Out-Null
Pop-Location
Get-ChildItem $dist -File | Format-Table Name, Length
