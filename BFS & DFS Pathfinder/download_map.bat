@echo off
REM ─────────────────────────────────────────────────────────────────────────
REM  download_map.bat  -  Downloads Connaught Place OSM road data
REM ─────────────────────────────────────────────────────────────────────────

if not exist data mkdir data

echo [Map Download] Fetching Connaught Place road network from Overpass API...
echo This may take 10-30 seconds depending on your internet connection.
echo.

REM Use PowerShell (built into Windows 10/11) to avoid curl encoding issues
powershell -NoProfile -Command ^
  "$q = Get-Content -Raw -Path 'data\query.ql';" ^
  "$url = 'https://overpass-api.de/api/interpreter';" ^
  "Invoke-WebRequest -Uri $url -Method POST -Body @{data=$q} -OutFile 'data\map.osm';" ^
  "Write-Host 'Done.'"

if errorlevel 1 (
    echo.
    echo [ERROR] Download failed. Check your internet connection.
    pause
    exit /b 1
)

for %%F in (data\map.osm) do (
    if %%~zF LSS 1000 (
        echo [WARNING] File too small - possibly an API error. Try again in a minute.
    ) else (
        echo [SUCCESS] Map saved to data\map.osm  ^(%%~zF bytes^)
        echo.
        echo Run the app now:  bin\DAA_Pathfinder.exe
    )
)

echo.
pause
