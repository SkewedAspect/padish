@echo off
rem --------------------------------------------------------------------------------------------------------------------
rem padish Windows 7 guest setup
rem
rem Runs at logon in stages, because SP1 and the SHA-2 updates each need a reboot. The first stage copies the setup
rem disc to C:\padish so later stages don't depend on its drive letter. Output goes to C:\padish\setup.log.
rem --------------------------------------------------------------------------------------------------------------------

setlocal
set P=%SystemDrive%\padish
set RUNONCE=HKLM\Software\Microsoft\Windows\CurrentVersion\RunOnce
if "%1"=="copy" goto copy
if "%1"=="sp1" goto sp1
if "%1"=="sha2" goto sha2
if "%1"=="ssh" goto ssh
goto :eof

:copy
xcopy /e /i /y %2\padish %P% >nul
call %P%\setup.cmd sp1 >> %P%\setup.log 2>&1
goto :eof

:sp1
rem Trust Red Hat first, or Windows asks before installing the virtio serial driver.
certutil -addstore -f TrustedPublisher %P%\redhat.cer
pnputil -i -a %P%\drivers\vioserial\vioser.inf
msiexec /i %P%\qemu-ga-x64.msi /qn /l*v %P%\qemu-ga.log
for %%f in (%P%\updates\windows6.1-kb976932-*.exe) do %%f /unattend /nodialog /norestart
reg add %RUNONCE% /v padish /d "cmd /c %P%\setup.cmd sha2 >> %P%\setup.log 2>&1" /f
shutdown /r /t 5
goto :eof

:sha2
for %%f in (%P%\updates\windows6.1-kb4490628-*.msu) do wusa %%f /quiet /norestart
for %%f in (%P%\updates\windows6.1-kb4474419-*.msu) do wusa %%f /quiet /norestart
reg add %RUNONCE% /v padish /d "cmd /c %P%\setup.cmd ssh >> %P%\setup.log 2>&1" /f
shutdown /r /t 5
goto :eof

:ssh
xcopy /e /i /y %P%\openssh "%ProgramFiles%\OpenSSH" >nul
powershell -NoProfile -ExecutionPolicy Bypass -File "%ProgramFiles%\OpenSSH\install-sshd.ps1"
reg add HKLM\SOFTWARE\OpenSSH /v DefaultShell /d C:\Windows\System32\WindowsPowerShell\v1.0\powershell.exe /f
mkdir %ProgramData%\ssh 2>nul
copy /y %P%\authorized_keys %ProgramData%\ssh\administrators_authorized_keys
icacls %ProgramData%\ssh\administrators_authorized_keys /inheritance:r /grant Administrators:F /grant SYSTEM:F
netsh advfirewall firewall add rule name=sshd dir=in action=allow protocol=TCP localport=22
sc config sshd start= auto
net start sshd
echo done> %SystemDrive%\padish-setup.done
goto :eof

rem --------------------------------------------------------------------------------------------------------------------
