@echo off
setlocal
cd /d "%~dp0"

set VCVARS="C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
if not exist %VCVARS% set VCVARS="C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
if not exist %VCVARS% (
  echo vcvars64.bat nao encontrado
  exit /b 1
)
call %VCVARS% >nul

if not exist bin mkdir bin

cl /nologo /LD /O2 /std:c++17 /EHsc /MT /DNDEBUG /DWIN32_LEAN_AND_MEAN /DNOMINMAX ^
   module_init.cpp ^
   frame_hook.cpp ^
   entity_reader.cpp ^
   recorder.cpp ^
   third_party\minhook\src\buffer.c ^
   third_party\minhook\src\hook.c ^
   third_party\minhook\src\trampoline.c ^
   third_party\minhook\src\hde\hde64.c ^
   /I third_party\minhook\include ^
   /I third_party\minhook\src ^
   /I third_party\minhook\src\hde ^
   /Fe:bin\hdplayer-esp-current.dll ^
   /link /SUBSYSTEM:WINDOWS

if errorlevel 1 exit /b 1

cl /nologo /O2 /std:c++17 /EHsc /MT /DNDEBUG ^
   injector.cpp ^
   /Fe:bin\hdplayer-inject.exe ^
   /link /SUBSYSTEM:CONSOLE

if errorlevel 1 exit /b 1

echo OK: bin\hdplayer-esp-current.dll + bin\hdplayer-inject.exe