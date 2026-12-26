#!/usr/bin/env powershell
# Puts Suble's portable copy together and zips it, as Aegisub's
# packages/win_installer/portable/create-portable.ps1 does for Aegisub: the folder is staged in the
# build folder and zipped from there, and the installer is built from the same staged folder.
#
#   meson compile -C build suble-win-portable
#
# or directly: create-portable.ps1 <build folder> <source folder> [x64|arm64] [-StartCheck] [-NoZip]
#                                  [-PortableDir <folder>]
param (
    [Parameter(Position = 0, Mandatory = $true)]
    [ValidateNotNullOrEmpty()]
    [string]$BuildRoot,
    [Parameter(Position = 1, Mandatory = $true)]
    [ValidateNotNullOrEmpty()]
    [string]$SourceRoot,
    [Parameter(Position = 2)]
    [ValidateSet('x64', 'arm64')]
    [string]$Architecture = 'x64',
    # Start the staged program and check it stays up, before the portable config is written so the
    # check leaves nothing behind. CI uses it.
    [switch]$StartCheck,
    # Stage the folder only, without the zip.
    [switch]$NoZip,
    # Where to stage the folder; the build folder's suble-portable unless given. tools/build-windows.ps1
    # keeps its suble-win beside the source.
    [string]$PortableDir
)

$ErrorActionPreference = 'Stop'

function Copy-ToDirectory {
    param(
        [Parameter(Mandatory)][string]$Path,
        [Parameter(Mandatory)][string]$Destination,
        [switch]$Recurse
    )
    New-Item -ItemType Directory -Path $Destination -Force | Out-Null
    Copy-Item -Path $Path -Destination $Destination -Recurse:$Recurse -Force
}

# Keep in sync with the number of Write-Step calls below.
$script:stepNum = 0
$script:stepTotal = 10

# Report progress both via an interactive bar and a textual trail for CI logs.
function Write-Step {
    param([Parameter(Mandatory)][string]$Status)
    $script:stepNum++
    Write-Progress -Activity 'Creating portable Suble' -Status $Status -PercentComplete (100 * $script:stepNum / $script:stepTotal)
    Write-Host "[$script:stepNum/$script:stepTotal] $Status"
}

Write-Host "BUILD_ROOT=$BuildRoot"
Write-Host "SOURCE_ROOT=$SourceRoot"

$PortableOutputDir = if ($PortableDir) { $PortableDir } else { Join-Path $BuildRoot 'suble-portable' }
$GitVersionHeader = Join-Path $BuildRoot 'git_version.h'
$GitVersionMatch = Select-String -Path $GitVersionHeader -Pattern '^#define BUILD_GIT_VERSION_STRING "(.+)"$' | Select-Object -First 1
if (-not $GitVersionMatch) {
    throw "Could not read BUILD_GIT_VERSION_STRING from $GitVersionHeader"
}
$GitVersion = $GitVersionMatch.Matches[0].Groups[1].Value
$PortableZipPath = Join-Path $BuildRoot "Suble-$GitVersion-$Architecture-portable.zip"

Write-Step 'Removing previous output'
if (Test-Path -LiteralPath $PortableOutputDir) {
    try {
        Remove-Item -LiteralPath $PortableOutputDir -Force -Recurse -ErrorAction Stop
    }
    catch {
        # a Suble started from this folder keeps its Qt files open, and Windows will not delete them
        throw "Could not clear $PortableOutputDir ($($_.Exception.Message)). Is Suble running from it? Close it and try again."
    }
}

Write-Step 'Copying executable'
Copy-ToDirectory (Join-Path $BuildRoot 'suble.exe') $PortableOutputDir

Write-Step 'Copying licence texts'
# in the main folder, as Aegisub's installer puts its license.txt beside aegisub.exe
Copy-ToDirectory (Join-Path $SourceRoot 'packages\suble\NOTICES.txt') $PortableOutputDir

Write-Step 'Copying translations'
# Aegisub's gettext catalogues, which Suble reads as they are
Copy-ToDirectory (Join-Path $SourceRoot 'po\*.po') (Join-Path $PortableOutputDir 'locale')

