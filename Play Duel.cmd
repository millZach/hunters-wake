@echo off
setlocal
pushd "%~dp0" || exit /b 1
call uw.cmd play --duel %*
set "status=%errorlevel%"
if not "%status%"=="0" pause
popd
exit /b %status%
