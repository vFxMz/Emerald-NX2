@echo off
rem Costruisce Emerald NX2 dalla tua ROM (vedi build-from-rom.ps1).
rem Uso: trascina il file .gba su questo file, oppure doppio clic e incolla il percorso.
rem Opzione: build-from-rom.cmd "percorso.gba" -CheckOnly   (controlla solo ROM e strumenti)
rem Altre opzioni (anche con valori): -Out "C:\cartella" -Jobs 8 -Clean -NoFollowers
set "HERE=%~dp0"
set "ROM=%~1"
set "ARGS="
if "%ROM%"=="" (
    echo Trascina qui il file .gba della tua ROM di Pokemon Smeraldo/Emerald e premi Invio:
    set /p "ROM="
) else (
    shift
)
set "ROM=%ROM:"=%"
if "%ROM%"=="" (
    echo Nessuna ROM indicata.
    pause
    exit /b 1
)
:collect
if "%~1"=="" goto run
set ARGS=%ARGS% "%~1"
shift
goto collect
:run
powershell -NoProfile -ExecutionPolicy Bypass -File "%HERE%build-from-rom.ps1" -Rom "%ROM%" %ARGS%
echo.
pause
