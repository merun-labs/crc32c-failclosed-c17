@echo off
setlocal
cl /nologo /O2 /std:c17 /W4 /WX /c tu1_crc32c_sw.c || exit /b 1
cl /nologo /O2 /std:c17 /W4 /WX /c tu2_crc32c_hw.c || exit /b 1
cl /nologo /O2 /std:c17 /W4 /WX /c crc32c_bench.c || exit /b 1
link /nologo tu1_crc32c_sw.obj tu2_crc32c_hw.obj crc32c_bench.obj /OUT:crc32c_bench.exe || exit /b 1
crc32c_bench.exe || exit /b 1
