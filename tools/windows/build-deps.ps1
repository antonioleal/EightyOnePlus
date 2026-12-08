<#
.SYNOPSIS
build-deps.ps1 - download and build the libraries the Windows front end is
linked with: zlib, SDL3 and wxWidgets, as static libraries with the static
C runtime (the program then needs no DLLs and no Visual C++
redistributable).  The versions of SDL3 and wxWidgets are the Mac's
(tools/macos/build-deps.sh).

.DESCRIPTION
Usage: tools\windows\build-deps.ps1 [-Arch x64|arm64] [-Force] [-Jobs N]

  -Arch    the architecture to build for (default: this machine's); ARM64
           is cross-compiled on an x64 machine
  -Force   rebuild even if the libraries are already built
  -Jobs    parallel jobs (default: number of CPUs)

Needs Visual Studio 2022 (or its Build Tools) with the C++ tools for the
architecture ("MSVC ... ARM64" for arm64), CMake and Ninja (both come with
Visual Studio's C++ CMake tools).  The script sets up Visual Studio's
build environment itself, so it runs from any PowerShell.

Everything goes to deps\ at the top of the source tree (not in git):
  deps\downloads              the release archives (checked against a SHA-256
                              below; put them there by hand to build offline)
  deps\src-ARCH, build-ARCH unpacked sources and build trees (removed after)
  deps\windows-ARCH           the installed libraries: CMakeLists.txt finds
                              them here

CMakeLists.txt runs this script when deps\windows-ARCH is missing or out of
date, so it does not normally need to be run by hand.
#>
param(
    [ValidateSet('x64', 'arm64')] [string] $Arch,
    [switch] $Force,
    [int] $Jobs = [Environment]::ProcessorCount
)
$ErrorActionPreference = 'Stop'

$ZlibVersion = '1.4'
$ZlibArchive = "zlib-$ZlibVersion.tar.gz"
$ZlibUrl = "https://github.com/madler/zlib/releases/download/v$ZlibVersion/$ZlibArchive"
$ZlibSha256 = '02dd159783677a749c04adbdd02b55b8a2bcc7e054f51b76b549199a916ad584'

$WxVersion = '3.2.12'
$WxArchive = "wxWidgets-$WxVersion.tar.bz2"
$WxUrl = "https://github.com/wxWidgets/wxWidgets/releases/download/v$WxVersion/$WxArchive"
$WxSha256 = 'a62719bb5e1dcc41c1a6fc1eecd499c7ee8521f70402c7b1bb3342a1e16344e0'

$SdlVersion = '3.4.22'
$SdlArchive = "SDL3-$SdlVersion.tar.gz"
$SdlUrl = "https://github.com/libsdl-org/SDL/releases/download/release-$SdlVersion/$SdlArchive"
$SdlSha256 = '60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427'

. (Join-Path $PSScriptRoot 'vsenv.ps1')
Set-Alias Run Invoke-Checked
if (-not $Arch) { $Arch = Get-HostArch }

$Top = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$Deps = Join-Path $Top 'deps'
$Prefix = Join-Path $Deps "windows-$Arch"
$Build = Join-Path $Deps "build-$Arch"
$Src = Join-Path $Deps "src-$Arch"
$StampText = "zlib $ZlibVersion, wxWidgets $WxVersion, SDL3 $SdlVersion, $Arch, static runtime"
$Stamp = Join-Path $Prefix '.stamp'

if (-not $Force -and (Test-Path $Stamp) -and ((Get-Content $Stamp -Raw).Trim() -eq $StampText)) {
    Write-Host "==> zlib $ZlibVersion, wxWidgets $WxVersion and SDL3 $SdlVersion are already built in deps\windows-$Arch"
    exit 0
}

# Visual Studio's environment only while this script runs: the
# PowerShell window that ran it is left as it was (run after run, PATH
# would grow past what vcvarsall.bat accepts).
$SavedEnv = Save-Environment
try {
    Enter-VsEnv $Arch

    # The cmake to use: $env:CMAKE (CMakeLists.txt passes its own), else the one
    # on the path (Visual Studio's, after vcvarsall).
    $CMake = if ($env:CMAKE) { $env:CMAKE } else { (Get-Command cmake).Source }
    # Windows' own tar (bsdtar) unpacks .tar.gz and .tar.bz2.
    $Tar = Join-Path $env:SystemRoot 'System32\tar.exe'

    # fetch <url> <file> <sha256>
    function Fetch([string] $Url, [string] $Name, [string] $Sha256) {
        $file = Join-Path $Deps "downloads\$Name"
        New-Item -ItemType Directory -Force (Split-Path $file) | Out-Null
        if (-not (Test-Path $file)) {
            Write-Host "==> Downloading $Name"
            $ProgressPreference = 'SilentlyContinue'      # much faster
            Invoke-WebRequest -Uri $Url -OutFile "$file.part" -UseBasicParsing
            Move-Item -Force "$file.part" $file
        }
        if ((Get-FileHash -Algorithm SHA256 $file).Hash -ne $Sha256.ToUpper()) {
            throw "Checksum mismatch for $file (delete it to download again)"
        }
    }

    # unpack <archive> <directory name inside it>
    function Unpack([string] $Name, [string] $Dir) {
        $target = Join-Path $Src $Dir
        if (Test-Path $target) { Remove-Item -Recurse -Force $target }
        New-Item -ItemType Directory -Force $Src | Out-Null
        Run $Tar -xf (Join-Path $Deps "downloads\$Name") -C $Src
    }

    # Paths for CMake: forward slashes (a backslash starts an escape there).
    $PrefixCm = $Prefix -replace '\\', '/'
    $Common = @(
        '-G', 'Ninja',
        '-DCMAKE_BUILD_TYPE=Release',
        '-DCMAKE_POLICY_DEFAULT_CMP0091=NEW',
        '-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded',
        "-DCMAKE_INSTALL_PREFIX=$PrefixCm",
        '-DCMAKE_INSTALL_LIBDIR=lib',
        "-DCMAKE_PREFIX_PATH=$PrefixCm"
    )

    Fetch $ZlibUrl $ZlibArchive $ZlibSha256
    Fetch $SdlUrl $SdlArchive $SdlSha256
    Fetch $WxUrl $WxArchive $WxSha256

    foreach ($dir in $Prefix, $Build) { if (Test-Path $dir) { Remove-Item -Recurse -Force $dir } }

    # ---------------------------------------------------------------- zlib ---
    # Static only; CMakeLists.txt and wxWidgets are told the file's name.
    Write-Host "==> Building zlib $ZlibVersion ($Arch)"
    Unpack $ZlibArchive "zlib-$ZlibVersion"
    Run $CMake -S (Join-Path $Src "zlib-$ZlibVersion") -B (Join-Path $Build 'zlib') @Common `
        -DZLIB_BUILD_SHARED=OFF -DZLIB_BUILD_STATIC=ON -DZLIB_BUILD_TESTING=OFF | Out-Null
    Run $CMake --build (Join-Path $Build 'zlib') -j $Jobs
    Run $CMake --install (Join-Path $Build 'zlib') | Out-Null
    $ZlibLib = Get-ChildItem (Join-Path $Prefix 'lib') -Filter '*z*.lib' | Select-Object -First 1
    if (-not $ZlibLib) { throw 'zlib built no library' }
    $ZlibArgs = @("-DZLIB_INCLUDE_DIR=$PrefixCm/include", "-DZLIB_LIBRARY=$($ZlibLib.FullName -replace '\\', '/')")

    # ---------------------------------------------------------------- SDL3 ---
    Write-Host "==> Building SDL3 $SdlVersion ($Arch)"
    Unpack $SdlArchive "SDL3-$SdlVersion"
    Run $CMake -S (Join-Path $Src "SDL3-$SdlVersion") -B (Join-Path $Build 'sdl3') @Common `
        -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST_LIBRARY=OFF `
        -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF -DSDL_INSTALL_DOCS=OFF | Out-Null
    Run $CMake --build (Join-Path $Build 'sdl3') -j $Jobs
    Run $CMake --install (Join-Path $Build 'sdl3') | Out-Null

    # ----------------------------------------------------------- wxWidgets ---
    # Static, wxMSW, with its own copies of the image and regex libraries; zlib
    # is the one above (the emulator core uses it too).  The parts EightyOne
    # does not use are left out, as on the Mac.  Built with Ninja, wxWidgets
    # names its library folder after the pointer size only: lib\vc_x64_lib for
    # ARM64 too (the code in it is ARM64; each architecture has its own prefix).
    Write-Host "==> Building wxWidgets $WxVersion ($Arch)"
    Unpack $WxArchive "wxWidgets-$WxVersion"
    Run $CMake -S (Join-Path $Src "wxWidgets-$WxVersion") -B (Join-Path $Build 'wx') @Common @ZlibArgs `
        -DwxBUILD_SHARED=OFF -DwxBUILD_MONOLITHIC=OFF -DwxBUILD_USE_STATIC_RUNTIME=ON `
        -DwxBUILD_SAMPLES=OFF -DwxBUILD_TESTS=OFF -DwxBUILD_DEMOS=OFF `
        -DwxBUILD_BENCHMARKS=OFF -DwxBUILD_INSTALL=ON `
        -DwxUSE_ZLIB=sys -DwxUSE_LIBPNG=builtin -DwxUSE_LIBJPEG=builtin `
        -DwxUSE_LIBTIFF=builtin -DwxUSE_EXPAT=builtin -DwxUSE_REGEX=builtin `
        -DwxUSE_NANOSVG=builtin -DwxUSE_LIBLZMA=OFF `
        -DwxUSE_WEBVIEW=OFF -DwxUSE_STC=OFF -DwxUSE_MEDIACTRL=OFF `
        -DwxUSE_OPENGL=OFF -DwxUSE_GLCANVAS=OFF -DwxUSE_RIBBON=OFF `
        -DwxUSE_PROPGRID=OFF -DwxUSE_RICHTEXT=OFF -DwxUSE_AUI=OFF `
        -DwxUSE_XRC=OFF -DwxUSE_QA=OFF | Out-Null
    Run $CMake --build (Join-Path $Build 'wx') -j $Jobs
    Run $CMake --install (Join-Path $Build 'wx') | Out-Null

    Set-Content -Path $Stamp -Value $StampText
    Remove-Item -Recurse -Force $Build, $Src
    Write-Host "==> Done: $Prefix"
} finally {
    Restore-Environment $SavedEnv
}
