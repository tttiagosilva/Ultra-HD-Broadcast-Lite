@echo off
setlocal
REM Run this from "x86 Native Tools Command Prompt for VS 2017".
REM The resulting DLL is 32-bit and intended for a 32-bit RadioBOSS process.
cl /nologo /c /O2 /MT /W3 /DWIN32 /D_WINDOWS ultra_hd.cpp
if errorlevel 1 goto fail
rc /nologo ultra_hd.rc
if errorlevel 1 goto fail
link /nologo /DLL /MACHINE:X86 /OPT:REF /OPT:ICF /DEF:ultra_hd.def ^
 /OUT:dsp_ultra_hd.dll ultra_hd.obj ultra_hd.res user32.lib gdi32.lib
if errorlevel 1 goto fail
echo.
echo Build concluido: dsp_ultra_hd.dll
goto end
:fail
echo.
echo ERRO: compilacao falhou. Copie a mensagem de erro para analise.
:end
endlocal
