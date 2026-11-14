@echo off
cd /d "%~dp0"
py -3 gif_to_png_gui.py || python gif_to_png_gui.py
if errorlevel 1 (
  echo.
  echo Could not start. Install Python from python.org, then run:  pip install pillow tkinterdnd2
  pause
)
