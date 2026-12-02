#pragma once

// manifest.json written by Shader Baker and read by tools/check_shaders.py (D-133). Plain C++17 with no Vita
// header, so tests/test_shaders.py can compile it on a host and feed the output to the checker.
//
// {"format": 1, "baker": "DAVG00088", "vitagl_commit": "<40 hex>",
//  "programs": [{"name": "world_ffp", "binary": "world_ffp.bin", "size": N, "sha256": "<hex>",
//                "sources": {"world_ffp.vert": "<hex>", "world_ffp.frag": "<hex>"}}, ...]}
//
// "size" and "sha256" describe the exported file (12-byte envelope plus program binary), "sources" the
// SHA-256 of each shader source file as packaged in the baker VPK. A source shared by both stages of a
// program is listed once. Names contain only [a-z0-9_.], so no string needs escaping.

#include <cstddef>
#include <string>
#include <vector>

namespace shader_manifest {

struct Entry {
    std::string name;
    std::string binary;
    std::size_t size = 0;
    std::string sha256;
    std::string vertexFile, vertexSha;
    std::string fragmentFile, fragmentSha;
};

inline std::string Make(const std::string &vitaglCommit, const std::vector<Entry> &entries) {
    std::string json = "{\n  \"format\": 1,\n  \"baker\": \"DAVG00088\",\n  \"vitagl_commit\": \"" + vitaglCommit +
                       "\",\n  \"programs\": [\n";
    for (std::size_t i = 0; i < entries.size(); ++i) {
        const Entry &entry = entries[i];
        json += "    {\"name\": \"" + entry.name + "\", \"binary\": \"" + entry.binary +
                "\", \"size\": " + std::to_string(entry.size) + ", \"sha256\": \"" + entry.sha256 + "\",\n";
        json += "     \"sources\": {\"" + entry.vertexFile + "\": \"" + entry.vertexSha + "\"";
        if (entry.fragmentFile != entry.vertexFile) {
            json += ", \"" + entry.fragmentFile + "\": \"" + entry.fragmentSha + "\"";
        }
        json += "}}";
        json += i + 1 < entries.size() ? ",\n" : "\n";
    }
    json += "  ]\n}\n";
    return json;
}

} // namespace shader_manifest
