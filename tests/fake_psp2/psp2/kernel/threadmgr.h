// NOT the VitaSDK: host stand-ins for tests/test_return_path.py; the harness defines them.
#pragma once
struct SceKernelThreadInfo {
    unsigned size;
    char name[32];
};
int sceKernelGetThreadId();
int sceKernelGetThreadInfo(int thread, SceKernelThreadInfo *info);
int sceKernelDelayThread(unsigned micros);
