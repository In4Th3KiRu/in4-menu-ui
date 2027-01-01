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

echo [1/4] Compiling and running C++ protocol unit tests...
cl /nologo /std:c++17 /utf-8 /EHsc /W4 /O2 /MT ^
    /Isrc ^
    /DIN4_CATALOG_PATH=\"catalog/shop_v1.json\" ^
    /DIN4_ULT_CATALOG_PATH=\"catalog/ult_v1.json\" ^
    /DIN4_AW_CATALOG_PATH=\"catalog/aw_v1.json\" ^
    /DIN4_WM_CATALOG_PATH=\"catalog/wm_v1.json\" ^
    /DIN4_XP_CATALOG_PATH=\"catalog/xp_v1.json\" ^
    /DIN4_MAPS_CATALOG_PATH=\"catalog/maps_v1.json\" ^
    /DIN4_FARM_CATALOG_PATH=\"catalog/farm_v1.json\" ^
    /DIN4_UNIVERSAL_CFG_PATH=\"server/in4_universal_menu.cfg\" ^
    src\in4_net.cpp src\in4_cmd_guard.cpp src\in4_font.cpp src\in4_i18n.cpp src\in4_i18n_in4.cpp src\in4_showmenu.cpp src\in4_umenu.cpp src\catalog_loader.cpp src\in4_config.cpp tests\test_protocol.cpp ^
    /Fe:build-obj\in4_protocol_tests.exe /Fo:build-obj\
if errorlevel 1 goto :fail
build-obj\in4_protocol_tests.exe
if errorlevel 1 goto :fail

echo [2/4] Compiling In4Ui.dll (Win32 x86, Release, static CRT)...
cl /nologo /std:c++17 /utf-8 /EHsc /W3 /wd4828 /O2 /MT /LD ^
    /DNDEBUG /DWIN32 /DWIN32_LEAN_AND_MEAN /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS ^
    /Isrc /I"%IMGUI%" /I"%IMGUI%\backends" ^
    /I"%MH%\include" /I"%MH%\include\Interface" ^
    /I"%MH%\include\HLSDK\common" /I"%MH%\include\HLSDK\engine" ^
    /I"%MH%\include\HLSDK\cl_dll" /I"%MH%\include\HLSDK\public" ^
    /I"%MH%\include\HLSDK\pm_shared" ^
    src\in4_net.cpp src\in4_cmd_guard.cpp src\in4_font.cpp src\in4_i18n.cpp src\in4_i18n_in4.cpp src\in4_showmenu.cpp src\in4_umenu.cpp src\catalog_loader.cpp src\in4_config.cpp src\in4_input.cpp ^
    src\shd_blur.cpp src\shd_theme.cpp src\ui_home.cpp src\ui_buy.cpp src\ui_ult.cpp src\ui_aw.cpp src\ui_wm.cpp src\ui_xp.cpp src\ui_tools.cpp src\ui_maps.cpp src\ui_farm.cpp src\ui_universal.cpp src\ui_showmenu.cpp src\plugin_main.cpp ^
    "%MH%\include\HLSDK\common\interface.cpp" ^
    "%IMGUI%\imgui.cpp" "%IMGUI%\imgui_draw.cpp" "%IMGUI%\imgui_tables.cpp" "%IMGUI%\imgui_widgets.cpp" ^
    "%IMGUI%\backends\imgui_impl_win32.cpp" "%IMGUI%\backends\imgui_impl_opengl3.cpp" ^
    /Fe:dist\In4Ui.dll /Fo:build-obj\ ^
    /link opengl32.lib user32.lib gdi32.lib
if errorlevel 1 goto :fail

echo [3/4] Cleaning link artifacts and verifying CreateInterface export...
del /Q dist\In4Ui.exp dist\In4Ui.lib 2>nul
dumpbin /exports dist\In4Ui.dll | findstr /C:"CreateInterface" >nul
if errorlevel 1 (
    echo [ERROR] CreateInterface export missing!
    goto :fail
)

echo [4/4] Copying catalogs to dist\...
copy /Y catalog\shop_v1.json dist\shop_v1.json >nul
copy /Y catalog\ult_v1.json dist\ult_v1.json >nul
copy /Y catalog\aw_v1.json dist\aw_v1.json >nul
copy /Y catalog\wm_v1.json dist\wm_v1.json >nul
copy /Y catalog\xp_v1.json dist\xp_v1.json >nul
copy /Y catalog\maps_v1.json dist\maps_v1.json >nul
copy /Y catalog\farm_v1.json dist\farm_v1.json >nul

echo.
echo === SUCCESS! Output files in dist\ ===
dir /B dist
exit /b 0

:fail
echo.
echo === BUILD FAILED ===
exit /b 1
