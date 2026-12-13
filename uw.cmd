@echo off
setlocal
where.exe python >nul 2>nul
if errorlevel 1 (
  py -3 "%~dp0tools\uw.py" %*
) else (
  python "%~dp0tools\uw.py" %*
)
exit /b %errorlevel%
