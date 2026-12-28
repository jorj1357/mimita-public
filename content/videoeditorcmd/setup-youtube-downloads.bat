@echo off
cd /d "%~dp0"
if not exist ".yt-venv\Scripts\python.exe" (
  python -m venv .yt-venv
  if errorlevel 1 exit /b 1
)
".yt-venv\Scripts\python.exe" -m pip install -r requirements-youtube-downloads.txt
if errorlevel 1 exit /b 1
echo Ready. Run python youtube_downloads.py to paste links.
