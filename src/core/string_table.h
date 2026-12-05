#pragma once

// The small string table of the game's own texts (M3 step 3.5, D-106 Accepted: Russian through a string table; the
// file layout and the {enter} placeholder are D-137 Proposed). Plain C++17: no Vita headers.
//
// File (UTF-8, one entry per line, assets/strings/en.txt and ru.txt, read once at load):
//     # comment
//     prompt.continue = Press {enter} to continue
// A key is [a-z0-9_.]+; the value is the rest of the line without the spaces around it. {enter} stands for the
// symbol of the system's enter button (Cross or Circle, platform/system_settings.h): Get() returns the text with the
// symbol already put in, so nothing is built while a frame is drawn. {start} stands for the Start symbol (D-105: the
// pause button, which is also the Esc of the original's "Press ESC to ..." lines). M6 step 6.1 (D-148 item 3, D-150) adds
// the other button symbols of the menu font (tools/assets/fonts.py): {back} is the symbol of the OTHER button of the
// Cross / Circle pair, the one that cancels (Circle when the enter button is Cross, Cross when it is Circle), and the
// fixed ones {cross} {circle} {triangle} {square} {select} {l} {r} {dpad} {stick}. The HUD font draws only Cross, Circle
// and Start; the menu font draws all of them. Any other '{' is an error. Strict: an empty key, a line without '=', a
// duplicate key or a bad placeholder makes Parse fail and name the line.

#include <cstddef>
#include <string>
#include <vector>

namespace core {

// The symbols of the baked fonts (tools/assets/fonts.py ICON_*, private use area U+E000..U+E009), as UTF-8. The HUD font
// has the first three, the menu font all ten.
constexpr const char *kSymbolCross = "\xEE\x80\x80";    // U+E000
constexpr const char *kSymbolCircle = "\xEE\x80\x81";   // U+E001
constexpr const char *kSymbolStart = "\xEE\x80\x82";    // U+E002
constexpr const char *kSymbolTriangle = "\xEE\x80\x83"; // U+E003
constexpr const char *kSymbolSquare = "\xEE\x80\x84";   // U+E004
constexpr const char *kSymbolSelect = "\xEE\x80\x85";   // U+E005
constexpr const char *kSymbolL = "\xEE\x80\x86";        // U+E006
constexpr const char *kSymbolR = "\xEE\x80\x87";        // U+E007
constexpr const char *kSymbolDpad = "\xEE\x80\x88";     // U+E008
constexpr const char *kSymbolStick = "\xEE\x80\x89";    // U+E009

class StringTable {
  public:
    enum class Status { Ok, MissingEquals, BadKey, DuplicateKey, BadPlaceholder, NotUtf8 };

    // Replaces the content. On failure `errorLine` (1-based) is the offending line and the table is empty.
    Status Parse(const char *data, std::size_t size, unsigned &errorLine);
    // Chooses what {enter} becomes (a UTF-8 text; the default is the Cross symbol) and rebuilds the texts. {back} follows:
    // Cross if `utf8` is the Circle symbol, otherwise Circle.
    void SetEnterSymbol(const char *utf8);
    // The text of `key`, or nullptr if there is none. Valid until the next Parse or SetEnterSymbol.
    const char *Get(const char *key) const;
    std::size_t Count() const { return entries_.size(); }
    static const char *StatusText(Status status);

  private:
    struct Entry {
        unsigned line = 0; // in the file, for the duplicate report
        std::string key;
        std::string raw;  // with {enter}
        std::string text; // {enter} replaced
    };
    void Expand();
    std::vector<Entry> entries_; // sorted by key
    std::string enter_ = kSymbolCross;
};

} // namespace core
