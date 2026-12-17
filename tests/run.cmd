@echo off
setlocal
cd /d "%~dp0.."
if not defined VSCMD_VER call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 exit /b 1
if not exist bin mkdir bin
cl /nologo /std:c++17 /EHsc /utf-8 /O2 /W4 /MT tests\coach_tests.cpp /Fe:bin\coach_tests.exe /Fo:bin\
if errorlevel 1 exit /b 1
bin\coach_tests.exe
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /utf-8 /O2 /W4 /MT tests\analysis_tests.cpp src\analysis.cpp /Fe:bin\analysis_tests.exe /Fo:bin\
if errorlevel 1 exit /b 1
bin\analysis_tests.exe
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /utf-8 /O2 /W4 /MT tests\praat_tests.cpp src\praat.cpp /Fe:bin\praat_tests.exe /Fo:bin\
if errorlevel 1 exit /b 1
bin\praat_tests.exe
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /utf-8 /O2 /W4 /MT tests\praat_engine_tests.cpp src\praat.cpp /Fe:bin\praat_engine_tests.exe /Fo:bin\
if errorlevel 1 exit /b 1
bin\praat_engine_tests.exe
if errorlevel 1 exit /b 1
tools\praat\Praat.exe --run --no-pref-files --utf8 tests\praat_reference_tests.praat
exit /b %errorlevel%
