@echo off
setlocal EnableExtensions
cd /d "%~dp0"
set "ROOT=%CD%"
if not defined PD_BUILD_DIR set "PD_BUILD_DIR=%ROOT%\build"
if not exist "%PD_BUILD_DIR%" mkdir "%PD_BUILD_DIR%" || exit /b 1
set "TEMP=%PD_BUILD_DIR%"
set "TMP=%PD_BUILD_DIR%"
if /i "%VSCMD_ARG_TGT_ARCH%"=="x64" goto ready
if defined VCVARS goto setup
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto setup
for /f "usebackq delims=" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VCVARS=%%I\VC\Auxiliary\Build\vcvars64.bat"
:setup
if not exist "%VCVARS%" (
  echo Use an x64 Native Tools Command Prompt or set VCVARS to vcvars64.bat.
  exit /b 2
)
call "%VCVARS%" >nul || exit /b 3
:ready
cd /d "%PD_BUILD_DIR%" || exit /b 1
set "SDK=%ROOT%\vendor\sdk\vicehook"
set "CXXFLAGS=/nologo /std:c++20 /utf-8 /EHsc /O2 /W4 /WX /MT /permissive- /Zc:__cplusplus /guard:cf /D_CRT_SECURE_NO_WARNINGS"
lib /nologo /machine:x64 /def:"%SDK%\ViceHook.def" /out:ViceHook.lib || exit /b 4
rc /nologo /i "%ROOT%\vendor\licenses" /fo credits.res "%ROOT%\src\credits.rc" || exit /b 5
cl %CXXFLAGS% /I"%ROOT%\vendor\include" /I"%SDK%\inc" /LD "%ROOT%\src\addon.cpp" /Fe:PartnerDrive.asi /link /NOLOGO /guard:cf /Brepro /DYNAMICBASE /NXCOMPAT /INCREMENTAL:NO ViceHook.lib credits.res || exit /b 5
echo Built "%CD%\PartnerDrive.asi"
if /i not "%1"=="test" exit /b 0
if not exist "harness" mkdir "harness" || exit /b 6
cd harness || exit /b 6
cl %CXXFLAGS% /I"%SDK%\inc" /I"%ROOT%\src" /LD "%ROOT%\tests\mock.cpp" /Fe:ViceHook.dll /link /IMPLIB:Mock.lib /NOLOGO /guard:cf /Brepro /INCREMENTAL:NO || exit /b 7
cl %CXXFLAGS% /I"%SDK%\inc" /I"%ROOT%\src" /I"%ROOT%\vendor\include" "%ROOT%\tests\offline.cpp" /Fe:offline.exe /link /NOLOGO /guard:cf /Brepro /INCREMENTAL:NO Mock.lib || exit /b 7
offline.exe || exit /b 8
