@echo off
setlocal
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars32.bat" >nul 2>&1
if errorlevel 1 (
    echo Failed to initialize MSVC x86 environment.
    exit /b 1
)

if not exist "build" mkdir "build"
if not exist "release\RE4R_HUD\icons" mkdir "release\RE4R_HUD\icons"

cl /nologo /O2 /MT /EHsc /W3 /DWIN32_LEAN_AND_MEAN /DNOMINMAX /LD ^
   src\DllMain.cpp src\Config.cpp src\IconManager.cpp src\Renderer.cpp src\Hooks.cpp ^
   /Fo"build\\" /Fe"release\RE4R_HUD.asi" ^
   /link user32.lib gdi32.lib gdiplus.lib d3d9.lib

if errorlevel 1 (
    echo BUILD FAILED!
    exit /b 1
)

del /q "release\RE4R_HUD.exp" "release\RE4R_HUD.lib" 2>nul
echo BUILD SUCCEEDED: release\RE4R_HUD.asi
