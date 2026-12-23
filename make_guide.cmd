@echo off
rem Windows: builds the renderer once, then makes guide.mp4 and one still per shot.
rem Usage: make_guide.cmd examples\perfume.shots
setlocal enabledelayedexpansion
cd /d "%~dp0"
set FILM=%~1
if "%FILM%"=="" set FILM=examples\starter.shots
set NAME=%~n1
if "%NAME%"=="" set NAME=starter
set OUT=out\%NAME%
where ffmpeg >nul 2>nul || (echo FFmpeg is missing. Ask Claude: "Help me install FFmpeg". & exit /b 1)
if not exist bin\motionguide.exe (
  mkdir bin 2>nul
  echo Building the renderer...
  where g++ >nul 2>nul && (g++ -O2 -std=c++17 -pthread src\motionguide.cpp -o bin\motionguide.exe) || (cl /nologo /O2 /std:c++17 /EHsc src\motionguide.cpp /Fe:bin\motionguide.exe /Fo:bin\)
)
if not exist bin\motionguide.exe (echo No C++ compiler found. Ask Claude: "Help me install a C++ compiler on Windows". & exit /b 1)
mkdir "%OUT%\stills" 2>nul
bin\motionguide.exe "%FILM%" --plan > "%OUT%\plan.txt"
type "%OUT%\plan.txt"
for /f "tokens=1-7" %%a in ('findstr /b "total:" "%OUT%\plan.txt"') do (set FPS=%%f& set SIZE=%%g)
bin\motionguide.exe "%FILM%" | ffmpeg -loglevel error -y -f rawvideo -pix_fmt rgb24 -s !SIZE! -r !FPS! -i - -c:v libx264 -pix_fmt yuv420p -crf 16 "%OUT%\guide.mp4"
for /f "skip=1 tokens=1,5" %%a in ('findstr /v /b "total:" "%OUT%\plan.txt"') do (
  ffmpeg -loglevel error -y -ss %%b -i "%OUT%\guide.mp4" -frames:v 1 "%OUT%\stills\%%a.png"
)
echo Done: %OUT%\guide.mp4, plan.txt and one still per shot in %OUT%\stills\
