// NOT the VitaSDK: host stand-ins for tests/test_return_path.py.
#pragma once
#include <cstdio>
inline int sceIoRemove(const char *path) { return std::remove(path) == 0 ? 0 : -1; }
inline int sceIoRename(const char *from, const char *to) { return std::rename(from, to) == 0 ? 0 : -1; }
