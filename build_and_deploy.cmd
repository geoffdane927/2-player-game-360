@echo off
setlocal
set "ROOT=%~dp0"
set "MSBUILD=%WINDIR%\Microsoft.NET\Framework\v4.0.30319\MSBuild.exe"

if not defined XEDK (
  echo ERROR: XEDK is not set. Install the full Xbox 360 XDK.
  exit /b 1
)
if not exist "%MSBUILD%" (
  echo ERROR: Legacy 32-bit MSBuild was not found at:
  echo %MSBUILD%
  echo Install the .NET Framework 4 build tools used by the Xbox 360 XDK.
  exit /b 1
)

echo Building SplitFire 360 for Xbox 360...
"%MSBUILD%" "%ROOT%SplitFire360.sln" /m /t:Build /p:Configuration=Release /p:Platform="Xbox 360"
if errorlevel 1 (
  echo BUILD FAILED. Check that the FULL XDK Xbox 360 platform targets are installed.
  exit /b 1
)

echo Build completed. The XDK project deploy step and Release post-build launch
echo use the Neighborhood Default Console. If it did not deploy automatically,
echo select Build ^> Deploy Solution in Visual Studio 2010.
exit /b 0
