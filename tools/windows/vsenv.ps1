# vsenv.ps1 - Visual Studio's C++ build environment in this PowerShell
# process: what vcvarsall.bat sets for the architecture (cl, link, the
# Windows SDK, CMake and Ninja on the path).  Dot-sourced by tools\build.ps1 and
# tools/windows/build-deps.ps1:
#
#   . tools\windows\vsenv.ps1
#   Enter-VsEnv x64        # or arm64 (cross-compiled on an x64 machine)

function Get-HostArch {
    # A 32-bit or emulated PowerShell names the machine's architecture in
    # PROCESSOR_ARCHITEW6432.
    if ($env:PROCESSOR_ARCHITECTURE -eq 'ARM64' -or $env:PROCESSOR_ARCHITEW6432 -eq 'ARM64') { 'arm64' } else { 'x64' }
}

# The process's environment variables, for Restore-Environment.
function Save-Environment {
    $saved = @{}
    foreach ($v in Get-ChildItem Env:) { $saved[$v.Name] = $v.Value }
    $saved
}

# Puts the environment back as Save-Environment found it.
function Restore-Environment([hashtable] $Saved) {
    foreach ($v in @(Get-ChildItem Env:)) {
        if (-not $Saved.ContainsKey($v.Name)) { Remove-Item -Path "Env:$($v.Name)" }
    }
    foreach ($name in $Saved.Keys) { Set-Item -Path "Env:$name" -Value $Saved[$name] }
}

function Enter-VsEnv([ValidateSet('x64', 'arm64')] [string] $Arch) {
    # Already set up for this architecture (a script started by one that
    # entered it, e.g. build-deps.ps1 by tools\build.ps1): running vcvarsall.bat
    # again would only lengthen PATH.
    if ($env:VSCMD_ARG_TGT_ARCH -eq $Arch -and $env:VCToolsInstallDir -and
        (Get-Command cl -ErrorAction SilentlyContinue)) { return }
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path $vswhere)) { throw 'Visual Studio 2022 or later (or its Build Tools) is not installed: run tools\windows\get-toolchain.ps1' }
    $component = if ($Arch -eq 'arm64') { 'Microsoft.VisualStudio.Component.VC.Tools.ARM64' }
                 else { 'Microsoft.VisualStudio.Component.VC.Tools.x86.x64' }
    $vs = & $vswhere -latest -products * -requires $component -property installationPath
    if (-not $vs) { throw "Visual Studio's C++ tools for $Arch are not installed ($component): run tools\windows\get-toolchain.ps1" }
    $hostArch = Get-HostArch
    $vcArch = if ($hostArch -eq $Arch) { $Arch } else { "${hostArch}_$Arch" }
    $vcvars = Join-Path $vs 'VC\Auxiliary\Build\vcvarsall.bat'
    $lines = & cmd.exe /c "`"$vcvars`" $vcArch >nul && set"
    if ($LASTEXITCODE -ne 0) { throw "vcvarsall.bat $vcArch failed" }
    foreach ($line in $lines) {
        if ($line -match '^([^=]+)=(.*)$') { Set-Item -Path "Env:$($Matches[1])" -Value $Matches[2] }
    }
    foreach ($tool in 'cl', 'cmake', 'ninja') {
        if (-not (Get-Command $tool -ErrorAction SilentlyContinue)) {
            throw "Missing required tool: $tool (Visual Studio's C++ CMake tools): run tools\windows\get-toolchain.ps1"
        }
    }
}

# Runs a program, stopping the script if it fails.
function Invoke-Checked {
    param([string] $Program, [Parameter(ValueFromRemainingArguments)] $Arguments)
    & $Program @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Program failed (exit code $LASTEXITCODE)" }
}
