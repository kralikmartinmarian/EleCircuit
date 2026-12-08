@echo off
rem EleCircuit - zostavenie pomocou Visual Studio (MSVC)
setlocal
set "VSDIR="
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" (
  for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -property installationPath`) do set "VSDIR=%%i"
)
if not defined VSDIR (
  for %%v in (18 2022 2019) do for %%e in (Community Professional Enterprise BuildTools) do (
    if exist "%ProgramFiles%\Microsoft Visual Studio\%%v\%%e\VC\Auxiliary\Build\vcvars64.bat" set "VSDIR=%ProgramFiles%\Microsoft Visual Studio\%%v\%%e"
  )
)
if not defined VSDIR (
  echo Visual Studio s C++ nebolo najdene.
  exit /b 1
)
call "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul
cd /d "%~dp0"
if not exist build mkdir build
set "RES="
if exist res\app.rc (
  rc /nologo /fo build\app.res res\app.rc || exit /b 1
  set "RES=build\app.res"
)
cl /nologo /std:c++20 /O2 /MT /EHsc /utf-8 /W3 /MP /DUNICODE /D_UNICODE /Fobuild\ /Fdbuild\ /Febuild\EleCircuit.exe src\*.cpp %RES% /link /SUBSYSTEM:WINDOWS /MANIFEST:EMBED
if errorlevel 1 exit /b 1
echo.
if not exist dist mkdir dist
copy /y build\EleCircuit.exe dist\EleCircuit.exe >nul
echo Hotovo: build\EleCircuit.exe  (prenosna kopia: dist\EleCircuit.exe)
