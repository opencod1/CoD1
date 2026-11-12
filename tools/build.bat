@echo off
rem One-command byte-identical build: python -I tools\build.py (see it for the options).
rem Usage:  tools\build.bat [--vc7 DIR] [--original DIR] [--jobs N] [--keep] [--fetch-toolchain ...]
setlocal
python -I "%~dp0build.py" %*
exit /b %errorlevel%
