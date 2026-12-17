@echo off
setlocal
cd /d "%~dp0"
if not defined VSCMD_VER call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 exit /b 1
if not exist bin mkdir bin
if not exist tools\praat\Praat.exe call setup_praat.cmd
if errorlevel 1 exit /b 1
rc /nologo /fo bin\app.res src\app.rc
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /utf-8 /O2 /W4 /MT src\main.cpp src\analysis.cpp src\praat.cpp bin\app.res /Fe:bin\VoiceLab.exe /Fo:bin\ /link /SUBSYSTEM:WINDOWS
if errorlevel 1 exit /b 1
call tests\run.cmd
exit /b %errorlevel%
