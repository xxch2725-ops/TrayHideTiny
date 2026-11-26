@echo off
call "%~dp0build.cmd" ui-test
exit /b %errorlevel%
