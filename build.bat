@echo off
setlocal
cd /d "%~dp0"

set "VCVARS=C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars32.bat"
if not exist "%VCVARS%" (
    echo [ERROR] vcvars32.bat not found at "%VCVARS%"
    pause
    exit /b 1
)

call "%VCVARS%"
if errorlevel 1 exit /b 1

if not exist dist mkdir dist
if not exist build-obj mkdir build-obj

set "IMGUI=third_party\imgui"
set "MH=third_party\metahooksv\MetaHook"

echo [1/3] Compiling and running C++ protocol unit tests...
cl /nologo /std:c++17 /utf-8 /EHsc /W4 /O2 /MT ^
    /Isrc ^
    /DIN4_CATALOG_PATH=\"catalog/shop_v1.json\" ^
    src\in4_net.cpp src\catalog_loader.cpp tests\test_protocol.cpp ^
    /Fe:build-obj\in4_protocol_tests.exe /Fo:build-obj\
if errorlevel 1 goto :fail
build-obj\in4_protocol_tests.exe
if errorlevel 1 goto :fail

echo [2/3] Compiling In4Ui.dll (Win32 x86, Release, static CRT)...
cl /nologo /std:c++17 /utf-8 /EHsc /W3 /wd4828 /O2 /MT /LD ^
    /DWIN32 /DWIN32_LEAN_AND_MEAN /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS ^
    /Isrc /I"%IMGUI%" /I"%IMGUI%\backends" ^
    /I"%MH%\include" /I"%MH%\include\Interface" ^
    /I"%MH%\include\HLSDK\common" /I"%MH%\include\HLSDK\engine" ^
    /I"%MH%\include\HLSDK\cl_dll" /I"%MH%\include\HLSDK\public" ^
    /I"%MH%\include\HLSDK\pm_shared" ^
    src\in4_net.cpp src\catalog_loader.cpp src\in4_input.cpp src\shd_blur.cpp src\ui_buy.cpp src\plugin_main.cpp ^
    "%MH%\include\HLSDK\common\interface.cpp" ^
    "%IMGUI%\imgui.cpp" "%IMGUI%\imgui_draw.cpp" "%IMGUI%\imgui_tables.cpp" "%IMGUI%\imgui_widgets.cpp" ^
    "%IMGUI%\backends\imgui_impl_win32.cpp" "%IMGUI%\backends\imgui_impl_opengl3.cpp" ^
    /Fe:dist\In4Ui.dll /Fo:build-obj\ ^
    /link opengl32.lib user32.lib gdi32.lib
if errorlevel 1 goto :fail

echo [3/3] Copying shop_v1.json to dist\...
copy /Y catalog\shop_v1.json dist\shop_v1.json >nul

echo.
echo === SUCCESS! Output files in dist\ ===
dir /B dist
exit /b 0

:fail
echo.
echo === BUILD FAILED ===
exit /b 1
