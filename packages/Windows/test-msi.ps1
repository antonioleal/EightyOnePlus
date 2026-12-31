<#
.SYNOPSIS
test-msi.ps1 - install the EightyOne+ MSI silently for all users and then
just for the current user, check each install, start the installed
program, and uninstall it again.

.DESCRIPTION
Usage: packages\Windows\test-msi.ps1 [-Msi FILE]

  -Msi  the MSI (default: the one make-msi.ps1 made at the top of the
        source tree for this machine)

Needs an administrator PowerShell (the all-users install).  Each install
must put the program and its ROMs in place, a Start menu shortcut (the
first install also the desktop one), and the "Open with" entry for .tzx
without becoming its default program; the program must still be running
after 10 seconds; the uninstall must take all of it away again.  The
user's settings (%APPDATA%\EightyOnePlus) are never touched.  Used by the
CI; it leaves nothing installed.
#>
param([string] $Msi)
$ErrorActionPreference = 'Stop'
$Top = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
. (Join-Path $Top 'tools\windows\vsenv.ps1')
if (-not $Msi) { $Msi = (Get-Item (Join-Path $Top "EightyOnePlus-*-windows-$(Get-HostArch).msi")).FullName }
$Log = Join-Path ([IO.Path]::GetTempPath()) 'eightyoneplus-msi.log'
$script:Failed = 0

function Expect([string] $what, [bool] $ok) {
    '  {0,-44} {1}' -f $what, $(if ($ok) { 'ok' } else { 'FAILED' })
    if (-not $ok) { $script:Failed++ }
}

function Invoke-Msi([string[]] $arguments) {
    $p = Start-Process msiexec.exe -Wait -PassThru -ArgumentList ($arguments + @('/l*v', "`"$Log`""))
    if ($p.ExitCode -ne 0) {
        Get-Content $Log | Select-String 'error|Return value 3' | Select-Object -First 20
        throw "msiexec $($arguments[0]) failed (exit code $($p.ExitCode))"
    }
}

function Test-OpenWith([string] $root) {
    [bool](Get-ItemProperty "$($root):\Software\Classes\.tzx\OpenWithProgids" -Name 'EightyOnePlus.File' -ErrorAction SilentlyContinue)
}

# Settings > Apps lists what Windows Installer records for the machine
# (S-1-5-18) and for each user (their SID); Get-Package sees it only in
# Windows PowerShell 5.1, not in PowerShell 7.
function Test-Apps {
    [bool](Get-ItemProperty 'HKLM:\Software\Microsoft\Windows\CurrentVersion\Installer\UserData\*\Products\*\InstallProperties' -ErrorAction SilentlyContinue |
           Where-Object DisplayName -eq 'EightyOne+')
}

function Test-Install([string] $title, [string[]] $properties, [string] $dir, [string] $menu,
                      [string] $desktop, [bool] $withDesktop, [string] $root) {
    "== $title"
    Invoke-Msi (@('/i', "`"$Msi`"", '/qn') + $properties)
    Expect 'program' (Test-Path "$dir\EightyOnePlus.exe")
    Expect 'ROMs' (Test-Path "$dir\ROMs\zx81.edition3.rom")
    Expect 'Start menu shortcut' (Test-Path "$menu\EightyOne+.lnk")
    Expect "desktop shortcut $(if ($withDesktop) { 'made' } else { 'not made' })" ((Test-Path "$desktop\EightyOne+.lnk") -eq $withDesktop)
    Expect '"Open with" for .tzx' (Test-OpenWith $root)
    Expect '.tzx not taken over' ((Get-ItemProperty "$($root):\Software\Classes\.tzx" -ErrorAction SilentlyContinue).'(default)' -ne 'EightyOnePlus.File')
    Expect 'in Settings > Apps' (Test-Apps)
    $p = Start-Process "$dir\EightyOnePlus.exe" -PassThru
    Start-Sleep 10
    Expect 'program still running after 10 s' (-not $p.HasExited)
    if (-not $p.HasExited) { Stop-Process -Id $p.Id -Force; $p.WaitForExit() }
    Invoke-Msi @('/x', "`"$Msi`"", '/qn')
    Expect 'uninstalled: folder gone' (-not (Test-Path $dir))
    Expect 'uninstalled: shortcuts gone' (-not (Test-Path "$menu\EightyOne+.lnk") -and -not (Test-Path "$desktop\EightyOne+.lnk"))
    Expect 'uninstalled: "Open with" gone' (-not (Test-OpenWith $root))
    Expect 'uninstalled: not in Settings > Apps' (-not (Test-Apps))
}

"MSI: $Msi"
$env:SDL_AUDIO_DRIVER = 'dummy'
$settingsBefore = Test-Path "$env:APPDATA\EightyOnePlus"
Test-Install 'For all users' @('ALLUSERS=1', 'INSTALLDESKTOPSHORTCUT=1') `
    "$env:ProgramFiles\EightyOne+" "$env:ProgramData\Microsoft\Windows\Start Menu\Programs" `
    "$env:PUBLIC\Desktop" $true 'HKLM'
Test-Install 'Just for me' @('MSIINSTALLPERUSER=1') `
    "$env:LOCALAPPDATA\Programs\EightyOne+" "$env:APPDATA\Microsoft\Windows\Start Menu\Programs" `
    ([Environment]::GetFolderPath('Desktop')) $false 'HKCU'
"== Settings"
Expect 'the user''s settings kept' ((Test-Path "$env:APPDATA\EightyOnePlus") -or -not $settingsBefore)
if ($script:Failed) { throw "$script:Failed check(s) failed" }
'All checks passed.'
