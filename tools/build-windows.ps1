<#
.SYNOPSIS
    Builds the portable Windows copy of Subbl, the same way the CI job does.

.DESCRIPTION
    Needs, once:
      * Visual Studio 2022 (Community is fine) with the "Desktop development with C++" workload
      * Qt 6.8 for MSVC 2022 64-bit (the Qt Online Installer, or: pip install aqtinstall;
        aqt install-qt windows desktop 6.8.3 win64_msvc2022_64 -O C:\Qt)
      * Python 3, then: pip install meson ninja

    The first run configures the build and compiles the dependencies with it, which takes a while
    (quarter of an hour or so). Every run after that only rebuilds what changed, in a minute or two,
    which is the point of building here instead of waiting for GitHub.

.PARAMETER QtDir
    The Qt folder to use, for example C:\Qt\6.8.3\msvc2022_64. Found automatically when left out.

.PARAMETER Tests
    Build and run the Qt tests as well.

.PARAMETER Run
    Start the program when the build is done.

.PARAMETER Clean
    Throw the build folder away first and configure from scratch.

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File tools\build-windows.ps1
    powershell -ExecutionPolicy Bypass -File tools\build-windows.ps1 -Tests -Run
#>
[CmdletBinding()]
param(
    [string] $QtDir,
    [switch] $Tests,
    [switch] $Run,
    [switch] $Clean
)

$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
Set-Location $repo

# ---- Visual Studio ---------------------------------------------------------------------------
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (-not (Test-Path $vswhere)) { throw "vswhere.exe not found: is Visual Studio installed?" }
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw "No Visual Studio with the C++ tools. Add the 'Desktop development with C++' workload." }
Import-Module "$vs\Common7\Tools\Microsoft.VisualStudio.DevShell.dll"
Enter-VsDevShell -VsInstallPath $vs -SkipAutomaticLocation -DevCmdArguments "-arch=x64 -host_arch=x64" | Out-Null
Set-Location $repo

# ---- Qt --------------------------------------------------------------------------------------
if (-not $QtDir) {
    $QtDir = Get-ChildItem C:\Qt -Directory -ErrorAction SilentlyContinue |
        Where-Object { $_.Name -match '^6\.' } |
        ForEach-Object { Join-Path $_.FullName 'msvc2022_64' } |
        Where-Object { Test-Path $_ } |
        Sort-Object -Descending | Select-Object -First 1
}
if (-not $QtDir -or -not (Test-Path $QtDir)) {
    throw "Qt for MSVC 2022 64-bit not found. Pass -QtDir, for example -QtDir C:\Qt\6.8.3\msvc2022_64"
}
$env:PATH = "$QtDir\bin;$env:PATH"

# ---- meson and ninja ---------------------------------------------------------------------------
# pip puts them in a Scripts folder that Windows does not always have on the PATH, so they are looked
# for where pip would have put them, and meson is run as a Python module when its launcher is missing.
$python = Get-Command python -ErrorAction SilentlyContinue
if (-not $python) { $python = Get-Command py -ErrorAction SilentlyContinue }
if ($python) {
    $folders = & $python.Source -c "import os, site, sysconfig; print(sysconfig.get_path('scripts')); print(os.path.join(site.getuserbase(), 'Scripts'))" 2>$null
    foreach ($folder in $folders) {
        if ($folder -and (Test-Path $folder) -and ($env:PATH -notlike "*$folder*")) { $env:PATH = "$folder;$env:PATH" }
    }
}

# LuaJIT's build runs sed, grep and friends. Git for Windows ships them in its usr\bin, which its
# installer leaves off the PATH; the CI runner has them, which is why this only bites here. Appended,
# not prepended, so Windows' own tools keep winning where the names collide.
$git = Get-Command git -ErrorAction SilentlyContinue
if ($git) {
    $unix = Join-Path (Split-Path -Parent (Split-Path -Parent $git.Source)) 'usr\bin'
    if ((Test-Path (Join-Path $unix 'sed.exe')) -and ($env:PATH -notlike "*$unix*")) {
        $env:PATH = "$env:PATH;$unix"
    }
}
if (-not (Get-Command sed -ErrorAction SilentlyContinue)) {
    throw "sed not found: LuaJIT needs the Unix tools that come with Git for Windows. Install Git from https://git-scm.com/download/win, or add its usr\bin folder to the PATH."
}

