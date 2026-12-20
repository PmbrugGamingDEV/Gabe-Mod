@echo off
setlocal
rem Edit these two paths for your own installation.
set "SDK_BIN=C:\Program Files (x86)\Steam\steamapps\common\Source SDK Base 2013 Multiplayer\bin"
set "GAME=C:\GabeMod\game\mod_hl2mp"
if not exist "%SDK_BIN%\vbsp.exe" if exist "%SDK_BIN%\win64\vbsp.exe" set "SDK_BIN=%SDK_BIN%\win64"
if not exist "%GAME%\gameinfo.txt" goto :badpaths
if not exist "%SDK_BIN%\vbsp.exe" goto :badpaths
if not exist "%SDK_BIN%\vvis.exe" goto :badpaths
if not exist "%SDK_BIN%\vrad.exe" goto :badpaths
pushd "%~dp0"
"%SDK_BIN%\vbsp.exe" -game "%GAME%" "gabe_salvage_yard.vmf"
if errorlevel 1 goto :failed
"%SDK_BIN%\vvis.exe" -game "%GAME%" "gabe_salvage_yard.bsp"
if errorlevel 1 goto :failed
"%SDK_BIN%\vrad.exe" -game "%GAME%" "gabe_salvage_yard.bsp"
if errorlevel 1 goto :failed
copy /Y "gabe_salvage_yard.bsp" "%~dp0..\maps\gabe_salvage_yard.bsp"
if errorlevel 1 goto :failed
popd
echo Map compiled and copied. Restart Gabe-Mod to refresh your map list.
pause
exit /b 0
:failed
popd
echo Compile or copy failed. Check the tool output above.
pause
exit /b 1
:badpaths
echo Edit SDK_BIN and GAME at the top of this batch file first.
pause
exit /b 1
