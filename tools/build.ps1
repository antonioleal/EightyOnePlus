<#
.SYNOPSIS
tools\build.ps1 - configure and compile EightyOne+ on Windows (what build.sh does
on Linux and macOS).

.DESCRIPTION
Usage: .\tools\build.ps1 [options]   (from any folder)

  -Arch x64|arm64  the architecture to build for (default: this machine's);
                   ARM64 is cross-compiled on an x64 machine
  -Clean           remove the build directory first (full rebuild)
  -Debug           Debug build (default: RelWithDebInfo)
  -Release         Release build
  -Test            run the test suite after building (not when
                   cross-compiling: ARM64 programs do not run on x64)
  -NoGui           only the emulator core, eightyoneplus-headless and the tests
  -AllWarnings     every compiler warning (/W4, none left out), for an
                   audit, e.g. before a release
  -Jobs N          parallel jobs (default: number of CPUs)

Output goes to build-ARCH in the source tree: the emulator (EightyOnePlus.exe),
eightyoneplus-headless.exe and eo-core-tests.exe.  The first build also builds
zlib, SDL3 and wxWidgets into deps (tools\windows\build-deps.ps1; once
per architecture).  Needs Visual Studio 2022 or its Build Tools, with the
C++ tools for the architecture and the C++ CMake tools, and Python 3:
tools\windows\get-toolchain.ps1 installs what is missing.
#>
param(
    [ValidateSet('x64', 'arm64')] [string] $Arch,
    [switch] $Clean,
    [switch] $Debug,
    [switch] $Release,
    [switch] $Test,
    [switch] $NoGui,
    [switch] $AllWarnings,
    [int] $Jobs = [Environment]::ProcessorCount
)
$ErrorActionPreference = 'Stop'
# The source tree, one level up from tools\.
$Root = Split-Path -Parent $PSScriptRoot
Set-Location $Root
. (Join-Path $Root 'tools\windows\vsenv.ps1')

if (-not $Arch) { $Arch = Get-HostArch }
$BuildDir = "build-$Arch"
$BuildType = if ($Debug) { 'Debug' } elseif ($Release) { 'Release' } else { 'RelWithDebInfo' }
$Gui = if ($NoGui) { 'OFF' } else { 'ON' }
$Warnings = if ($AllWarnings) { 'ON' } else { 'OFF' }

if ($Clean -and (Test-Path $BuildDir)) {
    Write-Host "==> Removing $BuildDir"
    Remove-Item -Recurse -Force $BuildDir
}

# The build directory records the tree's absolute location: after the tree
# was moved or copied, start afresh.  Reconfigure when the build type or
# the GUI choice changes.
$Cache = Join-Path $BuildDir 'CMakeCache.txt'
if (Test-Path $Cache) {
    $cacheText = Get-Content $Cache -Raw
    $home_ = ($Root -replace '\\', '/')
    if ($cacheText -notmatch "(?m)^CMAKE_HOME_DIRECTORY:INTERNAL=$([regex]::Escape($home_))\r?$") {
        Write-Host "==> Source tree moved, removing the old $BuildDir"
        Remove-Item -Recurse -Force $BuildDir
    } elseif ($cacheText -notmatch "(?m)^CMAKE_BUILD_TYPE:STRING=$BuildType\r?$" -or
              $cacheText -notmatch "(?m)^EO_BUILD_GUI:BOOL=$Gui\r?$") {
        Write-Host '==> Build type changed, reconfiguring'
        Remove-Item -Force $Cache
    }
}

# Visual Studio's environment only while this script runs: the
# PowerShell window that ran it is left as it was (run after run, PATH
# would grow past what vcvarsall.bat accepts).
$SavedEnv = Save-Environment
try {
    Enter-VsEnv $Arch

    # zlib, SDL3 and wxWidgets first (the configure step would build them too,
    # silently).
    Invoke-Checked powershell -NoProfile -ExecutionPolicy Bypass `
        -File tools\windows\build-deps.ps1 -Arch $Arch -Jobs $Jobs

    $what = if ($AllWarnings) { ", all warnings" } else { "" }
    Write-Host "==> Configuring ($BuildType, $Arch$what)"
    Invoke-Checked cmake -S . -B $BuildDir -G Ninja "-DCMAKE_BUILD_TYPE=$BuildType" "-DEO_BUILD_GUI=$Gui" "-DEO_ALL_WARNINGS=$Warnings" | Out-Null

    Write-Host "==> Compiling with $Jobs jobs"
    Invoke-Checked cmake --build $BuildDir -j $Jobs

    if ($Test) {
        if ($Arch -ne (Get-HostArch)) {
            Write-Host "==> Not running the tests: $Arch programs do not run on this $(Get-HostArch) machine"
        } else {
            Write-Host '==> Running tests'
            Push-Location $BuildDir
            try { Invoke-Checked ctest --output-on-failure } finally { Pop-Location }
        }
    }

    $Exe = Join-Path $BuildDir 'EightyOnePlus.exe'
    if (Test-Path $Exe) { Write-Host "==> Done: run $Exe" } else { Write-Host "==> Done: programs in $BuildDir" }
} finally {
    Restore-Environment $SavedEnv
}
