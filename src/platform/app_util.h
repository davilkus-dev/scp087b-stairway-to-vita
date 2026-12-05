#pragma once

// SceAppUtil is initialised once per process (psp2/apputil.h: "Call this before any of the other functions"). The enter
// button read (system_settings.cpp), the save data (save_data.cpp) and the system language read share it. <psp2/...>
// stays in app_util.cpp (layering rule 8).

namespace platform {

// The first call runs sceAppUtilInit (both parameter structures zeroed) and keeps its status; every later call returns
// that status without calling the system again. Main thread, at boot.
int AppUtilInit();

} // namespace platform
