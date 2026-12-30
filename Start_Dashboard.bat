@echo off
cd /d "%~dp0"
py -3 -c "import serial" >nul 2>nul
if not errorlevel 1 (
  start "" pyw -3 dashboard.py
  exit /b
)
python -c "import serial" >nul 2>nul
if not errorlevel 1 (
  python dashboard.py
  exit /b
)
echo Python 3 with pyserial was not found.
echo Install Python 3 from python.org, then run:  pip install pyserial
pause
