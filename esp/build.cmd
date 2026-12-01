@echo off

:: ================================================================================
:: --------------------------------------------------
:: * Telegram Bot: @imguisource_bot
:: * ImGui Source: t.me/ImGui_Source_FIXNEY
:: * shit src 🧨: t.me/il2cpp_src
:: --------------------------------------------------
:: ================================================================================

setlocal
set "ESP_BUILD_HOME=%~dp0"
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath`) do set "ESP_VS_HOME=%%i"
if not defined ESP_VS_HOME exit /b 1
call "%ESP_VS_HOME%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
set "ESP_OUTPUT=%ESP_BUILD_HOME%bin"
set "ESP_PROFILE_FLAGS=/DHDESP_PROFILE32"
set "ESP_DLL_NAME=hdplayer-esp-current.dll"
if not exist "%ESP_OUTPUT%" mkdir "%ESP_OUTPUT%"
pushd "%ESP_OUTPUT%"
if errorlevel 1 exit /b 1
cl /nologo /TC /W3 /O2 /MT /c "%ESP_BUILD_HOME%third_party\minhook\src\buffer.c" "%ESP_BUILD_HOME%third_party\minhook\src\hook.c" "%ESP_BUILD_HOME%third_party\minhook\src\trampoline.c" "%ESP_BUILD_HOME%third_party\minhook\src\hde\hde64.c"
if errorlevel 1 goto failed
set "ESP_HOOK_OBJECTS=buffer.obj hook.obj trampoline.obj hde64.obj"
cl /nologo /std:c++20 /EHsc /W4 /O2 /MT /utf-8 /FC %ESP_PROFILE_FLAGS% /LD "%ESP_BUILD_HOME%main.cpp" "%ESP_BUILD_HOME%collector.cpp" "%ESP_BUILD_HOME%vm.cpp" "%ESP_BUILD_HOME%capture.cpp" %ESP_HOOK_OBJECTS% /Fe:%ESP_DLL_NAME% /link user32.lib gdi32.lib
if errorlevel 1 goto failed
cl /nologo /std:c++20 /EHsc /W4 /O2 /MT /utf-8 /FC "%ESP_BUILD_HOME%injector.cpp" /Fe:hdplayer-inject.exe /link advapi32.lib psapi.lib /MANIFEST:EMBED /MANIFESTUAC:"level='requireAdministrator' uiAccess='false'"
if errorlevel 1 goto failed
del /q *.obj *.exp *.lib 2>nul
popd
exit /b 0
:failed
popd
exit /b 1


