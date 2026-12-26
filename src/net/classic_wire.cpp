#include "net/classic_wire.h"

#include "net/blitz_stream.h"
#include "net/text_1252.h"

namespace net::classic {

namespace {

constexpr char kMagic[4] = {'S', '2', 'V', '1'};
constexpr std::size_t kTrailerSize = 11; // the part all trailers have

bool StartsWith(std::string_view s, std::string_view with) {
    return s.substr(0, with.size()) == with;
}

template <int N> void SetText(Text<N> &out, std::string_view raw, WireInfo &info) {
    std::memset(out.s, 0, sizeof(out.s));
    Cp1252ToUtf8(raw.data(), raw.size(), out.s, sizeof(out.s), &info.textChanged);
}

template <int N> void ReadText(BlitzReader &in, Text<N> &out, WireInfo &info) {
    RawLine line;
    in.ReadLine(line);
    SetText(out, line.View(), info);
    info.textChanged = info.textChanged || line.cut;
}

template <int N> void WriteText(BlitzWriter &out, std::string_view before, const Text<N> &text) {
    char raw[N];
    const std::size_t n = Utf8To1252(text.s, raw, sizeof(raw));
    out.WriteBytes(before.data(), before.size());
    out.WriteLine(std::string_view(raw, n));
}

float ReadFinite(BlitzReader &in, WireInfo &info) {
    const float value = in.ReadFloat();
    std::uint32_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    if ((bits & 0x7F800000u) == 0x7F800000u) {
        info.badFloat = true;
        return 0.0f;
    }
    return value;
}

WireInfo Finish(const BlitzReader &in, WireInfo info, bool complete) {
    info.complete = complete;
    info.left = in.Avail();
    return info;
}

// ---- trailers ----

struct Trailer {
    std::uint8_t protocol = 0;
    std::uint16_t capabilities = 0;
    std::uint32_t nonce = 0;
};

void WriteTrailer(BlitzWriter &out, const Trailer &t) {
    out.WriteBytes(kMagic, sizeof(kMagic));
    out.WriteByte(t.protocol);
    out.WriteByte(t.capabilities & 0xFF);
    out.WriteByte(t.capabilities >> 8);
    out.WriteInt(static_cast<std::int32_t>(t.nonce));
}

// Nothing is read when it is not there with `more` further bytes.
bool ReadTrailer(BlitzReader &in, std::size_t more, Trailer &t) {
    if (in.Avail() < kTrailerSize + more || std::memcmp(in.Rest(), kMagic, sizeof(kMagic)) != 0) {
        return false;
    }
    in.ReadInt();
    t.protocol = static_cast<std::uint8_t>(in.ReadByte());
    t.capabilities = static_cast<std::uint16_t>(in.ReadByte());
    t.capabilities = static_cast<std::uint16_t>(t.capabilities | (in.ReadByte() << 8));
    t.nonce = static_cast<std::uint32_t>(in.ReadInt());
    return true;
}

// ---- commands ----

struct CommandName {
    Command what;
    std::string_view text;
};
constexpr CommandName kNumbered[] = {
    {Command::Act, "act"},                      // server.bb:710
    {Command::RightsAdmin, "rights_admin"},     // 737
    {Command::RightsMonster, "rights_monster"}, // 741
    {Command::RightsClassD, "rights_classd"},   // 745
    {Command::Kick, "kick"},                    // 749
    {Command::Teleport, "teleport"},            // 761
};

// The first line of a message; false when it is not a command.
bool ParseCommand(std::string_view line, CommandMessage &out, WireInfo &info) {
    for (const CommandName &c : kNumbered) {
        if (StartsWith(line, c.text)) {
            out.what = c.what;
            out.arg = static_cast<std::uint8_t>(BlitzInt(BlitzMid(line, static_cast<int>(c.text.size()) + 1, 2)));
            return true;
        }
    }
    if (StartsWith(line, "chat")) { // server.bb:767
        out.what = Command::Chat;
        SetText(out.text, BlitzMid(line, 5), info);
        return true;
    }
    if (line == "fly") { // server.bb:770
        out.what = Command::Fly;
        return true;
    }
    if (line == "disconnect") { // server.bb:853
        out.what = Command::Disconnect;
        return true;
    }
    return false;
}

bool WriteCommandLine(BlitzWriter &out, const CommandMessage &command) {
    for (const CommandName &c : kNumbered) {
        if (command.what == c.what) {
            out.WriteBytes(c.text.data(), c.text.size());
            out.WriteLine(command.arg);
            return true;
        }
    }
    switch (command.what) {
    case Command::Chat: // game.bb:1312
        WriteText(out, "chat", command.text);
        return true;
    case Command::Fly: // server.bb:604
        out.WriteLine("fly");
        return true;
    case Command::Disconnect: // game.bb:1412
        out.WriteLine("disconnect");
        return true;
    default:
        return false;
    }
}

} // namespace

// ---- client -> host -------------------------------------------------------------------------------------------------

WireInfo DecodeClientMessage(const std::uint8_t *data, std::size_t size, ClientMessage &out) {
    out = ClientMessage{};
    WireInfo info;
    BlitzReader in(data, size);
    RawLine first;
    in.ReadLine(first); // server.bb:705-707
    const std::string_view line = first.View();
    out.slotByte = static_cast<std::uint8_t>(in.ReadByte());
    out.slotText = BlitzInt(line);
    info.textChanged = first.cut;

    if (ParseCommand(line, out.command, info)) {
        out.kind = ClientMessage::Kind::Command;
        return Finish(in, info, !in.Short());
    }
    if (StartsWith(line, "map")) { // server.bb:773
        out.kind = ClientMessage::Kind::MapCheck;
        SetText(out.map, BlitzMid(line, 4), info);
        return Finish(in, info, !in.Short()); // the name behind it is never read
    }
    if (StartsWith(line, "connected")) {
        const std::string_view version = BlitzMid(line, 10);
        out.kind = version == kVersion ? ClientMessage::Kind::Connect : ClientMessage::Kind::OtherVersion;
        SetText(out.join.version, version, info);
        ReadText(in, out.join.name, info); // server.bb:839 (for the right version only; harmless here)
        const bool complete = !in.Short();
        Trailer t;
        if (complete && ReadTrailer(in, 0, t)) {
            out.join.ours = true;
            out.join.protocol = t.protocol;
            out.join.capabilities = t.capabilities;
            out.join.nonce = t.nonce;
        }
        return Finish(in, info, complete);
    }
    // server.bb:872-896
    out.kind = ClientMessage::Kind::Input;
    ClientInput &input = out.input;
    input.messageId = in.ReadInt();
    input.count = kInputHistory;
    for (int j = 0; j < kInputHistory; ++j) {
        input.keys[j] = static_cast<std::uint8_t>(in.ReadByte());
        input.yaw[j] = ReadFinite(in, info);
    }
    input.sentChatId = in.ReadInt();
    ReadText(in, input.sentChat, info);
    input.receivedChatId = in.ReadInt();
    return Finish(in, info, !in.Short());
}

std::size_t EncodeJoinRequest(const JoinRequest &join, std::uint8_t *out, std::size_t capacity) {
    BlitzWriter w(out, capacity);
    if (join.version.Empty()) {
        w.WriteLine("connectedv4.1"); // server.bb:135
    } else {
        WriteText(w, "connected", join.version);
    }
    w.WriteByte(0);
    WriteText(w, "", join.name);
    if (join.ours) {
        WriteTrailer(w, {join.protocol, join.capabilities, join.nonce});
    }
    return w.Size();
}

std::size_t EncodeSearch(std::uint8_t protocol, std::uint16_t capabilities, std::uint32_t nonce, std::uint8_t *out,
                         std::size_t capacity) {
    JoinRequest join;
    join.version.Set(kSearchVersion);
    join.ours = true;
    join.protocol = protocol;
    join.capabilities = capabilities;
    join.nonce = nonce;
    return EncodeJoinRequest(join, out, capacity);
}

std::size_t EncodeMapCheck(const char *map, const Name &name, std::uint8_t *out, std::size_t capacity) {
    BlitzWriter w(out, capacity);
    w.WriteBytes("map", 3); // server.bb:203
    w.WriteLine(std::string_view(map));
    w.WriteByte(0);
    WriteText(w, "", name);
    return w.Size();
}

std::size_t EncodeInput(std::uint8_t slot, const ClientInput &input, const CommandMessage &command, std::uint8_t *out,
                        std::size_t capacity) {
    BlitzWriter w(out, capacity);
    if (!WriteCommandLine(w, command)) { // server.bb:1714-1720
        w.WriteLine(slot);
    }
    w.WriteByte(slot);
    w.WriteInt(input.messageId);
    for (int i = 0; i < kInputHistory; ++i) {
        const bool there = i < input.count;
        w.WriteByte(there ? input.keys[i] : 0);
        w.WriteFloat(there ? input.yaw[i] : 0.0f);
    }
    w.WriteInt(input.sentChatId);
    WriteText(w, "", input.sentChat);
    w.WriteInt(input.receivedChatId);
    return w.Size();
}

std::size_t EncodeCommand(std::uint8_t slot, const CommandMessage &command, std::uint8_t *out, std::size_t capacity) {
    BlitzWriter w(out, capacity);
    if (!WriteCommandLine(w, command)) {
        return 0;
    }
    w.WriteByte(slot); // server.bb:483-484
    return w.Size();
}

// ---- host -> client -------------------------------------------------------------------------------------------------

WireInfo DecodeJoinReply(const std::uint8_t *data, std::size_t size, JoinReply &out) {
    out = JoinReply{};
    WireInfo info;
    BlitzReader in(data, size);
    RawLine first;
    in.ReadLine(first); // server.bb:174-175
    const std::string_view line = first.View();
    info.textChanged = first.cut;
    bool complete = !in.Short();
    out.slot = static_cast<std::uint8_t>(in.ReadByte());
    std::size_t more = 0;
    if (line == "KICK") { // the original has no byte behind it
        out.kind = JoinReply::Kind::Full;
        more = 5;
    } else if (StartsWith(line, "version")) { // server.bb:176, 187
        out.kind = JoinReply::Kind::WrongVersion;
        SetText(out.version, BlitzMid(line, 8), info);
        complete = !in.Short();
    } else {
        out.kind = JoinReply::Kind::Accepted;
        SetText(out.map, line, info);
        out.scareCooldown = in.ReadInt(); // server.bb:198
        complete = !in.Short();
        more = 5;
    }
    Trailer t;
    if (complete && ReadTrailer(in, more, t)) {
        out.ours = true;
        out.protocol = t.protocol;
        out.capabilities = t.capabilities;
        out.nonce = t.nonce;
        if (more != 0) {
            out.connection = static_cast<std::uint32_t>(in.ReadInt());
            out.newBalance = in.ReadByte() != 0;
        }
    }
    return Finish(in, info, complete);
}

std::size_t EncodeJoinReply(const JoinReply &reply, std::uint8_t *out, std::size_t capacity) {
    if (reply.kind == JoinReply::Kind::WrongVersion) {
        SearchReply version; // the trailer of a version answer is always the same one
        version.version = reply.version;
        version.ours = reply.ours;
        version.protocol = reply.protocol;
        version.capabilities = reply.capabilities;
        version.nonce = reply.nonce;
        return EncodeSearchReply(version, out, capacity);
    }
    BlitzWriter w(out, capacity);
    if (reply.kind == JoinReply::Kind::Full) {
        w.WriteLine("KICK"); // server.bb:846
        if (reply.ours) {
            w.WriteByte(0);
        }
    } else { // server.bb:840-842
        w.WriteLine(std::string_view(reply.map.s));
        w.WriteByte(reply.slot);
        w.WriteInt(reply.scareCooldown);
    }
    if (reply.ours) {
        WriteTrailer(w, {reply.protocol, reply.capabilities, reply.nonce});
        w.WriteInt(static_cast<std::int32_t>(reply.connection));
        w.WriteByte(reply.newBalance ? 1 : 0);
    }
    return w.Size();
}

WireInfo DecodeMapReply(const std::uint8_t *data, std::size_t size, MapReply &out) {
    out = MapReply{};
    WireInfo info;
    BlitzReader in(data, size);
    RawLine line;
    in.ReadLine(line); // server.bb:217
    info.textChanged = line.cut;
    out.same = line.View() == "1";
    if (!out.same) {
        SetText(out.map, line.View(), info);
    }
    return Finish(in, info, !in.Short());
}

std::size_t EncodeMapReply(const MapReply &reply, std::uint8_t *out, std::size_t capacity) {
    BlitzWriter w(out, capacity);
    w.WriteLine(reply.same ? std::string_view("1") : std::string_view(reply.map.s)); // server.bb:775-777
    return w.Size();
}

WireInfo DecodeSearchReply(const std::uint8_t *data, std::size_t size, SearchReply &out) {
    out = SearchReply{};
    WireInfo info;
    BlitzReader in(data, size);
    RawLine first;
    in.ReadLine(first);
    const std::string_view line = first.View();
    info.textChanged = first.cut;
    in.ReadByte();
    if (in.Short() || !StartsWith(line, "version")) {
        return Finish(in, info, false);
    }
    SetText(out.version, BlitzMid(line, 8), info);
    Trailer t;
    if (ReadTrailer(in, 3, t)) {
        const int players = in.ReadByte();
        const int slots = in.ReadByte();
        const std::size_t length = static_cast<std::size_t>(in.ReadByte());
        if (length < sizeof(out.name.s) && length <= in.Avail()) {
            out.ours = true;
            out.protocol = t.protocol;
            out.capabilities = t.capabilities;
            out.nonce = t.nonce;
            out.players = static_cast<std::uint8_t>(players);
            out.slots = static_cast<std::uint8_t>(slots);
            for (std::size_t i = 0; i < length; ++i) {
                const char c = static_cast<char>(in.ReadByte());
                // The text is shown in the list of games: no control characters from a stranger.
                const bool control = static_cast<unsigned char>(c) < 0x20 || c == 0x7F;
                info.textChanged = info.textChanged || control;
                out.name.s[i] = control ? ' ' : c;
            }
        }
    }
    return Finish(in, info, true);
}

std::size_t EncodeSearchReply(const SearchReply &reply, std::uint8_t *out, std::size_t capacity) {
    BlitzWriter w(out, capacity);
    if (reply.version.Empty()) {
        w.WriteLine("versionv4.1"); // server.bb:850
    } else {
        WriteText(w, "version", reply.version);
    }
    w.WriteByte(0); // giveID, not set at this point (server.bb:851)
    if (reply.ours) {
        WriteTrailer(w, {reply.protocol, reply.capabilities, reply.nonce});
        const std::size_t length = std::strlen(reply.name.s);
        w.WriteByte(reply.players);
        w.WriteByte(reply.slots);
        w.WriteByte(static_cast<std::int32_t>(length));
        w.WriteBytes(reply.name.s, length);
    }
    return w.Size();
}

WireInfo DecodeState(const std::uint8_t *data, std::size_t size, CloseRule rule, ServerState &out) {
    out = ServerState{};
    WireInfo info;
    BlitzReader in(data, size);
    out.messageId = in.ReadInt(); // server.bb:1406
    if ((out.messageId == kMsgClosed || out.messageId == kMsgKicked) &&
        (rule == CloseRule::Original || (in.Avail() == 0 && !in.Short()))) {
        out.kind = out.messageId == kMsgClosed ? ServerState::Kind::Closed : ServerState::Kind::Kicked;
        return Finish(in, info, !in.Short());
    }
    for (int i = 0; i < kMaxPlayers; ++i) { // server.bb:1417-1664
        const int marker = in.ReadByte();
        if (marker == 0) {
            out.players[i].present = false; // by place, while a player goes by the number in the message
            continue;
        }
        PlayerSnapshot nobody;
        const bool known = marker <= kMaxPlayers;
        info.badSlot = info.badSlot || !known;
        PlayerSnapshot &p = known ? out.players[marker - 1] : nobody;
        p.present = true;
        p.lastClientMessage = in.ReadInt();
        const int keys = in.ReadByte();
        p.keys = static_cast<std::uint8_t>(keys > 31 ? 31 : keys);
        p.playingAs = static_cast<std::uint8_t>(in.ReadByte());
        p.rights = static_cast<std::uint8_t>(in.ReadByte());
        p.dead = in.ReadByte() != 0;
        p.visibilityTimer = in.ReadInt();
        p.spookCount = in.ReadInt();
        p.act = static_cast<std::uint8_t>(in.ReadByte());
        ReadText(in, p.name, info);
        RawLine flying; // an integer that went through WriteLine (server.bb:945, 1433)
        in.ReadLine(flying);
        p.flying = BlitzInt(flying.View()) != 0;
        p.x = ReadFinite(in, info);
        p.y = ReadFinite(in, info);
        p.z = ReadFinite(in, info);
        p.yaw = ReadFinite(in, info);
    }
    out.lastSpook = in.ReadInt();
    const int announced = in.ReadByte();
    const bool complete = !in.Short();
    // Blitz goes on reading zeros past the end and ignores them, as their number 0 is never new (server.bb:1680). A
    // line that the end cuts in two is left out here: not confirmed, it comes again whole.
    for (int i = 0; i < announced; ++i) {
        ChatLine line;
        WireInfo text;
        line.id = in.ReadInt();
        ReadText(in, line.text, text);
        line.r = static_cast<std::uint8_t>(in.ReadByte());
        line.g = static_cast<std::uint8_t>(in.ReadByte());
        line.b = static_cast<std::uint8_t>(in.ReadByte());
        if (in.Short()) {
            info.chatOpen = true;
            break;
        }
        if (out.chatCount == kMaxChatPerState) {
            info.chatOpen = true;
            continue;
        }
        info.textChanged = info.textChanged || text.textChanged;
        out.chat[out.chatCount++] = line;
    }
    return Finish(in, info, complete);
}

std::size_t EncodeState(const ServerState &state, std::uint8_t *out, std::size_t capacity) {
    BlitzWriter w(out, capacity);
    if (state.kind != ServerState::Kind::State) {
        w.WriteInt(state.kind == ServerState::Kind::Closed ? kMsgClosed : kMsgKicked); // server.bb:494, 751
        return w.Size();
    }
    w.WriteInt(state.messageId);
    for (int j = 0; j < kMaxPlayers; ++j) { // server.bb:932-972
        const PlayerSnapshot &p = state.players[j];
        if (!p.present) {
            w.WriteByte(0);
            continue;
        }
        w.WriteByte(j + 1);
        w.WriteInt(p.lastClientMessage);
        w.WriteByte(p.keys);
        w.WriteByte(p.playingAs);
        w.WriteByte(p.rights);
        w.WriteByte(p.dead ? 1 : 0);
        w.WriteInt(p.visibilityTimer);
        w.WriteInt(p.spookCount);
        w.WriteByte(p.act);
        WriteText(w, "", p.name);
        w.WriteLine(p.flying ? 1 : 0);
        w.WriteFloat(p.x);
        w.WriteFloat(p.y);
        w.WriteFloat(p.z);
        w.WriteFloat(p.yaw);
    }
    w.WriteInt(state.lastSpook);

    // The count stands before the lines, so first see which ones fit.
    char raw[kMaxChatPerState][kMaxText];
    std::size_t length[kMaxChatPerState];
    std::size_t left = w.Left() > 0 ? w.Left() - 1 : 0;
    int count = 0;
    while (count < state.chatCount && count < kMaxChatPerState) {
        length[count] = Utf8To1252(state.chat[count].text.s, raw[count], sizeof(raw[count]));
        const std::size_t need = length[count] + 9;
        if (need > left) {
            break;
        }
        left -= need;
        ++count;
    }
    w.WriteByte(count);
    for (int i = 0; i < count; ++i) { // server.bb:981-989
        w.WriteInt(state.chat[i].id);
        w.WriteLine(std::string_view(raw[i], length[i]));
        w.WriteByte(state.chat[i].r);
        w.WriteByte(state.chat[i].g);
        w.WriteByte(state.chat[i].b);
    }
    return w.Size();
}

} // namespace net::classic
