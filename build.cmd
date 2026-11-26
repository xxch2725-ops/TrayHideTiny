@echo off
setlocal
pushd "%~dp0"
call tools\msvc-env.cmd
if errorlevel 1 goto failed
if not exist build mkdir build
if not exist dist mkdir dist
if /i "%~1"=="ui-test" goto ui_test
if /i "%~1"=="probe" goto probe
if not "%~1"=="" if /i not "%~1"=="release" goto usage
cl /nologo /W4 /WX /O1 /Os /GS- /Zl /utf-8 /c src\trayhide.c /Fo:build\trayhide.obj
if errorlevel 1 goto failed
link /nologo build\trayhide.obj /OUT:dist\TrayHide.exe /SUBSYSTEM:WINDOWS /ENTRY:entry /NODEFAULTLIB /DYNAMICBASE /HIGHENTROPYVA /NXCOMPAT /OPT:REF /OPT:ICF /MANIFEST:EMBED /MANIFESTINPUT:src\trayhide.manifest kernel32.lib user32.lib gdi32.lib advapi32.lib
if errorlevel 1 goto failed
echo Built dist\TrayHide.exe
goto success
:ui_test
cl /nologo /W4 /WX /O1 /Os /GS- /Zl /utf-8 /DTRAYHIDE_UI_TEST /c src\trayhide.c /Fo:build\ui-test.obj
if errorlevel 1 goto failed
link /nologo build\ui-test.obj /OUT:build\TrayHideTest.exe /SUBSYSTEM:WINDOWS /ENTRY:entry /NODEFAULTLIB /DYNAMICBASE /HIGHENTROPYVA /NXCOMPAT /OPT:REF /OPT:ICF /MANIFEST:EMBED /MANIFESTINPUT:src\trayhide.manifest kernel32.lib user32.lib gdi32.lib advapi32.lib
if errorlevel 1 goto failed
echo Built build\TrayHideTest.exe
goto success
:probe
cl /nologo /W4 /WX /O1 /utf-8 src\probe.c /Fe:build\probe.exe /Fo:build\probe.obj /link user32.lib gdi32.lib
if errorlevel 1 goto failed
echo Built build\probe.exe
goto success
:usage
echo Usage: build.cmd [release^|ui-test^|probe]
:failed
popd
exit /b 1
:success
popd
exit /b 0
