@echo off
rem --------------------------------------------------------------------------------------------------------------------
rem padish XP guest setup
rem
rem Runs once at the first logon, from C:\padish.
rem --------------------------------------------------------------------------------------------------------------------

msiexec /i %SystemDrive%\padish\qemu-ga-x86.msi /qn /l*v %SystemDrive%\padish\qemu-ga.log
echo done> %SystemDrive%\padish-setup.done

rem --------------------------------------------------------------------------------------------------------------------
