@echo off
setlocal
cd /d "%~dp0.."
python tools\alpha.py launch guest
set "rc=%errorlevel%"
if not "%rc%"=="0" echo CST failed with code %rc%
pause
exit /b %rc%
