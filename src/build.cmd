@echo off
setlocal
pushd "%~dp0"
if not exist build mkdir build
rc /nologo /fo build\LockbarButton.res LockbarButton.rc
if errorlevel 1 (
    popd
    exit /b 1
)
cl /nologo /std:c++20 /EHsc /W4 /O2 /MT /LD /DUNICODE /D_UNICODE /I sdk /Fo:build\ LockbarButton.cpp Overlay.cpp build\LockbarButton.res /link /OUT:build\plugin-lockbarbutton64.dll /IMPLIB:build\LockbarButton.lib user32.lib gdi32.lib ole32.lib windowscodecs.lib
set "build_status=%errorlevel%"
popd
exit /b %build_status%
