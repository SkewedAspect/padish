#-----------------------------------------------------------------------------------------------------------------------
# padish VM setup
#
# Runs once at the first logon of a new Windows guest, from the generated setup disc.
#-----------------------------------------------------------------------------------------------------------------------

$ErrorActionPreference = 'Continue'
$disc = Split-Path -Parent $MyInvocation.MyCommand.Path

powercfg -H OFF
powercfg -change -standby-timeout-ac 0
powercfg -change -monitor-timeout-ac 0

# Network, display and storage drivers, the SPICE agent and the QEMU guest agent.
$tools = Get-ChildItem "$disc\utm-guest-tools-*.exe" | Select-Object -First 1
Start-Process -Wait -FilePath $tools.FullName -ArgumentList '/S'

# OpenSSH Server comes from Windows Update, so wait for the network the guest tools' driver brings up.
$deadline = (Get-Date).AddMinutes(15)
while(-not (Test-Connection -Quiet -Count 1 1.1.1.1) -and (Get-Date) -lt $deadline) { Start-Sleep 5 }

if(-not (Get-Service sshd -ErrorAction SilentlyContinue))
{
    Add-WindowsCapability -Online -Name OpenSSH.Server~~~~0.0.1.0
}
Set-Service sshd -StartupType Automatic
New-ItemProperty -Path 'HKLM:\SOFTWARE\OpenSSH' -Name DefaultShell -PropertyType String -Force `
    -Value 'C:\Windows\System32\WindowsPowerShell\v1.0\powershell.exe'

# Members of Administrators only read this file, never ~\.ssh\authorized_keys.
Copy-Item "$disc\authorized_keys" 'C:\ProgramData\ssh\administrators_authorized_keys' -Force
icacls 'C:\ProgramData\ssh\administrators_authorized_keys' /inheritance:r /grant 'Administrators:F' /grant 'SYSTEM:F'
New-NetFirewallRule -Name sshd -DisplayName 'OpenSSH Server' -Enabled True -Direction Inbound -Protocol TCP `
    -LocalPort 22 -Action Allow -ErrorAction SilentlyContinue
Start-Service sshd

'done' | Out-File C:\padish-setup.done

#-----------------------------------------------------------------------------------------------------------------------
