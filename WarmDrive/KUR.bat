@echo off
net session >nul 2>&1
if errorlevel 1 (
  powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
  exit /b
)
cd /d "%~dp0"
if not exist CMakeLists.txt goto nozip
where winget >nul 2>&1
if errorlevel 1 goto nowinget

echo [1/3] Gerekli programlar kuruluyor (uzun surebilir)...
winget install -e --id Git.Git --accept-source-agreements --accept-package-agreements
winget install -e --id Kitware.CMake --accept-source-agreements --accept-package-agreements
winget install -e --id Microsoft.VisualStudio.2022.BuildTools --accept-source-agreements --accept-package-agreements --override "--wait --passive --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"
set "PATH=%PATH%;%ProgramFiles%\CMake\bin;%ProgramFiles%\Git\cmd"

echo [2/3] Plugin derleniyor...
cmake -B b -G "Visual Studio 17 2022" -A x64
if errorlevel 1 goto fail
cmake --build b --config Release
if errorlevel 1 goto fail

echo [3/3] Plugin kopyalaniyor...
xcopy /E /I /Y "b\WarmDrive_artefacts\Release\VST3\Warm Drive.vst3" "%CommonProgramFiles%\VST3\Warm Drive.vst3"
if errorlevel 1 goto fail
echo.
echo TAMAM. DAW programini ac ve pluginleri yeniden tarat.
pause
exit /b

:nozip
echo Once zip dosyasini klasore cikar, sonra KUR.bat dosyasini ac.
pause
exit /b
:nowinget
echo winget yok. Microsoft Store'dan "App Installer" uygulamasini kur veya guncelle.
pause
exit /b
:fail
echo HATA oldu. Bu ekranin goruntusunu gonder.
pause
