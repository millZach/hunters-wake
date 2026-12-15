@echo off
setlocal
pushd "%~dp0" || exit /b 1
if "%~1"=="" (
  if exist "out\bin\HuntersWake.exe" (
    "out\bin\HuntersWake.exe" --duel-setup
  ) else (
    call uw.cmd play --setup --duel
  )
) else (
  call uw.cmd play --duel %*
)
set "status=%errorlevel%"
if not "%status%"=="0" pause
popd
exit /b %status%
