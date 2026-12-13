#!/usr/bin/env powershell

param (
  [Parameter(Position = 0, Mandatory = $false)]
  [string]$BuildRoot = $null,
  [Parameter(Position = 1, Mandatory = $false)]
  [string]$SourceRoot = $null
)

$lastSvnRevision = 6962
$lastSvnHash = '16cd907fe7482cb54a7374cd28b8501f138116be'
$defineNumberMatch = [regex] '^#define\s+(\w+)\s+(\d+)$'
$defineStringMatch = [regex] "^#define\s+(\w+)\s+[`"']?(.+?)[`"']?$"
$semVerMatch = [regex] 'v?(\d+)\.(\d+).(\d+)(?:-(\w+))?'

$repositoryRootPath = Join-Path $PSScriptRoot .. | Resolve-Path
if (!(git -C $repositoryRootPath rev-parse --is-inside-work-tree 2>$null)) {
  throw "$repositoryRootPath is not a git repository"
}

if ($BuildRoot -eq $null -or $BuildRoot.Trim() -eq "")  {
  $BuildRoot = $repositoryRootPath
}

# support legacy in-tree builds
if ([System.IO.Path]::GetFullPath([System.IO.Path]::Combine((pwd).Path, $BuildRoot)) -eq
  [System.IO.Path]::GetFullPath([System.IO.Path]::Combine((pwd).Path, $repositoryRootPath))) {
    $BuildRoot = Join-Path $repositoryRootPath 'build'
  }
$gitVersionHeaderPath = Join-Path $BuildRoot 'git_version.h'

$version = @{}
if (Test-Path $gitVersionHeaderPath) {
  Get-Content $gitVersionHeaderPath | %{$_.Trim()} | ?{$_} | %{
    # switch -regex runs every case that matches unless it is told to stop, and a plain number matches
    # both of these: without the breaks every number came back as a string, which is how
    # "#define TAGGED_RELEASE 0" turned into "#define TAGGED_RELEASE \"0\"" on the next run and left
    # src/version.cpp with a string where its #if wants a number.
    switch -regex ($_) {
      $defineNumberMatch {
        $version[$Matches[1]] = [int]$Matches[2]
        break
      }
      $defineStringMatch {
        $version[$Matches[1]] = $Matches[2]
        break
      }
    }
  }
}

$gitRevision = $lastSvnRevision + ((git -C $repositoryRootPath log --pretty=oneline "$($lastSvnHash)..HEAD" 2>$null | Measure-Object).Count)
$gitBranch = [string](git -C $repositoryRootPath symbolic-ref --short HEAD 2>$null)
if ([string]::IsNullOrEmpty($gitBranch)) {
  $gitBranch = [Environment]::GetEnvironmentVariable('AEGISUB_BUILD_BRANCH')
}
$gitBranch = (($gitBranch -replace '[^A-Za-z0-9._-]', '-') -replace '-+', '-').Trim('-')
if ([string]::IsNullOrEmpty($gitBranch)) {
  $gitBranch = 'unnamed-branch'
}
$gitHash = git -C $repositoryRootPath rev-parse --short HEAD 2>$null
$gitVersionString = $gitRevision, $gitBranch, $gitHash -join '-'
$exactGitTag = git -C $repositoryRootPath describe --exact-match --tags 2>$null

# The same defaults version.sh writes: a tree with no version tag (a fork before its first release)
# still needs these, or res.rc will not compile. They are also retyped on the way in, because the
# header gives every value back as a number or a string: TAGGED_RELEASE goes into an #if, so it has to
# come out a plain 0 or 1, and RESOURCE_BASE_VERSION has to stay three numbers rather than one string.
$tagged = $version['TAGGED_RELEASE']
$version['TAGGED_RELEASE'] = if ($tagged -eq 1 -or "$tagged" -eq 'True') { 1 } else { 0 }

$installer = "$($version['INSTALLER_VERSION'])"
if ($installer -notmatch '^\d+\.\d+\.\d+') {
  $installer = '0.0.0'
}
$version['INSTALLER_VERSION'] = $installer

$resource = $version['RESOURCE_BASE_VERSION']
if ($resource -is [object[]] -and $resource.Count -eq 3) {
  $version['RESOURCE_BASE_VERSION'] = @([int]$resource[0], [int]$resource[1], [int]$resource[2])
}
elseif ("$resource" -match '(\d+)\D+(\d+)\D+(\d+)') {
  $version['RESOURCE_BASE_VERSION'] = @([int]$Matches[1], [int]$Matches[2], [int]$Matches[3])
}
else {
  $version['RESOURCE_BASE_VERSION'] = @(0, 0, 0)
}

# Nothing to do when the version has not moved and the header already holds those three as they are
# written below; a header from an older version of this script is rewritten even so.
if ($gitVersionString -eq $version['BUILD_GIT_VERSION_STRING'] -and
    (Get-Content $gitVersionHeaderPath -Raw -ErrorAction SilentlyContinue) -match
      "#define TAGGED_RELEASE $($version['TAGGED_RELEASE'])\b" -and
    (Get-Content $gitVersionHeaderPath -Raw -ErrorAction SilentlyContinue) -match
      '#define RESOURCE_BASE_VERSION \d+, \d+, \d+') {
  exit 0
}

if ($exactGitTag -match $semVerMatch) {
  $version['TAGGED_RELEASE'] = 1
  $version['RESOURCE_BASE_VERSION'] = $Matches[1..3]
  $joinedVersion = $Matches[1..3] -join '.'

  $gitVersionString = $joinedVersion + @("-$($Matches[4])",'')[!$Matches[4]]
  $version['INSTALLER_VERSION'] = $joinedVersion
} else {
  foreach ($rev in (git -C $repositoryRootPath rev-list --tags 2>$null)) {
    $tag = git -C $repositoryRootPath describe --exact-match --tags $rev 2>$null
    if ($tag -match $semVerMatch) {#
      $version['TAGGED_RELEASE'] = 0
      $version['RESOURCE_BASE_VERSION'] = $Matches[1..3]
      $version['INSTALLER_VERSION'] = ($Matches[1..3] -join '.')
      break;
    }
  }
}

$version['BUILD_GIT_VERSION_NUMBER'] = $gitRevision
$version['BUILD_GIT_VERSION_STRING'] = $gitVersionString

$version.GetEnumerator() | %{
  $type = $_.Value.GetType()
  $value = $_.Value
  $fmtValue = switch ($type) {
    ([string]) {"`"$value`""}
    ([int]) {$value.ToString()}
    ([bool]) {([int]$value).ToString()}
    ([object[]]) {$value -join ', '}
    default {
      Write-Host "no format known for type '$type' - trying default string conversion" -ForegroundColor Red
      {"`"$($value.ToString())`""}
    }
  }
  "`n#define $($_.Key) $($fmtValue)"
} | Out-File -FilePath $gitVersionHeaderPath -Encoding utf8
