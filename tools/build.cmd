@echo off
rem Configures and builds MCMAutoTranslator.dll (Release). Run from anywhere.
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
set "CMAKE=%LOCALAPPDATA%\Microsoft\WinGet\Packages\Kitware.CMake_Microsoft.Winget.Source_8wekyb3d8bbwe\cmake-4.4.4-windows-x86_64\bin\cmake.exe"
if not exist "%CMAKE%" set "CMAKE=cmake"
rem The C++ sources and CommonLibSSE-NG record their file paths (__FILE__) in the DLL. Building through a
rem virtual drive keeps the author's own folders out of those strings: M:\ is the Mods folder.
if not exist M:\ for %%I in ("%~dp0..\..") do subst M: "%%~fI" || exit /b 1
cd /d "M:\MCMAutoTranslator-github\native" || exit /b 1
if not exist build\release\build.ninja (
  "%CMAKE%" --preset release -DCMAKE_MAKE_PROGRAM="%LOCALAPPDATA%\Microsoft\WinGet\Packages\Ninja-build.Ninja_Microsoft.Winget.Source_8wekyb3d8bbwe\ninja.exe" > build-configure.log 2>&1 || (type build-configure.log & exit /b 1)
)
rem Ninja misses header changes here (the compiler writes its include notes in Portuguese, which the
rem dependency scan does not match), so the mod's own objects are deleted and rebuilt each time.
if exist build\release\CMakeFiles\MCMAutoTranslator.dir for /r build\release\CMakeFiles\MCMAutoTranslator.dir %%F in (*.obj) do if /i not "%%~nxF"=="cmake_pch.cxx.obj" del /q "%%F"
if exist build\release\CMakeFiles\MCMAutoTranslator_WebUI.dir for /r build\release\CMakeFiles\MCMAutoTranslator_WebUI.dir %%F in (*.obj) do if /i not "%%~nxF"=="cmake_pch.cxx.obj" del /q "%%F"
"%CMAKE%" --build build\release > build.log 2>&1
set RC=%ERRORLEVEL%
findstr /C:"error" /C:"warning C" /C:"FAILED" build.log
echo build exit %RC%
exit /b %RC%
