#pragma once
#ifdef __cplusplus
extern "C" {
#endif
int psvDebugScreenInit(void);
int psvDebugScreenPrintf(const char *format, ...);
#ifdef __cplusplus
}
#endif
