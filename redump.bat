@echo off
setlocal
cd /d "%~dp0"

echo ======================================================
echo   ROB RUN  -  re-dump des offsets (apres une MAJ)
echo ======================================================
echo.
echo Ce script relance Il2CppDumper sur la build actuelle du jeu.
echo Il ecrase dumpout\ avec le nouveau dump (dump.cs, il2cpp.h...).
echo.

set /p ROOT=Dossier racine du jeu (celui avec le .exe et GameAssembly.dll): 

if not exist "%ROOT%\GameAssembly.dll" (
    echo [!] GameAssembly.dll introuvable dans "%ROOT%"
    goto end
)

set "META="
for /d %%D in ("%ROOT%\*_Data") do (
    if exist "%%D\il2cpp_data\Metadata\global-metadata.dat" set "META=%%D\il2cpp_data\Metadata\global-metadata.dat"
)

if not defined META (
    echo [!] global-metadata.dat introuvable.
    echo     Cherche dans  *_Data\il2cpp_data\Metadata\global-metadata.dat
    goto end
)

echo.
echo  GameAssembly.dll    : "%ROOT%\GameAssembly.dll"
echo  global-metadata.dat : "%META%"
echo.
echo  Lancement d'Il2CppDumper...
echo.

il2cppdumper\Il2CppDumper.exe "%ROOT%\GameAssembly.dll" "%META%" dumpout

echo.
echo  Termine. Regarde dumpout\dump.cs :
echo    - "class UnityEntry"      -> champ _game  (UnityEntry._game)
echo    - "class Game"            -> champ GameModel
echo    - "class GameModel"       -> _battleModel
echo    - "class BattleModel"     -> BattleEntitiesModel / BattleCameraModel / PlayerRotationInput / AimTargetModel
echo    - "class BattleCharacterModel" -> Id / Transform / ReplicatedTransform / IsDead / CrouchModel
echo  Puis reporte ces offsets dans les #define en haut de imgui_overlay\main.cpp.
echo.

:end
pause
endlocal