$mesonExe = $null
$mesonArgs = @()
if (Get-Command meson -ErrorAction SilentlyContinue) {
    $mesonExe = 'meson'
}
elseif ($python) {
    & $python.Source -c "import mesonbuild" 2>$null
    if ($LASTEXITCODE -eq 0) { $mesonExe = $python.Source; $mesonArgs = @('-m', 'mesonbuild.mesonmain') }
}
if (-not $mesonExe) {
    throw "meson not found. Install it with:  pip install meson ninja   (or: py -m pip install meson ninja)"
}
if (-not (Get-Command ninja -ErrorAction SilentlyContinue)) {
    throw "ninja not found. Install it with:  pip install ninja   (or: py -m pip install ninja)"
}

Write-Host "Visual Studio: $vs"
Write-Host "Qt:            $QtDir"
Write-Host "meson:         $mesonExe $mesonArgs"

# ---- Configure and build ---------------------------------------------------------------------
if ($Clean -and (Test-Path build)) { Remove-Item -Recurse -Force build }
if (-not (Test-Path build\build.ninja)) {
    Write-Host "`nConfiguring (the first time takes a while: the dependencies are built too)..." -ForegroundColor Cyan
    # the options the CI job uses, so a local copy and a downloaded one are the same program
    & $mesonExe @mesonArgs setup build -Db_pch=false -Dbuildtype=release -Dsubbl_qt=enabled -Ddefault_library=static `
        --force-fallback-for=zlib,harfbuzz,freetype2,fribidi -Dfallback_nasm=true `
        -Dfreetype2:harfbuzz=disabled -Dharfbuzz:freetype=disabled -Dharfbuzz:cairo=disabled `
        -Dharfbuzz:glib=disabled -Dharfbuzz:gobject=disabled -Dharfbuzz:tests=disabled `
        -Dharfbuzz:docs=disabled -Dfribidi:tests=false -Dfribidi:docs=false -Dlibass:fontconfig=disabled
    if ($LASTEXITCODE -ne 0) { throw "meson setup failed" }
}

$targets = @('subbl')
if ($Tests) { $targets += 'subbl-qt-test' }
Write-Host "`nBuilding $($targets -join ', ')..." -ForegroundColor Cyan
& $mesonExe @mesonArgs compile -C build @targets
if ($LASTEXITCODE -ne 0) { throw "the build failed" }

if ($Tests) {
    Write-Host "`nRunning the Qt tests..." -ForegroundColor Cyan
    New-Item -ItemType Directory -Force subbl-test | Out-Null
    Copy-Item build\subbl-qt-test.exe subbl-test\ -Force
    windeployqt --release --no-translations subbl-test\subbl-qt-test.exe | Out-Null
    & subbl-test\subbl-qt-test.exe -v1
    if ($LASTEXITCODE -ne 0) { throw "the tests failed" }
}

# ---- The portable folder, as the zip has it ---------------------------------------------------
Write-Host "`nPutting the portable copy together..." -ForegroundColor Cyan
if (Test-Path subbl-win) { Remove-Item -Recurse -Force subbl-win }
New-Item -ItemType Directory -Force subbl-win | Out-Null
Copy-Item build\subbl.exe subbl-win\
# the licence texts of Subbl and of what it is built with, in the main folder as Aegisub's
# installer puts its license.txt beside aegisub.exe
Copy-Item packages\subbl\NOTICES.txt subbl-win\
Copy-Item -Recurse dictionaries subbl-win\dictionaries
Copy-Item -Recurse themes subbl-win\themes
New-Item -ItemType Directory -Path subbl-win\locale | Out-Null
Copy-Item po\*.po subbl-win\locale\
windeployqt --release --no-translations subbl-win\subbl.exe | Out-Null
Set-Content -Path subbl-win\config.ini -Encoding utf8 -Value @(
    '; Subbl keeps everything in this folder while this file is here, as Aegisub does with its',
    '; config.json. Delete it to make Subbl use %APPDATA%\Subbl, the way an installed copy does.',
    '; Subbl writes its settings below; these lines go when it first saves them.'
)

Write-Host "`nReady: $repo\subbl-win\subbl.exe" -ForegroundColor Green
if ($Run) { Start-Process subbl-win\subbl.exe }
