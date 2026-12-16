@echo off
setlocal EnableDelayedExpansion

set "TARGET=%~1"
if "%TARGET%"=="" set "TARGET=all"

if /I not "%TARGET%"=="game11" if /I not "%TARGET%"=="steam12" if /I not "%TARGET%"=="all" (
  echo Usage: build.bat [game11^|steam12^|all]
  exit /b 2
)

set "REPO_ROOT=%~dp0"
if "%REPO_ROOT:~-1%"=="\" set "REPO_ROOT=%REPO_ROOT:~0,-1%"

where cl >nul 2>nul
if errorlevel 1 (
  set "VCVARS="
  set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
  if exist "!VSWHERE!" (
    for /f "usebackq tokens=*" %%I in (`"!VSWHERE!" -latest -prerelease -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
      if exist "%%I\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=%%I\VC\Auxiliary\Build\vcvars64.bat"
    )
  )
  if "!VCVARS!"=="" (
    for %%P in (
      "C:\Program Files\Microsoft Visual Studio\18\Insiders\VC\Auxiliary\Build\vcvars64.bat"
      "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
      "C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat"
      "C:\Program Files\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat"
      "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
    ) do (
      if "!VCVARS!"=="" if exist %%~P set "VCVARS=%%~P"
    )
  )
  if "!VCVARS!"=="" (
    echo Could not locate vcvars64.bat. Run from an x64 Native Tools Command Prompt for VS, or install Visual Studio C++ Build Tools.
    exit /b 1
  )
  call "!VCVARS!" >nul
  if errorlevel 1 exit /b 1
)

if /I "%TARGET%"=="all" (
  call :build_one game11 || exit /b 1
  call :build_one steam12 || exit /b 1
  exit /b 0
)

call :build_one %TARGET%
exit /b %errorlevel%

:build_one
set "V=%~1"
set "SRC=%REPO_ROOT%\%V%"
set "IMGUI=%REPO_ROOT%\third_party\imgui"
set "OUT=%REPO_ROOT%\build\%V%"
if not exist "%OUT%" mkdir "%OUT%"
echo [Scratchpost] Building %V%...
cl /nologo /LD /MT /O2 /GS- /GR- /EHs-c- /std:c++17 /W3 ^
  /I"%REPO_ROOT%" /I"%IMGUI%" /Fo"%OUT%\\" ^
  "%SRC%\class_gimmicks.cpp" ^
  "%IMGUI%\imgui.cpp" ^
  "%IMGUI%\imgui_draw.cpp" ^
  "%IMGUI%\imgui_tables.cpp" ^
  "%IMGUI%\imgui_widgets.cpp" ^
  "%IMGUI%\backends\imgui_impl_win32.cpp" ^
  "%IMGUI%\backends\imgui_impl_opengl3.cpp" ^
  /link /SUBSYSTEM:WINDOWS ^
  kernel32.lib user32.lib gdi32.lib ole32.lib windowscodecs.lib uuid.lib opengl32.lib ^
  /OUT:"%OUT%\scratchpost.dll" /IMPLIB:"%OUT%\scratchpost.lib" /MAP:"%OUT%\scratchpost.map"
if errorlevel 1 exit /b 1
echo [Scratchpost] Built %OUT%\scratchpost.dll
exit /b 0
