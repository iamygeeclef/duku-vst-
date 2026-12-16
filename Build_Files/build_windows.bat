@echo off
rem Needs Visual Studio 2022 Community ("Desktop development with C++"), CMake, Git and internet.
cd /d "%~dp0\.."
cmake -S Build_Files -B build -A x64 || goto :fail
cmake --build build --config Release --parallel || goto :fail
echo.
echo SUCCESS. Your plugin is in build\DukuVST_artefacts\Release\VST3
pause
exit /b 0
:fail
echo.
echo BUILD FAILED. Copy the error text above and send it to Claude.
pause
exit /b 1
