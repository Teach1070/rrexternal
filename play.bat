@echo off
setlocal
net session >nul 2>&1
if %errorlevel% neq 0 (
    echo Demande des droits administrateur...
    powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
    exit /b
)
cd /d "%~dp0"

echo ============================================
echo   ROB RUN  -  ESP launcher
echo ============================================
echo.

rem 1. launch the game if it isn't running
tasklist /fi "imagename eq ROB RUN.exe" 2>nul | find /i "ROB RUN.exe" >nul
if errorlevel 1 (
    echo [1/2] lancement de ROB RUN via Steam...
    start "" "steam://rungameid/4262460"
) else (
    echo [1/2] ROB RUN deja lance.
)

rem 2. launch the ESP overlay (it re-finds the game on its own)
echo [2/2] lancement de l'ESP...
start "" "%~dp0rr_esp.exe"

echo.
echo Fait. INSERT = menu / click-through.
echo [!] Si le menu affiche "EFI driver: NO" -^> tu n'as pas boote sur la cle EFI.
echo     (redemarre, boot sur la cle, le shell charge memory.efi, puis relance ce fichier)
echo.
timeout /t 6 >nul
endlocal
