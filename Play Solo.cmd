@echo off
setlocal
pushd "%~dp0" || exit /b 1
if exist "out\bin\HuntersWake.exe" (
  "out\bin\HuntersWake.exe" --practice %*
) else (
  call uw.cmd play %*
)
set "status=%errorlevel%"
if not "%status%"=="0" pause
popd
exit /b %status%
