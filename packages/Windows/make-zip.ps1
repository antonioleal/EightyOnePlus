<#
.SYNOPSIS
make-zip.ps1 - build EightyOnePlus.exe and put it, with its ROMs, examples and
documentation, in a portable zip: EightyOnePlus-<version>-windows-<arch>.zip.

.DESCRIPTION
Usage: packages\Windows\make-zip.ps1 [-Arch x64|arm64] [-OutDir DIR] [-Jobs N]

  -Arch    the architecture to build for (default: this machine's); ARM64
           is cross-compiled on an x64 machine
  -OutDir  where the zip goes (default: the top of the source tree)
  -Jobs    parallel jobs (default: number of CPUs)

The program is built (Release) in build-release-ARCH from this source tree
as it is on disk; zlib, SDL3 and wxWidgets are built into deps\ first if
needed.  The tests are run when this machine can run the architecture's
programs.  The unpacked folder is kept in build-release-ARCH\zip.
See packages\Windows\README.
#>
param(
    [ValidateSet('x64', 'arm64')] [string] $Arch,
    [string] $OutDir,
    [int] $Jobs = [Environment]::ProcessorCount
)
$ErrorActionPreference = 'Stop'
$Here = $PSScriptRoot
$Top = (Resolve-Path (Join-Path $Here '..\..')).Path
. (Join-Path $Top 'tools\windows\vsenv.ps1')

if (-not $Arch) { $Arch = Get-HostArch }
if (-not $OutDir) { $OutDir = $Top }
$OutDir = (Resolve-Path $OutDir).Path
$Build = Join-Path $Top "build-release-$Arch"
$Version = (Select-String -Path (Join-Path $Top 'CMakeLists.txt') `
            -Pattern '^project\(EightyOne VERSION ([0-9.]+)').Matches[0].Groups[1].Value
$Name = "EightyOnePlus-$Version-windows-$Arch"
$Zip = Join-Path $OutDir "$Name.zip"

# Visual Studio's environment only while this script runs: the
# PowerShell window that ran it is left as it was (run after run, PATH
# would grow past what vcvarsall.bat accepts).
$SavedEnv = Save-Environment
try {
    Enter-VsEnv $Arch
    Invoke-Checked powershell -NoProfile -ExecutionPolicy Bypass `
        -File (Join-Path $Top 'tools\windows\build-deps.ps1') -Arch $Arch -Jobs $Jobs

    Write-Host "==> Building EightyOne+ $Version (Release, $Arch)"
    Invoke-Checked cmake -S $Top -B $Build -G Ninja -DCMAKE_BUILD_TYPE=Release -DEO_BUILD_GUI=ON | Out-Null
    Invoke-Checked cmake --build $Build -j $Jobs

    if ($Arch -eq (Get-HostArch)) {
        Write-Host '==> Testing'
        Push-Location $Build
        try { Invoke-Checked ctest --output-on-failure } finally { Pop-Location }
    } else {
        Write-Host "==> Not testing: $Arch programs do not run on this $(Get-HostArch) machine"
    }

    # The PE header's machine field: the program is the architecture's own code.
    $Exe = Join-Path $Build 'EightyOnePlus.exe'
    $bytes = [IO.File]::ReadAllBytes($Exe)
    $machine = [BitConverter]::ToUInt16($bytes, [BitConverter]::ToInt32($bytes, 0x3C) + 4)
    if ($machine -ne @{ x64 = 0x8664; arm64 = 0xAA64 }[$Arch]) { throw "EightyOnePlus.exe is not $Arch code" }

    Write-Host "==> Making $Name.zip"
    $Stage = Join-Path $Build 'zip'
    if (Test-Path $Stage) { Remove-Item -Recurse -Force $Stage }
    $Dir = Join-Path $Stage $Name
    New-Item -ItemType Directory -Force $Dir | Out-Null
    Copy-Item $Exe $Dir
    $Src = Join-Path $Top 'src'
    foreach ($d in 'ROMs', 'ROM Cartridges', 'Documentation', 'NV_Memory', 'ZXpand_SD_Card', 'Examples') {
        Copy-Item -Recurse (Join-Path $Src $d) (Join-Path $Dir $d)
    }
    # Large disk images stay <image>.tar.xz (unpacked into each user's copy of
    # Examples on first run); copies unpacked by older builds are left out.
    Get-ChildItem -Recurse -File (Join-Path $Dir 'Examples') |
        Where-Object { $_.Name -in 'divIDETest.hdf', 'ZXCFTest.hdf', 'FatTest.vhd' } |
        Remove-Item -Force
    Copy-Item (Join-Path $Src 'Release history.txt') $Dir
    Copy-Item (Join-Path $Src 'gpl.txt') (Join-Path $Dir 'GPL-2.txt')
    Copy-Item (Join-Path $Here 'LICENSES.txt') (Join-Path $Dir 'Licences.txt')
    Copy-Item (Join-Path $Here 'README') (Join-Path $Dir 'Read me.txt')

    if (Test-Path $Zip) { Remove-Item -Force $Zip }
    # Windows' own tar (bsdtar) writes a zip when the name ends in .zip.
    # (Called directly: Invoke-Checked would take tar's -a -c -f for its own.)
    & (Join-Path $env:SystemRoot 'System32\tar.exe') -a -c -f $Zip -C $Stage $Name
    if ($LASTEXITCODE -ne 0) { throw "tar failed (exit code $LASTEXITCODE)" }
    Write-Host ("==> Done: $Zip ({0:F1} MB)" -f ((Get-Item $Zip).Length / 1MB))
} finally {
    Restore-Environment $SavedEnv
}
