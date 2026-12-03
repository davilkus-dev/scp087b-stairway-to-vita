#include "engine/assets/string_file.h"

#include "platform/file_reader.h"

#include <string>

namespace assets {

bool LoadStringTable(const char *path, core::StringTable &table, platform::Log &log) {
    platform::FileReader file;
    if (!file.Open(path)) {
        log.Write("STRINGS: FAIL cannot open %s\n", path);
        log.Flush();
        return false;
    }
    constexpr std::uint64_t kMaxBytes = 64 * 1024; // a table of a few lines; refuse anything that is not one
    if (file.Size() == 0 || file.Size() > kMaxBytes) {
        log.Write("STRINGS: FAIL %s has %llu bytes (1..%llu expected)\n", path,
                  static_cast<unsigned long long>(file.Size()), static_cast<unsigned long long>(kMaxBytes));
        log.Flush();
        return false;
    }
    std::string bytes(static_cast<std::size_t>(file.Size()), '\0');
    if (!file.ReadAt(0, &bytes[0], bytes.size())) {
        log.Write("STRINGS: FAIL read error in %s\n", path);
        log.Flush();
        return false;
    }
    unsigned errorLine = 0;
    const core::StringTable::Status status = table.Parse(bytes.data(), bytes.size(), errorLine);
    if (status != core::StringTable::Status::Ok) {
        log.Write("STRINGS: FAIL %s line %u: %s\n", path, errorLine, core::StringTable::StatusText(status));
        log.Flush();
        return false;
    }
    log.Write("STRINGS: %s ok, %lu entries\n", path, static_cast<unsigned long>(table.Count()));
    log.Flush();
    return true;
}

} // namespace assets
