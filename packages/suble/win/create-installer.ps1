#!/usr/bin/env powershell
# Builds Suble's installer, as Aegisub's tools/win-installer-setup.ps1 builds its own: the Visual C++
# runtime, the Inno Setup languages that do not come with Inno Setup and DependencyControl are fetched
# into <build>\installer-deps, then Inno Setup's compiler makes <build>\Suble-<version>-<arch>.exe.
# The program is staged first, exactly as the portable copy has it, so the two carry the same files.
#
#   meson compile -C build suble-win-installer
#
# or directly: create-installer.ps1 <build folder> <source folder> [x64|arm64]
param (
    [Parameter(Position = 0, Mandatory = $true)]
    [ValidateNotNullOrEmpty()]
    [string]$BuildRoot,
    [Parameter(Position = 1, Mandatory = $true)]
    [ValidateNotNullOrEmpty()]
    [string]$SourceRoot,
    [Parameter(Position = 2)]
    [ValidateSet('x64', 'arm64')]
    [string]$Architecture = 'x64'
)

$ErrorActionPreference = 'Stop'
$BuildRoot = (Resolve-Path $BuildRoot).Path
$SourceRoot = (Resolve-Path $SourceRoot).Path

# The program, staged as the portable copy has it; the installer leaves out its config.ini.
& powershell -ExecutionPolicy Bypass -File (Join-Path $SourceRoot 'packages\suble\win\create-portable.ps1') `
    $BuildRoot $SourceRoot $Architecture -NoZip -NoDependencyControl
if ($LASTEXITCODE -ne 0) { throw "staging the program failed (exit $LASTEXITCODE)" }

$DepsDir = Join-Path $BuildRoot 'installer-deps'
New-Item -ItemType Directory -Path $DepsDir -Force | Out-Null

# The Visual C++ runtime, from where Aegisub's script takes it
$RedistDir = Join-Path $DepsDir 'VC_redist'
$RedistName = "VC_redist.$Architecture.exe"
$RedistPath = Join-Path $RedistDir $RedistName
if (!(Test-Path $RedistPath)) {
    New-Item -ItemType Directory -Path $RedistDir -Force | Out-Null
    Invoke-WebRequest "https://aka.ms/vs/17/release/$RedistName" -OutFile $RedistPath -UseBasicParsing
}

# The languages Aegisub's installer offers that Inno Setup does not ship, from the same release of them
# (GitHub's raw file server turns connections away now and then with "503 Backend.max_conn reached", so
# each file is tried a few times, and the folder is only kept once every file is in it, so a download
# cut short is fetched again next time rather than taken as done.)
$LangsDir = Join-Path $DepsDir 'innosetup-langs'
if (!(Test-Path $LangsDir)) {
    $LangsPartial = "$LangsDir.partial"
    if (Test-Path $LangsPartial) { Remove-Item -Recurse -Force $LangsPartial }
    New-Item -ItemType Directory -Path $LangsPartial | Out-Null
    $LangBaseUrl = 'https://raw.github.com/jrsoftware/issrc/is-6_7_3/Files/Languages/Unofficial'
    $Languages = @(
        'Greek', 'Basque', 'Galician', 'Indonesian',
        'SerbianCyrillic', 'SerbianLatin', 'ChineseSimplified', 'ChineseTraditional'
    )
    foreach ($lang in $Languages) {
        for ($try = 1; ; $try++) {
            try {
                Invoke-WebRequest "$LangBaseUrl/$lang.isl" -OutFile (Join-Path $LangsPartial "$lang.isl") -UseBasicParsing
                break
            } catch {
                if ($try -ge 5) { throw }
                Write-Host "Downloading $lang.isl failed ($($_.Exception.Message)); trying again in $($try * 10) s"
                Start-Sleep -Seconds ($try * 10)
            }
        }
    }
    Move-Item $LangsPartial $LangsDir
}

# DependencyControl, which the installer offers as a component of its own
& powershell -ExecutionPolicy Bypass -File (Join-Path $SourceRoot 'packages\suble\win\get-dependencycontrol.ps1') $DepsDir
if ($LASTEXITCODE -ne 0) { throw "fetching DependencyControl failed (exit $LASTEXITCODE)" }

# Inno Setup's compiler: on the PATH, as Aegisub's script expects it, or where Inno Setup 6 installs it
$Iscc = (Get-Command iscc -ErrorAction SilentlyContinue).Source
if (!$Iscc) {
    foreach ($dir in @(${env:ProgramFiles(x86)}, $env:ProgramFiles, "$env:LOCALAPPDATA\Programs")) {
        if ($dir -and (Test-Path "$dir\Inno Setup 6\ISCC.exe")) { $Iscc = "$dir\Inno Setup 6\ISCC.exe"; break }
    }
}
if (!$Iscc) { throw 'Inno Setup 6 was not found: install it from https://jrsoftware.org/isinfo.php' }

$Env:BUILD_ROOT = $BuildRoot
$Env:SOURCE_ROOT = $SourceRoot
$Iss = Join-Path $SourceRoot 'packages\suble\win\suble.iss'
if ($Architecture -eq 'arm64') {
    & $Iscc /DARM64 $Iss
} else {
    & $Iscc $Iss
}
if ($LASTEXITCODE -ne 0) { throw "Inno Setup failed (exit $LASTEXITCODE)" }
