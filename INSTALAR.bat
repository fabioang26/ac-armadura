@echo off
setlocal
title Instalar Armaduras para Archicad 30

net session >nul 2>&1
if errorlevel 1 goto elevar
cd /d "%~dp0"
set "LOG=%~dp0instalar_log.txt"
echo Inicio %date% %time% > "%LOG%"
if not exist "Tools\BuildAddOn.py" (
  echo Extraia primeiro TODO o zip para C:\ e execute de novo. | powershell -NoProfile -Command "$input | Tee-Object -FilePath $env:LOG -Append"
  pause
  exit /b 1
)

where winget >nul 2>&1
if errorlevel 1 goto semwinget

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "TEMVS="
if exist "%VSWHERE%" for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "TEMVS=%%i"
if defined TEMVS goto cmake
set "VSPATH="
if exist "%VSWHERE%" for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -property installationPath`) do set "VSPATH=%%i"
if not defined VSPATH goto instalarvs
echo O Visual Studio existe mas faltam as ferramentas C++. A acrescentar...
start "" /wait "%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\setup.exe" modify --installPath "%VSPATH%" --add Microsoft.VisualStudio.Workload.NativeDesktop --includeRecommended --passive --norestart
goto cmake
:instalarvs
echo A instalar o Visual Studio 2022 Community. Sao varios GB e demora.
winget install -e --id Microsoft.VisualStudio.2022.Community --accept-package-agreements --accept-source-agreements --override "--wait --passive --add Microsoft.VisualStudio.Workload.NativeDesktop --includeRecommended"

:cmake
if exist "%ProgramFiles%\CMake\bin\cmake.exe" goto python
where cmake >nul 2>&1
if not errorlevel 1 goto python
winget install -e --id Kitware.CMake --accept-package-agreements --accept-source-agreements

:python
set "PATH=%ProgramFiles%\CMake\bin;%PATH%"
set "PY=%LocalAppData%\Programs\Python\Python312\python.exe"
if exist "%PY%" goto compilar
set "PY=%ProgramFiles%\Python312\python.exe"
if exist "%PY%" goto compilar
winget install -e --id Python.Python.3.12 --scope machine --accept-package-agreements --accept-source-agreements
if not exist "%PY%" goto falhou

:compilar
echo A compilar o add-on... Pode demorar varios minutos sem mostrar nada.
"%PY%" Tools\BuildAddOn.py --configFile config.json --acVersion 30 --buildConfig RelWithDebInfo >> "%LOG%" 2>&1
if errorlevel 1 goto falhou

set "APX="
for /r "%~dp0Build" %%f in (*.apx) do set "APX=%%f"
if not defined APX goto falhou

set "AC=%ProgramFiles%\GRAPHISOFT\Archicad 30"
if exist "%AC%\" goto copiar
set /p "AC=Indique a pasta onde esta o Archicad 30: "
if not exist "%AC%\" goto falhou

:copiar
if not exist "%AC%\Add-Ons\Armaduras" mkdir "%AC%\Add-Ons\Armaduras"
copy /y "%APX%" "%AC%\Add-Ons\Armaduras\" >nul
if errorlevel 1 goto falhou
echo.
echo INSTALADO em %AC%\Add-Ons\Armaduras
echo Abra o Archicad em modo DEMO para testar.
pause
exit /b 0

:elevar
powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
exit /b

:semwinget
echo Falta o winget. Instale o "App Installer" pela Microsoft Store e repita.
pause
exit /b 1

:falhou
echo.
echo FALHOU. Envie ao Claude o ficheiro instalar_log.txt
echo %LOG%
start notepad "%LOG%"
pause
exit /b 1
