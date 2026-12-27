@echo off
rem Links each fuzz program with the object files of WinMerge; the linker keeps only the functions that are used (list: out\<target>.map). usage: link_wm.cmd true|false   (true: AddressSanitizer)
for /f "delims=" %%i in ('dir /s /b "C:\Program Files\Microsoft Visual Studio\vcvars64.bat"') do call "%%i" > nul
set R=%GITHUB_WORKSPACE%
set W=%R%\target
mkdir %R%\out 2>nul
set O=
for /f "delims=" %%i in ('dir /s /b "%W%\unicoder.obj"') do set "O=%%~dpi"
if not defined O (echo no object files & exit /b 1)
echo objects: %O%
cd /d "%O%"
dir /b *.obj | findstr /v /i "_test.obj _test_ test_main.obj fsharp_test" > %R%\objs.txt
lib /nologo /OUT:%R%\all.lib @%R%\objs.txt > %R%\lib.txt || (type %R%\lib.txt & exit /b 1)
set SAN=
if "%1"=="true" set SAN=/fsanitize=address
if "%1"=="true" for /f "delims=" %%i in ('dir /s /b "C:\Program Files\Microsoft Visual Studio\clang_rt.asan_dynamic-x86_64.dll" ^| findstr /i "Hostx64\\x64"') do copy "%%i" %R%\out\ > nul
cd /d %W%\Testing\GoogleTest\UnitTests
set INC=/I. /I..\..\..\Src /I..\..\..\Src\Common /I..\..\..\Externals\crystaledit\editlib /I..\..\..\Externals\boost /I..\..\..\Externals\poco\Foundation\include /I..\..\..\Externals\poco\XML\include /I..\..\..\Externals\googletest\googletest\include /I..\..\..\Externals\googletest\googletest /I..\..\..\Src\diffutils\src /I..\..\..\Src\diffutils\lib /I..\..\..\Src\diffutils
set DEF=/DWIN32 /DWIN64 /DNDEBUG /D_CONSOLE /DUNICODE /D_UNICODE /DPOCO_STATIC /DPOCO_NO_AUTOMATIC_LIBS /D_SILENCE_ALL_CXX17_DEPRECATION_WARNINGS /DEDITPADC_CLASS=
set BAD=0
for %%t in (paths codepage textmap stringdiffs options version guess) do (
  cl /nologo /std:c++17 /O2 /Gy /Zi /MT /EHa /utf-8 /bigobj %SAN% %INC% %DEF% %R%\winmerge\fuzz\targets\%%t.cpp /Fo%R%\%%t.obj /Fd%R%\%%t.pdb /Fe%R%\out\fuzz_%%t.exe /link /DEBUG /PDB:%R%\out\fuzz_%%t.pdb /INCREMENTAL:NO /OPT:REF /OPT:ICF /SUBSYSTEM:CONSOLE /MAP:%R%\out\%%t.map "%O%pch.obj" %R%\all.lib shlwapi.lib Iphlpapi.lib comsuppw.lib version.lib normaliz.lib kernel32.lib user32.lib gdi32.lib advapi32.lib shell32.lib ole32.lib oleaut32.lib uuid.lib ws2_32.lib > %R%\%%t.log || (echo == %%t & type %R%\%%t.log & set BAD=1)
)
dir %R%\out\*.exe
exit /b %BAD%
