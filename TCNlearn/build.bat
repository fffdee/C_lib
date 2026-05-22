@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" > nul 2>&1
cd /d "C:\Users\BanGO\Desktop\C_lib\TCNlearn"
cl /W3 /O2 /TC tcn_train.c tcn.c activation.c loss.c gsd.c utils.c /link /out:tcn_train.exe
