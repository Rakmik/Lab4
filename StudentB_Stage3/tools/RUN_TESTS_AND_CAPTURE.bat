@echo off
chcp 65001 >nul
echo Running tests and capturing screenshots... please do not close this window.
set "ROOT=%~dp0.."
set "BUILD=%ROOT%\..\out\build\x64-Debug\StudentB_Stage3"
set "ART=%ROOT%\report_artifacts"
if not exist "%ART%" mkdir "%ART%"
pushd "%BUILD%\Project1_Implicit"
Project1_Implicit.exe > "%ART%\p1_full.txt" 2>&1
echo p1 exit %ERRORLEVEL% > "%ART%\exitcodes.txt"
popd
pushd "%BUILD%\Project2_Explicit"
Project2_Explicit.exe > "%ART%\p2_full.txt" 2>&1
echo p2 exit %ERRORLEVEL% >> "%ART%\exitcodes.txt"
popd
pushd "%BUILD%\..\StudentB_Stage1\App"
AppStudentB.exe > "%ART%\stage1_app.txt" 2>&1
popd
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0run_and_capture.ps1"
echo Done. Results in report_artifacts
timeout /t 5 >nul
