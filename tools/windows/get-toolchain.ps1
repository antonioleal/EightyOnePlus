<#
.SYNOPSIS
get-toolchain.ps1 - install what building EightyOne+ on Windows needs:
Visual Studio's C++ compiler (x64 and ARM64) with its CMake and Ninja,
Python 3 and Git.

.DESCRIPTION
Usage: tools\windows\get-toolchain.ps1 [-Check] [-Yes]

  -Check   only report what is installed and what is missing
  -Yes     install without asking first

What is already installed is kept.  When Visual Studio 2022 or later (any
edition, or its Build Tools) is installed but lacks a component, the
component is added to it; when there is none, the free Build Tools for
Visual Studio 2026 are installed, with only the C++ tools.  Python 3 and
Git are installed with winget when they are missing.  Everything comes
from Microsoft's, Python's and Git's own installers, through winget
(Windows 10 and 11 have it: the "App Installer" from the Microsoft Store).

Visual Studio asks for administrator rights once (the Windows prompt) and
downloads a few GB.  Afterwards, open a new PowerShell window (so that it
sees Python and Git) and run .\tools\build.ps1.  See README.md, "Windows".
#>
param(
    [switch] $Check,
    [switch] $Yes
)
$ErrorActionPreference = 'Stop'

# Visual Studio: the C++ workload (with its recommended components: the
# Windows SDK), the compilers for both architectures, and CMake with Ninja.
# The Build Tools call the workload VCTools, the full editions
# NativeDesktop.
$VsWorkloads = @{
    'Microsoft.VisualStudio.Product.BuildTools' = 'Microsoft.VisualStudio.Workload.VCTools'
    'other'                                     = 'Microsoft.VisualStudio.Workload.NativeDesktop'
}
$VsComponents = [ordered]@{
    'Microsoft.VisualStudio.Component.VC.Tools.x86.x64' = 'C++ x64/x86 build tools'
    'Microsoft.VisualStudio.Component.VC.Tools.ARM64'   = 'C++ ARM64 build tools'
    'Microsoft.VisualStudio.Component.VC.CMake.Project' = 'C++ CMake tools for Windows (CMake, Ninja)'
}
$VsBuildToolsId = 'Microsoft.VisualStudio.BuildTools'     # Build Tools for Visual Studio 2026
$PythonId = 'Python.Python.3.14'
$GitId = 'Git.Git'

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'

# The newest Visual Studio 2022 or later:
# @{ Path; Name; Workload; Missing = workload and components it lacks }.
# vswhere -latest gives that one instance.  (Not "-sort" and the first of
# the list: Windows PowerShell 5.1's ConvertFrom-Json gives a JSON array
# back as one object, so with two Visual Studios installed the "first"
# was all of them, their paths run together.)
function Find-VisualStudio {
    if (-not (Test-Path $vswhere)) { return $null }
    $vs = & $vswhere -products '*' -version '[17.0,)' -latest -format json | ConvertFrom-Json
    if (-not $vs) { return $null }
    $workload = if ($VsWorkloads.ContainsKey($vs.productId)) { $VsWorkloads[$vs.productId] } else { $VsWorkloads['other'] }
    # Each one asked of vswhere; the instance found must be among those that
    # have it (not -latest here: that could be an older one that has it).
    $missing = @(@($workload) + @($VsComponents.Keys) | Where-Object {
        $with = @(& $vswhere -products '*' -version '[17.0,)' -requires $_ -property installationPath)
        $with -notcontains $vs.installationPath
    })
    [pscustomobject]@{ Path = $vs.installationPath; Name = $vs.displayName; Workload = $workload; Missing = $missing }
}

function Get-Description([string] $id) {
    if ($VsComponents.Contains($id)) { $VsComponents[$id] } else { 'the C++ workload ("Desktop development with C++")' }
}

# A real Python 3 (not the Microsoft Store's "python" placeholder, which
# only offers to install it).
function Test-Python {
    # (Its message on stderr must not stop the script.)
    $ErrorActionPreference = 'Continue'
    foreach ($cmd in 'python', 'py') {
        if (Get-Command $cmd -ErrorAction SilentlyContinue) {
            $version = & $cmd --version 2>&1 | Out-String
            if ($LASTEXITCODE -eq 0 -and $version -match '^Python 3\.') { return $version.Trim() }
        }
    }
    return $null
}

