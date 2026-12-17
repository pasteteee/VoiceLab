@echo off
setlocal
cd /d "%~dp0"
rem Official Praat 6.1.38 for Windows x64 (the Praat version the analysis was validated with).
set "PRAAT_VERSION=6.1.38"
set "PRAAT_URL=https://github.com/praat/praat/releases/download/v6.1.38/praat6138_win64.zip"
set "PRAAT_SHA256=FE254F5783512133009ECC9AFFA3A99BBC7802F0ADD272B516CE26C9A2E19B0A"
set "PRAAT_DIR=%~dp0tools\praat"
if exist "%PRAAT_DIR%\Praat.exe" goto check
if not exist "%PRAAT_DIR%" mkdir "%PRAAT_DIR%"
echo Downloading Praat %PRAAT_VERSION% from github.com/praat/praat ...
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
  "$ErrorActionPreference='Stop'; $ProgressPreference='SilentlyContinue';" ^
  "[Net.ServicePointManager]::SecurityProtocol=[Net.SecurityProtocolType]::Tls12;" ^
  "$zip=Join-Path $env:TEMP 'praat6138_win64.zip';" ^
  "Invoke-WebRequest -UseBasicParsing -Uri $env:PRAAT_URL -OutFile $zip;" ^
  "if ((Get-FileHash $zip -Algorithm SHA256).Hash -ne $env:PRAAT_SHA256) { Remove-Item $zip; throw 'Praat archive checksum mismatch' };" ^
  "Expand-Archive -Path $zip -DestinationPath $env:PRAAT_DIR -Force; Remove-Item $zip"
if errorlevel 1 (
    echo Download failed. Download %PRAAT_URL% manually and put Praat.exe into tools\praat\
    exit /b 1
)
:check
if not exist "%PRAAT_DIR%\Praat.exe" (
    echo tools\praat\Praat.exe not found
    exit /b 1
)
rem Console mode: prints the version without opening a window.
"%PRAAT_DIR%\Praat.exe" --version
exit /b %errorlevel%
