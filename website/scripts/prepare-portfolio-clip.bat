@echo off
if "%~1"=="" (
  echo Drag a local video file onto this .bat file to prepare a portfolio clip.
  pause
  exit /b 1
)
python "%~dp0prepare-portfolio-clip.py" "%~1"
echo.
pause
