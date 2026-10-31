@echo off
REM SYRA - MASKINHALLEN / Phunkshunz AUDIO
REM Hogerklicka och valj "Kor som administrator".

set "DEST=%CommonProgramFiles%\VST3"
if not exist "%DEST%" mkdir "%DEST%"
if exist "%DEST%\SYRA.vst3" rmdir /s /q "%DEST%\SYRA.vst3"
xcopy /e /i /y "%~dp0SYRA.vst3" "%DEST%\SYRA.vst3" >nul
if errorlevel 1 (
  echo.
  echo   Misslyckades. Hogerklicka pa installera.bat och valj "Kor som administrator".
) else (
  echo.
  echo   Klart! SYRA finns nu i %DEST%
  echo   Starta om din DAW och skanna plugins.
)
echo.
pause
