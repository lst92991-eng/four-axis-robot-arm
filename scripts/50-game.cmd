@echo off
setlocal
set PYTHONDONTWRITEBYTECODE=1
rem 使用现场安装表进入终端对局，故障停车退出。
call "%~dp0_run.cmd" game %*
exit /b %errorlevel%
