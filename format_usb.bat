@echo off
setlocal EnableDelayedExpansion
net session >nul 2>&1
if %errorlevel% neq 0 (
    echo Demande des droits administrateur...
    powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
    exit /b
)
cd /d "%~dp0"

echo ==================================================
echo   DISQUES DETECTES  (choisis la CLE USB)
echo ==================================================
powershell -NoProfile -Command "Get-Disk | Select-Object Number,FriendlyName,@{n='GB';e={[math]::Round($_.Size/1GB,1)}},BusType,IsBoot,IsSystem | Format-Table -AutoSize"
echo.
echo [!] IsSystem=True = ton disque Windows. N'Y TOUCHE PAS.
echo.
set /p DISK=Numero du disque de la CLE USB :
echo.
echo ATTENTION : effacement TOTAL du disque !DISK!.
set /p OK=Tape "oui" pour confirmer :
if /i not "!OK!"=="oui" ( echo annule. & pause & exit /b )

(
echo select disk !DISK!
echo clean
echo create partition primary size=512
echo format fs=fat32 quick label=RR_EFI
echo assign letter=R
echo exit
) > "%TEMP%\rr_diskpart.txt"

diskpart /s "%TEMP%\rr_diskpart.txt"
echo.
echo === copie du pack EFI sur R: ===
xcopy "%~dp0usb_efi\*" "R:\" /E /H /Y
echo.
echo === contenu de la cle (doit montrer EFI\Boot\bootx64.efi + memory.efi) ===
dir /s /b R:\
echo.
echo Termine. Retire la cle, reboot, boot sur la cle.
pause
endlocal
