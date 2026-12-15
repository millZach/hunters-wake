@echo off
setlocal
pushd "%~dp0" || exit /b 1
if exist "out\bin\HuntersWake.exe" (
  if "%~1"=="" (
    "out\bin\HuntersWake.exe" --setup
  ) else (
    "out\bin\HuntersWake.exe" --practice %*
  )
) else (
  if "%~1"=="" (
    call uw.cmd play --setup
  ) else (
    call uw.cmd play %*
  )
)
set "status=%errorlevel%"
if not "%status%"=="0" pause
popd
exit /b %status%
