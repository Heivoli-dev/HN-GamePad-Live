@echo off
cd /d "%~dp0"
where docker >nul 2>nul
if errorlevel 1 (
  echo Docker Desktop est requis pour compiler le plugin localement.
  echo Sinon lancer le workflow GitHub Actions inclus dans le dossier .github.
  pause
  exit /b 1
)
docker build -t hn-aroma-builder aroma
if errorlevel 1 goto failed
docker run --rm -v "%cd%\aroma:/project" hn-aroma-builder make -j2
if errorlevel 1 goto failed
if not exist aroma\HNGamePadLive.wps goto failed
echo Plugin compile : aroma\HNGamePadLive.wps
pause
exit /b 0
:failed
echo Compilation non terminee ; lire les erreurs ci-dessus.
pause
exit /b 1
