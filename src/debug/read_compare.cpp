#include "read_compare.h"

#include "engine/assets/pack.h"
#include "platform/file_reader.h"
#include "platform/runtime.h"

#include <cinttypes>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace debug {
namespace {

constexpr char kPackPath[] = "app0:assets/game.pak";
constexpr std::uint32_t kGamePackId = 1;

struct Result {
    bool ok = false;
    std::uint64_t bytes = 0;
    std::uint64_t micros = 0;
};

bool WantedType(std::uint8_t type) {
    return type == 1 || type == 4 || type == 5; // texture, mesh, font
}

// The method under test copies entry `index` into `buffer`.
template <class ReadEntry>
Result RunMethod(const assets::Pack &pack, std::vector<std::uint8_t> &buffer, ReadEntry readEntry) {
    Result result;
    for (std::uint32_t i = 0; i < pack.EntryCount(); ++i) {
        const assets::Entry *entry = pack.At(i);
        if (!WantedType(entry->type)) {
            continue;
        }
        const std::uint64_t start = platform::MonotonicMicros();
        const bool read = readEntry(*entry, buffer.data());
        result.micros += platform::MonotonicMicros() - start;
        if (!read || assets::Crc32(buffer.data(), entry->dataSize) != entry->crc32) {
            return result; // ok stays false
        }
        result.bytes += entry->dataSize;
    }
    result.ok = true;
    return result;
}

void Report(platform::Log &log, const char *method, const Result &r) {
    const unsigned long tenths = r.micros != 0 ? static_cast<unsigned long>(r.bytes * 10 / r.micros) : 0;
    log.Write("READCMP: method=%s bytes=%" PRIu64 " time_ms=%lu MBps=%lu.%lu crc=%s\n", method, r.bytes,
              static_cast<unsigned long>((r.micros + 500) / 1000), tenths / 10, tenths % 10, r.ok ? "ok" : "FAIL");
    log.Flush();
}

Result ViaStdio(const assets::Pack &pack, std::vector<std::uint8_t> &buffer, std::size_t bufferBytes) {
    std::FILE *file = std::fopen(kPackPath, "rb");
    if (file == nullptr) {
        return Result{};
    }
    if (bufferBytes != 0) {
        std::setvbuf(file, nullptr, _IOFBF, bufferBytes);
    }
    const Result result = RunMethod(pack, buffer, [&](const assets::Entry &entry, std::uint8_t *destination) {
        return std::fseek(file, static_cast<long>(entry.dataOffset), SEEK_SET) == 0 &&
               std::fread(destination, 1, entry.dataSize, file) == entry.dataSize;
    });
    std::fclose(file);
    return result;
}

Result ViaFileReader(const assets::Pack &pack, std::vector<std::uint8_t> &buffer, std::size_t requestBytes) {
    platform::FileReader reader;
    if (!reader.Open(kPackPath)) {
        return Result{};
    }
    return RunMethod(pack, buffer, [&](const assets::Entry &entry, std::uint8_t *destination) {
        return reader.ReadAt(entry.dataOffset, destination, entry.dataSize, requestBytes);
    });
}

} // namespace

void RunReadComparison(platform::Log &log, FrameHook frame, void *frameUser) {
    assets::Pack pack;
    const assets::Status status = pack.Open(kPackPath, kGamePackId);
    if (status != assets::Status::Ok) {
        log.Write("READCMP: FAIL cannot open %s: %s\n", kPackPath, assets::StatusText(status));
        log.Flush();
        return;
    }
    std::uint32_t largest = 0;
    unsigned count = 0;
    for (std::uint32_t i = 0; i < pack.EntryCount(); ++i) {
        const assets::Entry *entry = pack.At(i);
        if (WantedType(entry->type)) {
            ++count;
            largest = entry->dataSize > largest ? entry->dataSize : largest;
        }
    }
    std::vector<std::uint8_t> buffer(largest);
    log.Write("READCMP: %s entries=%u largest=%" PRIu32 " bytes; each method reads all of them in index order\n",
              kPackPath, count, largest);
    log.Flush();

    // The order is fixed. Stdio runs first and again at the end: the two lines show how much a warm cache or the
    // card's own state moves a result. FileReader goes from small to large requests.
    constexpr float kMethods = 7.0f;
    float done = 0.0f;
    const auto step = [&](const char *method, const Result &result) {
        Report(log, method, result);
        done += 1.0f;
        if (frame != nullptr) {
            frame(frameUser, done / kMethods);
        }
    };
    step("stdio-default", ViaStdio(pack, buffer, 0));
    step("stdio-setvbuf-1MiB", ViaStdio(pack, buffer, 1024 * 1024));
    step("sceIo-64KiB", ViaFileReader(pack, buffer, 64 * 1024));
    step("sceIo-256KiB", ViaFileReader(pack, buffer, 256 * 1024));
    step("sceIo-1MiB(default)", ViaFileReader(pack, buffer, 1024 * 1024));
    step("sceIo-4MiB", ViaFileReader(pack, buffer, 4 * 1024 * 1024));
    step("stdio-default-again", ViaStdio(pack, buffer, 0));
    log.Write("READCMP: DONE (CRC-32 of every entry compared with the table of contents in each run)\n");
    log.Flush();
}

} // namespace debug
