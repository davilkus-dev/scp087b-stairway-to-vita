// NOT the VitaSDK: host stand-ins for tests/test_return_path.py; the harness defines them.
#pragma once
int scePowerSetArmClockFrequency(int mhz);
int scePowerSetBusClockFrequency(int mhz);
int scePowerSetGpuClockFrequency(int mhz);
int scePowerSetGpuXbarClockFrequency(int mhz);
int scePowerGetArmClockFrequency();
int scePowerGetBusClockFrequency();
int scePowerGetGpuClockFrequency();
int scePowerGetGpuXbarClockFrequency();
