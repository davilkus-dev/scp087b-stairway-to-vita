#include "debug/bench/bench_config.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

// BENCH(D-155): TEMPORARY (see bench_config.h).

namespace debug {
namespace bench {
namespace {

std::string Trim(const std::string &s) {
    std::size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a])) != 0) {
        ++a;
    }
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1])) != 0) {
        --b;
    }
    return s.substr(a, b - a);
}

std::string Lower(std::string s) {
    for (char &c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

// "444, 333 222" -> numbers; false (with the offending token in `bad`) if one is not a positive integer
bool ParseInts(const std::string &value, int *out, int capacity, int &count, std::string &bad) {
    count = 0;
    std::size_t i = 0;
    while (i < value.size()) {
        while (i < value.size() && (value[i] == ',' || std::isspace(static_cast<unsigned char>(value[i])) != 0)) {
            ++i;
        }
        std::size_t j = i;
        while (j < value.size() && value[j] != ',' && std::isspace(static_cast<unsigned char>(value[j])) == 0) {
            ++j;
        }
        if (j == i) {
            break;
        }
        const std::string token = value.substr(i, j - i);
        char *end = nullptr;
        const long v = std::strtol(token.c_str(), &end, 10);
        if (end == token.c_str() || *end != '\0' || v <= 0 || v > 100000) {
            bad = token;
            return false;
        }
        if (count < capacity) {
            out[count++] = static_cast<int>(v);
        }
        i = j;
    }
    return count > 0;
}

const int kDefaultList[kClockCount][4] = {{444, 333, 0, 0}, {222, 166, 0, 0}, {222, 166, 111, 0}, {166, 111, 0, 0}};

} // namespace

Config::Config() {
    for (int c = 0; c < kClockCount; ++c) {
        for (int i = 0; i < 4 && kDefaultList[c][i] != 0; ++i) {
            list[c][listCount[c]++] = kDefaultList[c][i];
        }
        listGiven[c] = true;
    }
}

const char *DefaultIniText() {
    return "# bench.ini: the benchmark's matrix (D-155, temporary). Edit it over USB (VitaShell), save, start the benchmark again.\n"
           "# '#' starts a comment. This is the SHORT default: 2 x 2 x 3 x 2 clock sets x 3 MSAA passes = 72 runs, about 40 minutes.\n"
           "arm = 444, 333\n"
           "bus = 222, 166\n"
           "gpu = 222, 166, 111\n"
           "xbar = 166, 111\n"
           "msaa = 4, 2, 1\n"
           "run_seconds = 20\n"
           "warmup_seconds = 8\n"
           "cooldown_seconds = 0\n"
           "# Every step the system accepts for every clock, in every combination (thousands of runs, days): remove the # of the next line.\n"
           "# A clock can also be 'arm = all'. Lines after 'full = 1' narrow it again.\n"
           "# full = 1\n";
}

bool ParseConfig(const char *text, Config &config, std::string &notes) {
    bool good = true;
    std::size_t pos = 0;
    int lineNo = 0;
    const std::string all = text != nullptr ? text : "";
    while (pos <= all.size()) {
        std::size_t eol = all.find('\n', pos);
        if (eol == std::string::npos) {
            eol = all.size();
        }
        std::string line = all.substr(pos, eol - pos);
        pos = eol + 1;
        ++lineNo;
        const std::size_t hash = line.find('#');
        if (hash != std::string::npos) {
            line.erase(hash);
        }
        line = Trim(line);
        if (line.empty()) {
            continue;
        }
        const std::size_t eq = line.find('=');
        if (eq == std::string::npos) {
            notes += "bench.ini line " + std::to_string(lineNo) + ": no '=' (skipped)\n";
            good = false;
            continue;
        }
        const std::string key = Lower(Trim(line.substr(0, eq)));
        const std::string value = Trim(line.substr(eq + 1));
        static const char *const kClockKeys[kClockCount] = {"arm", "bus", "gpu", "xbar"};
        int clock = -1;
        for (int i = 0; i < kClockCount; ++i) {
            if (key == kClockKeys[i]) {
                clock = i;
            }
        }
        std::string bad;
        int count = 0;
        if (key == "full") {
            if (value == "1" || Lower(value) == "yes" || Lower(value) == "true") {
                for (int c = 0; c < kClockCount; ++c) {
                    config.listGiven[c] = false;
                    config.listCount[c] = 0;
                }
            } else if (value != "0") {
                notes += "bench.ini line " + std::to_string(lineNo) + ": full = 1 or 0 (skipped)\n";
                good = false;
            }
        } else if (clock >= 0 && Lower(value) == "all") {
            config.listGiven[clock] = false;
            config.listCount[clock] = 0;
        } else if (clock >= 0) {
            int tmp[platform::bench::kMaxSteps];
            if (!ParseInts(value, tmp, platform::bench::kMaxSteps, count, bad)) {
                notes += "bench.ini line " + std::to_string(lineNo) + ": bad value '" + bad + "' for " + key + " (skipped)\n";
                good = false;
                continue;
            }
            std::memcpy(config.list[clock], tmp, sizeof(int) * static_cast<std::size_t>(count));
            config.listCount[clock] = count;
            config.listGiven[clock] = true;
        } else if (key == "msaa") {
            int tmp[kMaxMsaaPasses];
            if (!ParseInts(value, tmp, kMaxMsaaPasses, count, bad)) {
                notes += "bench.ini line " + std::to_string(lineNo) + ": bad value '" + bad + "' for msaa (skipped)\n";
                good = false;
                continue;
            }
            int kept = 0;
            for (int i = 0; i < count; ++i) {
                if (tmp[i] == 1 || tmp[i] == 2 || tmp[i] == 4) {
                    config.msaa[kept++] = tmp[i];
                } else {
                    notes += "bench.ini line " + std::to_string(lineNo) + ": msaa " + std::to_string(tmp[i]) + " is not 1, 2 or 4 (dropped)\n";
                    good = false;
                }
            }
            if (kept > 0) {
                config.msaaCount = kept;
            }
        } else if (key == "run_seconds" || key == "warmup_seconds" || key == "cooldown_seconds") {
            int tmp[1];
            if (!ParseInts(value, tmp, 1, count, bad) && !(value == "0" && key == "cooldown_seconds")) {
                notes += "bench.ini line " + std::to_string(lineNo) + ": bad value for " + key + " (skipped)\n";
                good = false;
                continue;
            }
            const int v = value == "0" ? 0 : tmp[0];
            if (key == "run_seconds") {
                config.runSeconds = std::min(std::max(v, 5), 600);
            } else if (key == "warmup_seconds") {
                config.warmupSeconds = std::min(std::max(v, 2), 120);
            } else {
                config.cooldownSeconds = std::min(std::max(v, 0), 600);
            }
        } else {
            notes += "bench.ini line " + std::to_string(lineNo) + ": unknown key '" + key + "' (skipped)\n";
            good = false;
        }
    }
    return good;
}

Matrix BuildMatrix(const Config &config, const platform::bench::Steps &steps, std::string &notes) {
    Matrix m;
    m.msaaCount = config.msaaCount;
    for (int i = 0; i < config.msaaCount; ++i) {
        m.msaa[i] = config.msaa[i];
    }
    m.runSeconds = config.runSeconds;
    m.warmupSeconds = config.warmupSeconds;
    m.cooldownSeconds = config.cooldownSeconds;
    for (int clock = 0; clock < kClockCount; ++clock) {
        if (!config.listGiven[clock]) {
            m.count[clock] = steps.count[clock];
            for (int i = 0; i < steps.count[clock]; ++i) {
                m.mhz[clock][i] = steps.mhz[clock][i];
            }
            continue;
        }
        for (int i = 0; i < config.listCount[clock]; ++i) {
            const int v = config.list[clock][i];
            bool known = false;
            for (int k = 0; k < steps.count[clock]; ++k) {
                known = known || steps.mhz[clock][k] == v;
            }
            bool dup = false;
            for (int k = 0; k < m.count[clock]; ++k) {
                dup = dup || m.mhz[clock][k] == v;
            }
            if (!known) {
                notes += std::string(platform::bench::ClockName(clock)) + " " + std::to_string(v) + " MHz is not a step the system accepted (dropped)\n";
            } else if (!dup) {
                m.mhz[clock][m.count[clock]++] = v;
            }
        }
        std::sort(m.mhz[clock], m.mhz[clock] + m.count[clock], [](int a, int b) { return a > b; });
    }
    return m;
}

std::uint64_t Matrix::CombosPerPass() const {
    std::uint64_t n = 1;
    for (int clock = 0; clock < kClockCount; ++clock) {
        n *= static_cast<std::uint64_t>(count[clock]);
    }
    return n;
}

bool RunAt(const Matrix &matrix, std::uint64_t index, RunSpec &out) {
    const std::uint64_t per = matrix.CombosPerPass();
    if (per == 0 || index >= matrix.RunCount()) {
        return false;
    }
    out.msaa = matrix.msaa[index / per];
    std::uint64_t rest = index % per;
    // ARM is the slowest digit, XBAR the fastest
    for (int clock = kClockCount - 1; clock >= 0; --clock) {
        const std::uint64_t base = static_cast<std::uint64_t>(matrix.count[clock]);
        out.clocks[clock] = matrix.mhz[clock][rest % base];
        rest /= base;
    }
    return true;
}

double SecondsPerRun(const Matrix &m) {
    return static_cast<double>(m.runSeconds + m.warmupSeconds + m.cooldownSeconds) + kRunOverheadSeconds;
}

double EstimatedSeconds(const Matrix &m) {
    return SecondsPerRun(m) * static_cast<double>(m.RunCount());
}

std::string DurationText(double seconds) {
    if (seconds < 0) {
        seconds = 0;
    }
    const long total = static_cast<long>(seconds + 0.5);
    char buf[48];
    if (total >= 3600) {
        std::snprintf(buf, sizeof buf, "%ldh %02ldm", total / 3600, (total % 3600) / 60);
    } else if (total >= 60) {
        std::snprintf(buf, sizeof buf, "%ldm %02lds", total / 60, total % 60);
    } else {
        std::snprintf(buf, sizeof buf, "%lds", total);
    }
    return buf;
}

} // namespace bench
} // namespace debug
