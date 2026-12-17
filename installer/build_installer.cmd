@echo off
rem Builds dist\VoiceLabSetup.exe: app + Praat + script, LZMS-compressed, per-user install.
setlocal
cd /d "%~dp0.."
if not defined VSCMD_VER call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if not exist tools\praat\Praat.exe call setup_praat.cmd
if errorlevel 1 exit /b 1
if not exist installer\voicelab.ico python installer\make_icon.py
if not exist obj\setup mkdir obj\setup
if not exist dist mkdir dist
set CL_FLAGS=/nologo /std:c++17 /EHsc /utf-8 /O2 /W4 /MT /Foobj\setup\

echo [1/5] Voice Lab
rc /nologo /fo obj\setup\app.res src\app.rc || exit /b 1
cl %CL_FLAGS% src\main.cpp src\analysis.cpp src\praat.cpp obj\setup\app.res /Fe:bin\VoiceLab.exe /link /SUBSYSTEM:WINDOWS >nul || exit /b 1

echo [2/5] Uninstall.exe
rc /nologo /fo obj\setup\uninstall.res installer\uninstall.rc || exit /b 1
cl %CL_FLAGS% installer\setup.cpp obj\setup\uninstall.res /Fe:obj\setup\Uninstall.exe /link /SUBSYSTEM:WINDOWS >nul || exit /b 1

echo [3/5] packer
cl %CL_FLAGS% installer\pack.cpp /Fe:obj\setup\pack.exe >nul || exit /b 1
if not exist obj\setup\stage\tools\praat mkdir obj\setup\stage\tools\praat
if not exist obj\setup\stage\scripts mkdir obj\setup\stage\scripts
copy /y bin\VoiceLab.exe obj\setup\stage\ >nul
copy /y obj\setup\Uninstall.exe obj\setup\stage\ >nul
copy /y scripts\praat_metrics.praat obj\setup\stage\scripts\ >nul
copy /y tools\praat\Praat.exe obj\setup\stage\tools\praat\ >nul

echo [4/5] payload (LZMS)
obj\setup\pack.exe installer\payload.bin obj\setup\stage VoiceLab.exe Uninstall.exe scripts\praat_metrics.praat tools\praat\Praat.exe || exit /b 1

echo [5/5] VoiceLabSetup.exe
rc /nologo /fo obj\setup\setup.res installer\setup.rc || exit /b 1
cl %CL_FLAGS% installer\setup.cpp obj\setup\setup.res /Fe:dist\VoiceLabSetup.exe /link /SUBSYSTEM:WINDOWS >nul || exit /b 1
del installer\payload.bin
for %%F in (dist\VoiceLabSetup.exe) do echo Done: %%~fF  (%%~zF bytes)
