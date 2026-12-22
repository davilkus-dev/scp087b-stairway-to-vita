// Common includes of the host tools.
#pragma once
#include <string>
namespace host {
extern bool verbose;
bool LoadAssets(const std::string &dir);
} // namespace host
