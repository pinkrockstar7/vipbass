@echo off
REM Right-click this file and choose "Run as administrator".
cd /d "%~dp0"

echo === Configuring (first run downloads JUCE, this takes a few minutes) ===
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
if errorlevel 1 goto fail

echo === Building ===
cmake --build build --config Release --target VIPBass_VST3
if errorlevel 1 goto fail

echo === Installing to the VST3 folder ===
xcopy /E /I /Y "build\VIPBass_artefacts\Release\VST3\VIP Bass.vst3" "%CommonProgramFiles%\VST3\VIP Bass.vst3\"
if errorlevel 1 goto fail

echo.
echo DONE. Open FL Studio: Options ^> Manage plugins ^> Find installed plugins.
pause
exit /b 0

:fail
echo.
echo SOMETHING FAILED. Copy the error text above and send it to Claude.
pause
exit /b 1
