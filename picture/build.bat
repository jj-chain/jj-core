@echo off
rem The picture as a program of its own: build.bat [out.exe] [check]
rem "check": with the trial options; never for users
cd /d "%~dp0"
rem The C++ tools: those of this prompt if the 64-bit ones are set up already, otherwise those of the newest Visual Studio that has them
set VS=
if /i not "%VSCMD_ARG_TGT_ARCH%"=="x64" if exist "%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set VS=%%i
if defined VS call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul
where /q cl.exe && where /q rc.exe || (echo No C++ tools found: install Visual Studio or its Build Tools with "Desktop development with C++". 1>&2 & exit /b 1)
if "%~1"=="" (set OUT=jj.exe) else (set OUT=%~1)
set CHECK=
if "%~2"=="check" set CHECK=/DJJ_DENETIM
rc /nologo /fo "%TEMP%\jj-picture.res" jj.rc || exit /b 1
cl /nologo /std:c++17 /O2 /MT /EHsc /utf-8 /W3 /GS /sdl /guard:cf /D_CRT_SECURE_NO_WARNINGS %CHECK% jj.cpp "%TEMP%\jj-picture.res" /Fo"%TEMP%\jj-picture.obj" /Fe"%OUT%" /link /SUBSYSTEM:WINDOWS /DELAYLOAD:advapi32.dll delayimp.lib /DEPENDENTLOADFLAG:0x800 /guard:cf /DYNAMICBASE /HIGHENTROPYVA /NXCOMPAT user32.lib gdi32.lib gdiplus.lib shlwapi.lib shell32.lib winhttp.lib ole32.lib comdlg32.lib uxtheme.lib advapi32.lib || exit /b 1
del "%TEMP%\jj-picture.obj" "%TEMP%\jj-picture.res" >nul 2>&1
echo done: %OUT%
