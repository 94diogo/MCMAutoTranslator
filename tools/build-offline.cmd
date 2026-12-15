@echo off
rem Builds the offline test program (native\tests\offline).
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
set "CMAKE=%LOCALAPPDATA%\Microsoft\WinGet\Packages\Kitware.CMake_Microsoft.Winget.Source_8wekyb3d8bbwe\cmake-4.4.4-windows-x86_64\bin\cmake.exe"
if not exist "%CMAKE%" set "CMAKE=cmake"
if not defined VCPKG_ROOT set "VCPKG_ROOT=C:\vcpkg"
cd /d "%~dp0..\native\tests\offline" || exit /b 1
if not exist build\release\build.ninja (
  "%CMAKE%" --preset release -DCMAKE_MAKE_PROGRAM="%LOCALAPPDATA%\Microsoft\WinGet\Packages\Ninja-build.Ninja_Microsoft.Winget.Source_8wekyb3d8bbwe\ninja.exe" > build-configure.log 2>&1 || (type build-configure.log & exit /b 1)
)
"%CMAKE%" --build build\release > build.log 2>&1
set RC=%ERRORLEVEL%
findstr /C:"error" /C:"warning C" /C:"FAILED" build.log
echo build exit %RC%
exit /b %RC%
