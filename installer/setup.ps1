# Used by the installer (setup.nsi). -Do check: says what the build still needs. -Do get: downloads it from its makers and installs it. -Do build: makes the game.
param([string]$Do = 'check', [string]$App, [string]$Game, [string]$Renderer = 'd3d11', [string]$Attrition = 'yes', [string]$Force = '')
$ErrorActionPreference = 'Stop'; $ProgressPreference = 'SilentlyContinue'; [Net.ServicePointManager]::SecurityProtocol = 'Tls12'
function Find-Python {     # the places where the launcher looks too
    foreach ($v in 312, 313, 311, 310) { foreach ($p in "$env:LOCALAPPDATA\Programs\Python\Python$v\python.exe", "$env:ProgramW6432\Python$v\python.exe") { if (Test-Path $p) { return $p } } }
}
function Test-Compiler {
    $w = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"; if (-not (Test-Path $w)) { return $false }
    $top = & $w -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath; if (-not $top) { return $false }
    $cmake = (Test-Path "$top\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe") -or ((Get-Command cmake, ninja -ErrorAction SilentlyContinue).Count -ge 2)
    $sdk = Test-Path "${env:ProgramFiles(x86)}\Windows Kits\10\Include\*\um\windows.h"; return $cmake -and $sdk
}
function Get-Signed($url, $name, $maker) {     # only a file signed by its maker is ever started
    $dir = Join-Path $env:TEMP ('ledwars-setup-' + [guid]::NewGuid().ToString('N')); New-Item -ItemType Directory $dir | Out-Null; $f = Join-Path $dir $name
    Write-Output "Downloading $url" | Out-Host; Invoke-WebRequest -UseBasicParsing $url -OutFile $f; $s = Get-AuthenticodeSignature $f
    if ($s.Status -ne 'Valid' -or $s.SignerCertificate.Subject -notlike "*O=$maker*") { Remove-Item $f; throw "$name is not signed by $maker. Nothing was started." }; return $f
}
function Start-Setup($f, $a) { $p = Start-Process $f -ArgumentList $a -Wait -PassThru; Remove-Item -Recurse -Force (Split-Path $f) -ErrorAction SilentlyContinue; if ($p.ExitCode -notin 0, 3010) { throw "$(Split-Path -Leaf $f) ended with code $($p.ExitCode)." } }
try {
    if ($Do -eq 'check') { $r = 0; if (-not (Find-Python)) { $r += 1 }; if (-not (Test-Compiler)) { $r += 2 }; exit $r }
    if ($Do -eq 'get') {
        if (-not (Find-Python) -or $Force -match 'python') { Start-Setup (Get-Signed 'https://www.python.org/ftp/python/3.12.10/python-3.12.10-amd64.exe' 'python-setup.exe' 'Python Software Foundation') '/quiet InstallAllUsers=0 PrependPath=0 Include_test=0 Include_doc=0 Include_launcher=0 Shortcuts=0'; Write-Output 'Python is installed.' }
        if (-not (Test-Compiler) -or $Force -match 'compiler') { Write-Output 'The compiler is several GB. This can take half an hour or more.'
            Start-Setup (Get-Signed 'https://aka.ms/vs/17/release/vs_buildtools.exe' 'vs_buildtools.exe' 'Microsoft Corporation') '--passive --wait --norestart --add Microsoft.VisualStudio.Component.VC.Tools.x86.x64 --add Microsoft.VisualStudio.Component.VC.CMake.Project --add Microsoft.VisualStudio.Component.Windows11SDK.22621'; Write-Output 'The compiler is installed.' }
        exit 0
    }
    $py = Find-Python; if (-not $py) { throw 'Python was not found.' }; $ErrorActionPreference = 'Continue'
    & $py -m pip install --disable-pip-version-check -q -r "$App\source\tools\recomp\requirements.txt"; if ($LASTEXITCODE) { throw 'The Python package capstone could not be installed.' }
    & $py -u -B "$App\source\tools\build_game.py" --game $Game.TrimEnd('\') --source "$App\source" --renderer $Renderer --attrition $Attrition; exit $LASTEXITCODE
} catch { Write-Output "error: $_"; exit 100 }
