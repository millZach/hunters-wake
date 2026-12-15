@echo off
setlocal
pushd "%~dp0" || exit /b 1
if not exist "out\bin\HuntersWake.exe" (
  call uw.cmd build
  if errorlevel 1 goto failed
)
"out\bin\HuntersWake.exe" --island --motion --view waterfall --view gorge --view plunge --view riffle --view cascade --fps 60 --frames 1800 --width 1600 --height 900 --silent %*
if errorlevel 1 goto failed
popd
exit /b 0
:failed
pause
popd
exit /b 1