Write-Step 'Copying dictionaries'
# the English dictionary ships with the program; more can be dropped in beside it
Copy-ToDirectory (Join-Path $SourceRoot 'dictionaries\*') (Join-Path $PortableOutputDir 'dictionaries') -Recurse

Write-Step 'Copying themes'
Copy-ToDirectory (Join-Path $SourceRoot 'themes\*') (Join-Path $PortableOutputDir 'themes') -Recurse

Write-Step 'Copying automation'
# Aegisub's Lua include files, which scripts include, and the autoload scripts that suit pages (Aegisub's
# fragment_automation.iss puts them in automation\include and automation\autoload)
$automationInclude = Join-Path $PortableOutputDir 'automation\include'
Copy-ToDirectory (Join-Path $SourceRoot 'automation\include\*') $automationInclude -Recurse
Get-ChildItem -Path $automationInclude -Recurse -Filter 'meson.build' | Remove-Item -Force
foreach ($script in 'cleantags-autoload.lua', 'macro-1-edgeblur.lua', 'macro-2-mkfullwitdh.lua', 'strip-tags.lua') {
    Copy-ToDirectory (Join-Path $SourceRoot "automation\autoload\$script") (Join-Path $PortableOutputDir 'automation\autoload')
}

Write-Step 'Deploying Qt'
windeployqt --release --no-translations (Join-Path $PortableOutputDir 'suble.exe') | Out-Host
if ($LASTEXITCODE -ne 0) { throw "windeployqt failed (exit $LASTEXITCODE)" }

if ($StartCheck) {
    # the program must stay up for 3 seconds
    $p = Start-Process (Join-Path $PortableOutputDir 'suble.exe') -PassThru
    Start-Sleep -Seconds 3
    if ($p.HasExited) { throw "suble.exe exited early with code $($p.ExitCode)" }
    Stop-Process $p
    Start-Sleep -Seconds 1
    # what an installed copy leaves when it runs: its settings go to %APPDATA%\Suble, not here
    Remove-Item -Recurse -Force (Join-Path $PortableOutputDir 'Suble') -ErrorAction SilentlyContinue
    Remove-Item -Force (Join-Path $PortableOutputDir 'portable.txt') -ErrorAction SilentlyContinue
}

Write-Step 'Copying portable config'
# The zip is a portable copy, exactly as Aegisub's portable archive is: it carries its own config file,
# and Suble then keeps the settings, the automatic copies, the backups and any downloaded dictionary in
# this folder instead of %APPDATA%\Suble. Suble writes its settings into this same config.ini.
Set-Content -Path (Join-Path $PortableOutputDir 'config.ini') -Encoding utf8 -Value @(
    '; Suble keeps everything in this folder while this file is here, as Aegisub does with its',
    '; config.json. Delete it to make Suble use %APPDATA%\Suble, the way an installed copy does.',
    '; Suble writes its settings below; these lines go when it first saves them.'
)

Write-Step 'Creating portable zip'
if (-not $NoZip) {
    Remove-Item -LiteralPath $PortableZipPath -Force -ErrorAction SilentlyContinue
    # Build the zip in a way that avoids some PowerShell versions emitting backslashes in the entry names.
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $zipRoot = Split-Path $PortableOutputDir -Leaf
    $baseLen = (Resolve-Path $PortableOutputDir).Path.Length + 1
    $zip = [System.IO.Compression.ZipFile]::Open($PortableZipPath, 'Create')
    try {
        foreach ($file in Get-ChildItem -LiteralPath $PortableOutputDir -Recurse -File) {
            $entryName = "$zipRoot/" + $file.FullName.Substring($baseLen).Replace('\', '/')
            [void][System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $file.FullName, $entryName, [System.IO.Compression.CompressionLevel]::Optimal)
        }
    }
    finally {
        $zip.Dispose()
    }
    Write-Host "Created $PortableZipPath"
}

Write-Progress -Activity 'Creating portable Suble' -Completed