function Test-Git {
    $ErrorActionPreference = 'Continue'
    if (Get-Command git -ErrorAction SilentlyContinue) { return (& git --version 2>&1 | Out-String).Trim() }
    return $null
}

function Show-State {
    $script:vs = Find-VisualStudio
    $script:python = Test-Python
    $script:git = Test-Git
    Write-Host '==> Found'
    if ($vs) {
        Write-Host "    Visual Studio: $($vs.Name) ($($vs.Path))"
        foreach ($c in @($vs.Workload) + @($VsComponents.Keys)) {
            $state = if ($vs.Missing -contains $c) { 'MISSING' } else { 'ok' }
            Write-Host ("      {0,-52} {1}" -f (Get-Description $c), $state)
        }
    } else {
        Write-Host '    Visual Studio 2022 or later: MISSING'
    }
    Write-Host "    Python 3: $(if ($python) { $python } else { 'MISSING' })"
    Write-Host "    Git: $(if ($git) { $git } else { 'MISSING' })"
}

Show-State

$todo = @()
if (-not $vs) { $todo += 'the Build Tools for Visual Studio 2026 with the C++ tools above (a few GB)' }
elseif ($vs.Missing) { $todo += "to $($vs.Name): " + (($vs.Missing | ForEach-Object { Get-Description $_ }) -join ', ') }
if (-not $python) { $todo += "Python 3 ($PythonId)" }
if (-not $git) { $todo += "Git ($GitId)" }

if (-not $todo) {
    Write-Host '==> Everything needed is installed: run .\tools\build.ps1'
    exit 0
}
Write-Host '==> To install:'
$todo | ForEach-Object { Write-Host "    $_" }
if ($Check) { exit 1 }

if (-not (Get-Command winget -ErrorAction SilentlyContinue)) {
    throw 'winget is missing: install "App Installer" from the Microsoft Store, then run this again'
}
if (-not $Yes) {
    $answer = Read-Host 'Install these now? [y/N]'
    if ($answer -notmatch '^(y|yes)$') { Write-Host 'Nothing installed.'; exit 1 }
}

# Arguments for Visual Studio's installer: the workload and components, a
# progress window without questions, no restart.  --wait only for the
# bootstrapper winget runs (else it returns before the installation is
# done); the installed Visual Studio's own setup.exe refuses it, and
# Start-Process -Wait waits for that one.
function Get-VsArguments([string] $workload, [switch] $Wait) {
    $a = @('--add', $workload, '--includeRecommended')
    foreach ($c in $VsComponents.Keys) { $a += @('--add', $c) }
    $a += @('--passive', '--norestart')
    if ($Wait) { $a += '--wait' }
    $a
}

if (-not $vs) {
    Write-Host '==> Installing the Build Tools for Visual Studio 2026 (this takes a while)'
    & winget install --id $VsBuildToolsId --exact --source winget `
        --accept-package-agreements --accept-source-agreements `
        --override ((Get-VsArguments $VsWorkloads['Microsoft.VisualStudio.Product.BuildTools'] -Wait) -join ' ')
} elseif ($vs.Missing) {
    Write-Host "==> Adding the missing components to $($vs.Name)"
    $setup = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\setup.exe'
    $arguments = @('modify', '--installPath', "`"$($vs.Path)`"") + (Get-VsArguments $vs.Workload)
    $p = Start-Process $setup -ArgumentList $arguments -Verb RunAs -Wait -PassThru
    Write-Host "    (Visual Studio's installer exited with code $($p.ExitCode); its logs are in $env:TEMP)"
}
if (-not $python) {
    Write-Host '==> Installing Python 3'
    & winget install --id $PythonId --exact --source winget --scope user `
        --accept-package-agreements --accept-source-agreements
}
if (-not $git) {
    Write-Host '==> Installing Git'
    & winget install --id $GitId --exact --source winget `
        --accept-package-agreements --accept-source-agreements
}

# The installers' exit codes vary (a restart wanted, already installed):
# what counts is what is there now.  This window does not see a new
# Python's or Git's PATH yet: look where they are installed too.
$env:Path = [Environment]::GetEnvironmentVariable('Path', 'Machine') + ';' +
            [Environment]::GetEnvironmentVariable('Path', 'User')
Show-State
if (-not $vs -or $vs.Missing -or -not $python -or -not $git) {
    throw 'Something is still missing (see above); run this again, or install it by hand (README.md, "Windows")'
}
Write-Host '==> Done.  Open a new PowerShell window, then run .\tools\build.ps1 in the source folder.'
