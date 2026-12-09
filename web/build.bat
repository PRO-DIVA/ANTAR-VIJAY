@echo off
setlocal
cd /d "%~dp0.."

where em++ >nul 2>nul
if errorlevel 1 (
  echo Emscripten is not active.
  echo Open the Emscripten Command Prompt or run emsdk_env.bat first.
  pause
  exit /b 1
)

if not exist web\assets\audio mkdir web\assets\audio

em++ web\src\main.cpp -Iinclude -o web\index.html ^
  --shell-file web\shell.html ^
  -std=c++17 -O2 ^
  -sUSE_GLFW=3 ^
  -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2 ^
  -sALLOW_MEMORY_GROWTH=1 ^
  -sEXIT_RUNTIME=0 ^
  -sASSERTIONS=1

if errorlevel 1 (
  echo Browser build failed. Please share the complete compiler output.
  pause
  exit /b 1
)

echo Build complete. Serve the web folder over HTTP; do not open index.html directly.
pause
