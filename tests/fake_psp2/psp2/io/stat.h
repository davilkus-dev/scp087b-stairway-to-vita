// NOT the VitaSDK: host stand-ins for tests/test_return_path.py (the test makes the folders itself).
#pragma once
inline int sceIoMkdir(const char *, int) { return 0; }
