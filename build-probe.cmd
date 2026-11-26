@echo off
call "%~dp0build.cmd" probe
exit /b %errorlevel%
