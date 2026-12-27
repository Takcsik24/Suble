#!/usr/bin/env powershell
# Fetches DependencyControl for the Windows packages, as Aegisub's tools/win-installer-setup.ps1 does:
# the release zip from TypesettingTools' GitHub releases, unpacked into <deps folder>\DependencyControl
# and kept there while it is the wanted version, which is checked from the version marker in
# automation\include\l0\DependencyControl.moon. Aegisub unpacks with 7-Zip; Suble uses PowerShell's own
# Expand-Archive, so building needs nothing more.
#
#   get-dependencycontrol.ps1 <deps folder> [version]
param (
    [Parameter(Position = 0, Mandatory = $true)]
    [ValidateNotNullOrEmpty()]
    [string]$DepsDir,
    # The latest release; Aegisub's script pins an older one
    [Parameter(Position = 1)]
    [string]$DepCtrlVersion = '0.9.1'
)

$ErrorActionPreference = 'Stop'
New-Item -ItemType Directory -Path $DepsDir -Force | Out-Null
$DepsDir = (Resolve-Path $DepsDir).Path

# DependencyControl
$DepCtrlDir = Join-Path $DepsDir "DependencyControl"

function Get-CachedDepCtrlVersion {
	param([Parameter(Mandatory = $true)][string]$Root)
	$module = Join-Path $Root "automation\include\l0\DependencyControl.moon"
	if (!(Test-Path -LiteralPath $module -PathType Leaf)) {
		return $null
	}
	$marker = Select-String -LiteralPath $module -Pattern 'version:\s*"([^"]+)".*--\s*@\{l0\.DependencyControl:version\}' |
		Select-Object -First 1
	if (!$marker) {
		return $null
	}
	$marker.Matches[0].Groups[1].Value
}

if ((Get-CachedDepCtrlVersion $DepCtrlDir) -ne $DepCtrlVersion) {
	$depCtrlUrl = "https://github.com/TypesettingTools/DependencyControl/releases/download/v$DepCtrlVersion/DependencyControl-v$DepCtrlVersion.zip"
	$depCtrlStagingDir = Join-Path $DepsDir ("DependencyControl-{0}" -f [guid]::NewGuid().ToString("N"))
	$depCtrlZip = Join-Path $depCtrlStagingDir "DependencyControl.zip"

	try {
		New-Item -ItemType Directory -Path $depCtrlStagingDir | Out-Null
		Invoke-WebRequest $depCtrlUrl -OutFile $depCtrlZip -UseBasicParsing
		Expand-Archive -LiteralPath $depCtrlZip -DestinationPath $depCtrlStagingDir -Force

		$stagedVersion = Get-CachedDepCtrlVersion $depCtrlStagingDir
		if (!$stagedVersion) {
			throw "DependencyControl archive did not contain a versioned automation\include\l0\DependencyControl.moon"
		}
		if ($stagedVersion -ne $DepCtrlVersion) {
			throw "DependencyControl archive contains version $stagedVersion, expected $DepCtrlVersion"
		}

		Remove-Item -LiteralPath $depCtrlZip
		if (Test-Path -LiteralPath $DepCtrlDir) {
			Remove-Item -LiteralPath $DepCtrlDir -Recurse -Force
		}
		Rename-Item -LiteralPath $depCtrlStagingDir -NewName (Split-Path $DepCtrlDir -Leaf)
		Write-Host "DependencyControl v$DepCtrlVersion has been downloaded to $DepCtrlDir"
	} finally {
		if (Test-Path -LiteralPath $depCtrlStagingDir) {
			Remove-Item -LiteralPath $depCtrlStagingDir -Recurse -Force -ErrorAction SilentlyContinue
		}
	}
} else {
	Write-Host "DependencyControl v$DepCtrlVersion already cached at $DepCtrlDir"
}
