@echo off
rem Usage: build.bat        builds HospitalQueue.exe
rem        build.bat test   builds and runs the tests
setlocal
cd /d "%~dp0"
where g++ >nul 2>nul || (echo g++ was not found. Add C:\msys64\ucrt64\bin to your PATH. & exit /b 1)
if not exist build mkdir build
set FLAGS=-std=c++17 -O2 -Wall -Wextra

if "%1"=="test" (
    g++ %FLAGS% tests\tests.cpp src\Hospital.cpp -o build\tests.exe -static || exit /b 1
    build\tests.exe
    exit /b
)

rem ImGui never changes, so it is only compiled the first time.
for %%f in (imgui imgui_draw imgui_tables imgui_widgets imgui_impl_win32 imgui_impl_dx11) do (
    if not exist build\%%f.o (
        echo Compiling %%f...
        g++ -std=c++17 -O2 -c third_party\imgui\%%f.cpp -o build\%%f.o || exit /b 1
    )
)
echo Compiling the app...
g++ %FLAGS% -D_WIN32_WINNT=0x0A00 -isystem third_party\imgui src\main.cpp src\Gui.cpp src\Hospital.cpp build\imgui*.o -o HospitalQueue.exe -static -mwindows -municode -ld3d11 -ld3dcompiler -ldwmapi -lgdi32 -limm32 || exit /b 1
echo Built HospitalQueue.exe
