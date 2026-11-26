@echo off
setlocal
call "D:\vs code\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
cd /d "%~dp0"
echo === rr_esp.exe (EFI ESP overlay) ===
cl /nologo /EHsc /std:c++17 /O2 /MD /utf-8 ^
  client\efi_mem.cpp imgui_overlay\main.cpp ^
  imgui_overlay\imgui\imgui.cpp imgui_overlay\imgui\imgui_demo.cpp imgui_overlay\imgui\imgui_draw.cpp imgui_overlay\imgui\imgui_tables.cpp imgui_overlay\imgui\imgui_widgets.cpp ^
  imgui_overlay\imgui\backends\imgui_impl_dx9.cpp imgui_overlay\imgui\backends\imgui_impl_win32.cpp ^
  /I imgui_overlay /I imgui_overlay\imgui /I imgui_overlay\imgui\backends ^
  /Fe:rr_esp.exe ^
  /link d3d9.lib d3dcompiler.lib dxguid.lib user32.lib gdi32.lib psapi.lib dwmapi.lib
if errorlevel 1 ( echo [!] rr_esp build failed & exit /b 1 )
echo [+] built rr_esp.exe
endlocal
