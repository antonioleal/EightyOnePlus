<#
.SYNOPSIS
make-msi.ps1 - build the Windows installer of EightyOne+:
EightyOnePlus-<version>-windows-<arch>.msi.

.DESCRIPTION
Usage: packages\Windows\make-msi.ps1 [-Arch x64|arm64] [-OutDir DIR] [-Jobs N] [-Reuse]

  -Arch    the architecture to build for (default: this machine's)
  -OutDir  where the MSI goes (default: the top of the source tree)
  -Jobs    parallel jobs (default: number of CPUs)
  -Reuse   use the folder make-zip.ps1 left in build-release-ARCH\zip as
           it is, instead of running make-zip.ps1 first

The installer holds what the portable zip holds (make-zip.ps1 builds the
program and gathers it, so the zip is made too).  It asks whether to
install for all users or just for the one installing, offers a desktop
shortcut, adds EightyOne+ to the Start menu and to Explorer's "Open with"
list for its files, and can be uninstalled from Settings > Apps
(EightyOnePlus.wxs).

It is made with the WiX Toolset 7: its command-line tools are unpacked
from their MSI into deps\wix-VERSION (files only: nothing is installed in
Windows), its UI extension is fetched from NuGet into
build-release-ARCH\msi.  WiX's binaries come under the Open Source
Maintenance Fee EULA (a fee only for revenue-generating users with
US$10,000 or more a year; EightyOne+ earns nothing), which this script
accepts for its builds (-acceptEula wix7).
See packages\Windows\README.
#>
param(
    [ValidateSet('x64', 'arm64')] [string] $Arch,
    [string] $OutDir,
    [int] $Jobs = [Environment]::ProcessorCount,
    [switch] $Reuse
)
$ErrorActionPreference = 'Stop'
$Here = $PSScriptRoot
$Top = (Resolve-Path (Join-Path $Here '..\..')).Path
. (Join-Path $Top 'tools\windows\vsenv.ps1')

$WixVersion = '7.0.1'
$WixMsiSha256 = '93673C89AB33B1FD3F07AD5E609B7CAE694BD716B2914259B61A41C02303B64C'

if (-not $Arch) { $Arch = Get-HostArch }
if (-not $OutDir) { $OutDir = $Top }
$OutDir = (Resolve-Path $OutDir).Path
$Build = Join-Path $Top "build-release-$Arch"
$Version = (Select-String -Path (Join-Path $Top 'CMakeLists.txt') `
            -Pattern '^project\(EightyOne VERSION ([0-9.]+)').Matches[0].Groups[1].Value
$Name = "EightyOnePlus-$Version-windows-$Arch"
$Msi = Join-Path $OutDir "$Name.msi"
# An MSI version has three numbers that count: 1.41.000 -> 1.41.0.
$parts = $Version.Split('.')
$MsiVersion = '{0}.{1}.{2}' -f [int]$parts[0], [int]$parts[1], [int]$parts[2]

# The program and its data, gathered by make-zip.ps1.
if (-not $Reuse) {
    Invoke-Checked powershell -NoProfile -ExecutionPolicy Bypass `
        -File (Join-Path $Here 'make-zip.ps1') -Arch $Arch -Jobs $Jobs -OutDir $OutDir
}
$Stage = Join-Path $Build "zip\$Name"
if (-not (Test-Path (Join-Path $Stage 'EightyOnePlus.exe'))) { throw "$Stage has no EightyOnePlus.exe (run make-zip.ps1)" }

# WiX's command-line tools, unpacked once.
$Deps = Join-Path $Top 'deps'
$WixDir = Join-Path $Deps "wix-$WixVersion"
$Wix = Get-ChildItem -Recurse -Filter wix.exe $WixDir -ErrorAction SilentlyContinue | Select-Object -First 1
if (-not $Wix) {
    $downloads = Join-Path $Deps 'downloads'
    New-Item -ItemType Directory -Force $downloads | Out-Null
    $wixMsi = Join-Path $downloads "wix-cli-x64-$WixVersion.msi"
    if (-not (Test-Path $wixMsi)) {
        Write-Host "==> Downloading the WiX Toolset $WixVersion"
        Invoke-WebRequest -UseBasicParsing -OutFile "$wixMsi.part" `
            "https://github.com/wixtoolset/wix/releases/download/v$WixVersion/wix-cli-x64.msi"
        Move-Item -Force "$wixMsi.part" $wixMsi
    }
    if ((Get-FileHash -Algorithm SHA256 $wixMsi).Hash -ne $WixMsiSha256) {
        throw "Checksum mismatch for $wixMsi (delete it to download again)"
    }
    Write-Host "==> Unpacking the WiX Toolset into deps\wix-$WixVersion"
    # An administrative install: the files only, nothing registered.
    $p = Start-Process msiexec.exe -Wait -PassThru -ArgumentList @('/a', "`"$wixMsi`"", '/qn', "TARGETDIR=`"$WixDir`"")
    if ($p.ExitCode -ne 0) { throw "Unpacking WiX failed (msiexec exit code $($p.ExitCode))" }
    $Wix = Get-ChildItem -Recurse -Filter wix.exe $WixDir | Select-Object -First 1
    if (-not $Wix) { throw "No wix.exe in $WixDir" }
}
$Wix = $Wix.FullName
# wix.exe called directly: Invoke-Checked would take its dash options for its own.
function Invoke-Wix {
    & $Wix @args
    if ($LASTEXITCODE -ne 0) { throw "wix $($args[0]) failed (exit code $LASTEXITCODE)" }
}

Write-Host "==> Making $Name.msi"
$Work = Join-Path $Build 'msi'
New-Item -ItemType Directory -Force $Work | Out-Null
Push-Location $Work
try {
    # The UI extension (WiX's dialogs), into .wix\extensions here.
    Invoke-Wix extension add -acceptEula wix7 "WixToolset.UI.wixext/$WixVersion"

    # The licence page shows GPL-2 as RTF: the text, escaped, a paragraph a line.
    $Rtf = Join-Path $Work 'GPL-2.rtf'
    $text = [IO.File]::ReadAllText((Join-Path $Top 'src\gpl.txt'))
    $text = $text.Replace('\', '\\').Replace('{', '\{').Replace('}', '\}') -replace "`r?`n", "\par`n"
    $rtfText = "{\rtf1\ansi\deff0{\fonttbl{\f0 Courier New;}}\f0\fs16`n" + $text + "}"
    [IO.File]::WriteAllText($Rtf, $rtfText, [Text.Encoding]::ASCII)

    # The installer's pictures, kept as PNG here: Windows Installer shows
    # only BMP (or JPEG).  installer-dialog.png is the welcome and finish
    # pages' background, installer-banner.png the other pages' top.
    Add-Type -AssemblyName System.Drawing
    $Bmp = @{}
    foreach ($pic in 'dialog', 'banner') {
        $Bmp[$pic] = Join-Path $Work "installer-$pic.bmp"
        $image = [Drawing.Image]::FromFile((Join-Path $Here "installer-$pic.png"))
        try { $image.Save($Bmp[$pic], [Drawing.Imaging.ImageFormat]::Bmp) } finally { $image.Dispose() }
    }

    # WiX's debug file (.wixpdb) stays here, not beside the MSI.
    if (Test-Path $Msi) { Remove-Item -Force $Msi }
    Invoke-Wix build -acceptEula wix7 -arch $Arch `
        -ext WixToolset.UI.wixext `
        -d "Version=$MsiVersion" -d "Stage=$Stage" `
        -d "Icon=$(Join-Path $Top 'port\resources\windows\EightyOne.ico')" -d "LicenseRtf=$Rtf" `
        -d "DialogBmp=$($Bmp['dialog'])" -d "BannerBmp=$($Bmp['banner'])" `
        -pdb (Join-Path $Work "$Name.wixpdb") -o $Msi (Join-Path $Here 'EightyOnePlus.wxs')
} finally {
    Pop-Location
}
Write-Host ("==> Done: $Msi ({0:F1} MB)" -f ((Get-Item $Msi).Length / 1MB))
