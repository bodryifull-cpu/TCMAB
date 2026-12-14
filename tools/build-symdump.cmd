@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
cl /MT /EHsc /W4 /Ox "%~dp0symdump.cpp" /link /out:"%~dp0symdump.exe" dbghelp.lib
