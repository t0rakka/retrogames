#pragma once
#include "cpu.hpp"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <vector>
#include <bitset>
#include <span>
#include <set>
#include <string_view>

namespace neuro
{
namespace fs = std::filesystem;
constexpr int slotSize = 0x8fd;
// PAX filters its record table as the story progresses. The disk record,
// unlike the visible row and page number, is stable across visits.
struct Bulletin
{
    static constexpr int size = 43, messages = 21, articles = 20, count = messages + articles;
    struct Reply
    {
        std::string_view recipient, sender, text;
    };
    static constexpr Reply replies[] = {
        {"SEPPO", "Seppo", "Thank you for trying this remaster."},
        {"SEPPO", "Seppo", "Now keep playing it!"},
        {"T0RAKKA", "t0rakka", "I am busy fixing bugs in MANGO!"},
    };
    // Keep existing message and news bits in place. Each extra bit records a delivered reply.
    using History = std::bitset<count + std::size(replies)>;
    std::span<const Byte> payload;
    bool is_read = false;
    int id = -1;
};
using BoardHistory = std::set<unsigned>;
using SiteHistory = std::set<unsigned>;
using Note = std::array<std::string, 2>;
using Notebook = std::vector<Note>;

struct Drive
{
    fs::path directory;
    std::array<std::vector<Byte>, 4> disks, saves;
    std::array<Bulletin::History, 4> history{};
    std::array<Notebook, 4> notebooks;
    std::array<BoardHistory, 4> boards;
    std::array<SiteHistory, 4> sites;
    explicit Drive(fs::path directory = {}) : directory(directory)
    {
        for (int i = 0; i < 4; i++)
        {
            const auto path = fs::path(GAME_ROOT) / "data" / ("neuromancer" + std::to_string(i + 1) + ".d64");
            std::ifstream in(path, std::ios::binary);
            disks[i].resize(174848);
            if (!in.read(reinterpret_cast<char *>(disks[i].data()), disks[i].size()) || in.peek() != EOF ||
                disks[i][0x165dc] != '1' + i)
                throw std::runtime_error("Invalid disk " + path.string());
        }
        refreshSlots();
    }
    // Never replace a newer in-memory save with an older file after a failed write.
    std::array<bool, 4> localSave{}, localNotes{}, localHistory{};
    void refreshSlots()
    {
        for (int i = 0; i < 4; ++i)
            refreshSlot(i);
    }
    bool refreshSlot(int i)
    {
        auto &data = saves.at(i);
        if (directory.empty() || localSave[i])
            return !data.empty();
        std::ifstream save(file(i), std::ios::binary);
        data.resize(slotSize);
        if (!save.read(reinterpret_cast<char *>(data.data()), slotSize) || save.peek() != EOF)
        {
            data.clear();
            return false;
        }
        if (!localNotes[i])
            loadNotes(i);
        if (!localHistory[i])
            loadHistory(i);
        return true;
    }
    void loadNotes(int i)
    {
        notebooks[i].clear();
        std::ifstream notes(notesFile(i));
        std::string line;
        while (std::getline(notes, line))
        {
            if (line.empty() || line.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-+/ ") != line.npos)
                continue;
            auto split = line.find(' ');
            Note note{line.substr(0, split), split == line.npos ? "" : line.substr(split + 1)};
            if (!note[0].empty() && note[0].size() <= 24 && note[1].size() <= 24 &&
                note[1].find(' ') == line.npos)
                notebooks[i].push_back(note);
        }
    }
    void loadHistory(int i)
    {
        history[i].reset();
        boards[i].clear();
        sites[i].clear();
        std::ifstream flags(historyFile(i), std::ios::binary);
        // Legacy files contain only PAX bits. Database record IDs follow on separate lines.
        std::string bits;
        if (std::getline(flags, bits) && (bits.size() == Bulletin::messages ||
            bits.size() == Bulletin::count || bits.size() == Bulletin::History{}.size()) &&
            bits.find_first_not_of("01") == bits.npos)
        {
            history[i] = Bulletin::History(bits);
            unsigned id;
            while (flags >> id)
            {
                // A zero record address marks a terminal visit. Older board
                // records also prove that the player visited their database.
                sites[i].insert(id >> 16);
                if (id & 0xffff)
                    boards[i].insert(id);
            }
        }
    }
    std::string slotName(int i) const
    {
        const auto &save = saves.at(i);
        if (save.empty())
            return "Empty slot";
        std::string name;
        for (int j = 0; j < 8 && save[0x220 + j]; ++j)
            name += char(save[0x220 + j]);
        return name;
    }
    fs::path file(int i) const { return directory / ("slot" + std::to_string(i + 1) + ".sav"); }
    fs::path historyFile(int i) const { return directory / ("slot" + std::to_string(i + 1) + ".pax"); }
    fs::path notesFile(int i) const { return directory / ("slot" + std::to_string(i + 1) + ".notes"); }
    bool writeFile(const fs::path &path, const void *src, size_t length)
    {
        if (directory.empty())
            return false;
        std::error_code ec;
        fs::create_directories(directory, ec);
        auto tmp = path;
        tmp += ".tmp";
        std::ofstream out(tmp, std::ios::binary);
        out.write(static_cast<const char *>(src), length);
        out.close();
        if (!out)
            return false;
        fs::rename(tmp, path, ec);
        return !ec;
    }
    bool saveNotes(int slot, const Notebook &notes)
    {
        notebooks.at(slot) = notes;
        std::string data;
        for (const auto &note : notes)
        {
            data += note[0];
            if (!note[1].empty())
                data += ' ' + note[1];
            data += '\n';
        }
        localNotes[slot] = !writeFile(notesFile(slot), data.data(), data.size());
        return !localNotes[slot];
    }
    bool saveHistory(int i, Bulletin::History read, const BoardHistory &records, const SiteHistory &visited)
    {
        history[i] = read;
        boards[i] = records;
        sites[i] = visited;
        auto flags = read.to_string();
        for (auto block : visited)
            flags += '\n' + std::to_string(block << 16);
        for (auto id : records)
            flags += '\n' + std::to_string(id);
        localHistory[i] = !writeFile(historyFile(i), flags.data(), flags.size());
        return !localHistory[i];
    }
    bool save(int i, const Byte *src)
    {
        saves[i].assign(src, src + slotSize);
        localSave[i] = !writeFile(file(i), src, slotSize);
        return !localSave[i];
    }
    static int offset(int track, int sector)
    {
        if (track < 1 || track > 35)
            throw std::runtime_error("Invalid track");
        auto count = [](int t) { return t <= 17 ? 21 : t <= 24 ? 19 : t <= 30 ? 18 : 17; };
        if (sector < 0 || sector >= count(track))
            throw std::runtime_error("Invalid sector");
        for (int i = 1; i < track; i++)
            sector += count(i);
        return sector * 256;
    }
    void load(int side, int track, int sector, Byte *dest, int capacity) const
    {
        const auto &disk = disks.at(side - 1);
        int start = offset(track, sector);
        int size = disk[start] | disk[start + 1] << 8;
        if (!size || size > capacity)
            throw std::runtime_error("Invalid block length");
        const int bam = offset(18, 0);
        int pos = start + 2;
        for (int i = 0; i < size; i++)
        {
            if (pos == bam)
                pos += 256;
            dest[i] = disk.at(pos++);
        }
    }
};

struct Game : Cpu
{
    Drive *drive;
    int activeSlot = -1;
    Bulletin::History readMessages;
    Notebook notes;
    BoardHistory readBoards;
    SiteHistory visitedSites;
    // The flight map and the disk loader use the same site index. The
    // database header's internal ID diverges from it after site 27.
    static constexpr int siteCount = 38;
    unsigned siteBlock(int i) const { return (unsigned(m[0xff00 + i]) << 8) | m[0xff28 + i]; }
    unsigned databaseBlock = 0;
    // The overlay filters its record pointers and displays ten at a time.
    // Key by disk block and original record address, independent of page and access level.
    unsigned boardRecord(int index) const
    {
        if (!databaseBlock || index < 0 || index >= m[0x7f3d] || index >= 32)
            return 0;
        int ptr = 0x7f3e + 2 * index;
        unsigned address = m[ptr] | (m[ptr + 1] << 8);
        return (databaseBlock << 16) | address;
    }
    // News and messages use parallel overlays with separate filtered pointer tables.
    Bulletin bulletin(int index, bool news = false) const
    {
        int table = news ? 0x1336 : 0x1636;
        int first = news ? 0x13e9 : 0x16e9;
        int count = news ? Bulletin::articles : Bulletin::messages;
        if (index < 0 || index >= m[table - 5] || index >= count)
            return {};
        int ptr = table + 2 * index;
        int address = m[ptr] | (m[ptr + 1] << 8);
        int delta = address - first;
        if (delta < 0 || delta >= count * Bulletin::size || delta % Bulletin::size)
            return {};
        int id = delta / Bulletin::size + (news ? Bulletin::messages : 0);
        return {std::span(m).subspan(address, Bulletin::size), readMessages[id], id};
    }
    void restoreHistory(int slot)
    {
        activeSlot = slot;
        readMessages = drive->history.at(slot);
        notes = drive->notebooks.at(slot);
        readBoards = drive->boards.at(slot);
        visitedSites = drive->sites.at(slot);
    }
    void openBulletin(int index, bool news = false)
    {
        auto item = bulletin(index, news);
        if (item.payload.empty() || item.is_read)
            return;
        remember(item.id);
    }
    void remember(int id)
    {
        readMessages.set(id);
        persistHistory();
    }
    void persistHistory()
    {
        if (activeSlot >= 0 && !drive->saveHistory(activeSlot, readMessages, readBoards, visitedSites))
            message = "Read history saved in memory only";
    }
    int pendingReply = -1;
    const Bulletin::Reply *incoming = nullptr;
    bool composing() const
    {
        return m[0x6a] == 2 && indirect(0x6d) == 0x774d && indirect(0x6f) == 0x1a72;
    }
    void addressMessage()
    {
        // The editor reuses the 12-character recipient buffer for the message body.
        pendingReply = -1;
        std::string_view name(reinterpret_cast<const char *>(m.data() + 0x200), 12);
        name = name.substr(0, name.find('\0'));
        for (int i = 0; i < int(std::size(Bulletin::replies)); ++i)
            if (name == Bulletin::replies[i].recipient && !readMessages[Bulletin::count + i])
            {
                pendingReply = i;
                break;
            }
    }
    int side = 1;
    int room = -1;
    std::array<Byte, 6400> scenery{};
    std::array<Byte, 5120> arena{};
    unsigned ticks = 0;
    unsigned sequencerFrame = 0;
    Byte chessVersion = 0;
    int chessWinningRolls(int rank) const
    {
        // The tournament compares an eight-bit roll to an inclusive threshold.
        // Morphy has no entry in the eight-player table.
        if (rank == 8)
            return chessVersion >= 4 ? 64 : 32;
        return std::min(256, m[0x12b8 + rank] + 1 + (chessVersion >= 4 ? 64 : 0));
    }
    bool emptyRom = false;
    bool fighting = false;
    bool returningFromNet = false;
    unsigned flatlineStart = 0;
    // Mouse-only command IDs, outside the game's ASCII keyboard range.
    static constexpr int programKey = 0x80, skillKey = programKey + 32, pageKey = skillKey + 16, pageSize = 10;
    Byte combatCommand = 0, quickKey = 0;
    int quickPage = 0;
    Byte debugOffset = 0, combatOffset = 0, eraseOffset = 0;
    std::string_view programNotice;
    unsigned noticeTick = 0;
    std::array<std::string, 4> probeReport;
    unsigned probeTick = 0;
    bool noHealthLoss = false;
    bool fast = true;
    std::array<std::array<Byte, 48>, 2> bands{};
    std::string message;
    Byte key = 255, joy = 255;
    int px = -1, py = 0;
    // $c188 records a visit, not whether the woman is still in the alley.
    // Use its spare bits only in the save image, keeping the original slot size.
    static constexpr Byte alleySaved = 0x80, alleyAbsent = 0x40;
    void restoreSlot(int slot)
    {
        const auto &saved = drive->saves.at(slot);
        std::copy(saved.begin(), saved.end(), m.begin() + 0xc100);
        restoreHistory(slot);
        // Older saves cannot distinguish a dismissal from a first encounter.
        // Prefer restoring the encounter when the visit flag was set.
        if (m[0xc330] == 25 && m[0xc188] == 1 && !m[0xc160])
            m[0xc188] |= alleySaved;
    }

    explicit Game(Drive &drive, std::string name = "Case", int slot = -1, bool fast = true) : drive(&drive)
    {
        m[1] = 0x35;
        m[0x10016] = 0x18;
        m[0x10011] = 0x27;
        m[0x10d00] = 3;
        constexpr int initial[][3] = {{1, 2, 0x4300}, {6, 19, 0xfe00}, {3, 10, 0xb800}, {3, 19, 0xc700},
                                      {4, 1, 0xc100}, {3, 9, 0x380},   {13, 0, 0xa400}, {32, 10, 0x8400}};
        for (auto [t, s, dest] : initial)
            drive.load(1, t, s, m.data() + dest, 65536 - dest);
        if (slot >= 0)
        {
            const auto &saved = drive.saves.at(slot);
            if (saved.empty())
                throw std::runtime_error("Empty save slot");
            restoreSlot(slot);
        }
        else
        {
            name = name.substr(0, 8);
            for (size_t i = 0; i < name.size(); i++)
                m[0xc320 + i] = Byte(name[i]);
            m[0xc320 + name.size()] = 0;
        }
        m[0x7f8] = 14;
        m[0x7f9] = 15;
        speed(fast);
    }
    void speed(bool enabled)
    {
        fast = enabled;
        // Room update interval and three menu highlight delays, in 50 Hz ticks.
        m[0x48db] = fast ? 3 : 7;
        for (int i : {0x5880, 0x5888, 0x5890})
            m[i] = fast ? 1 : 6;
    }

    int credits(int address) const
    {
        return m[address] | (m[address + 1] << 8) | (m[address + 2] << 16);
    }
    int cash() const { return credits(0xc33a); }
    int bank() const { return credits(0xc33d); }
    int outstandingFine() const { return m[0xc190] | (m[0xc191] << 8); }

    static bool skillChip(int item) { return item >= 0x43 && item < 0x53; }
    int installedLevel(int item) const
    {
        // Skill chips map directly to the 16 zero-based levels. $ff means absent.
        return skillChip(item) ? Byte(m[0xc300 + item - 0x43] + 1) : 0;
    }

    void transfer(bool write)
    {
        side = a & 15;
        const int dest = indirect(0xfe);
        constexpr int slots[][2] = {{4, 7}, {4, 16}, {5, 4}, {5, 13}};
        int slot = -1;
        for (int i = 0; i < 4; i++)
            if (side == 1 && x == slots[i][0] && y == slots[i][1])
                slot = i;
        if (write)
        {
            if (slot < 0 || dest != 0xc100 || indirect(0xfc) != dest + slotSize)
                throw std::runtime_error("Invalid save");
            std::array<Byte, slotSize> image;
            std::copy_n(m.data() + dest, slotSize, image.begin());
            if (room == 25)
                image[0x88] |= alleySaved | (m[3] == 255 ? alleyAbsent : 0);
            bool saved = drive->save(slot, image.data());
            activeSlot = saved ? slot : -1;
            drive->history[slot] = readMessages;
            drive->boards[slot] = readBoards;
            drive->sites[slot] = visitedSites;
            drive->notebooks[slot] = notes;
            bool notesSaved = saved && drive->saveNotes(slot, notes);
            bool historySaved = saved && drive->saveHistory(slot, readMessages, readBoards, visitedSites);
            message = !saved          ? "Saved in memory only"
                      : !notesSaved   ? "Notes saved in memory only"
                      : !historySaved ? "Read history saved in memory only"
                                      : "Saved slot " + std::to_string(slot + 1);
        }
        else if (slot >= 0)
        {
            if (!drive->refreshSlot(slot))
            {
                message = "Empty slot";
                ret();
                pc = 0x51e0;
                return;
            }
            if (dest != 0xc100)
                throw std::runtime_error("Invalid save address");
            restoreSlot(slot);
        }
        else
        {
            drive->load(side, x, y, m.data() + dest, 65536 - dest);
            if (side == 4 && dest == 0x1000)
                databaseBlock = (unsigned(x) << 8) | y;
        }
        m[0xbc] = '0' + side;
        carry(false);
        ret();
    }
    bool epilogue = false;
    // Keep the last complete page while the original software scroll copies
    // individual scanlines. The framebuffer is unreadable mid-copy.
    std::array<Byte, 4 * 320> endingLines{};
    bool hasJack() const
    {
        if (room < 0 || m[0xc347])
            return false;
        // Comlink scans this zero-terminated list of room services at $6de9.
        for (int i = 0; i < 256 && m[0xf027 + i]; ++i)
            if (m[0xf027 + i] == 2)
                return true;
        return false;
    }
    bool hasExit(int dir) const
    {
        return dir >= 0 && dir < 4 && room >= 0 && !m[0xc347] && m[Word(indirect(0x51) + 4 + dir)] != 255 &&
               m[0xf019 + 4 * dir] && m[0xf01a + 4 * dir];
    }
    bool ended() const { return pc == 0x191a && m[0xc347] && m[0x191a] == 0x4c; }
    // Pause at the reply selector after the script has finished painting its bubble.
    int reply = 0;
    bool choice() const { return pc == 0xbc7f && m[pc] == 0xa5 && m[pc + 1] == 0x3f && m[0xbcd8]; }
    int replyCount() const { return choice() ? m[0xbcd8] : 0; }
    // Let the script expand names and variables and update its text pointers.
    // Called on a snapshot for previews and on the live game for confirmation.
    void decodeReply(int index)
    {
        if (!choice() || index < 0 || index >= replyCount() || index == m[0xbcd7])
            return;
        pc = 0xbc5a;
        m[0xbcd7] = Byte(index - 1);
        joy = key = 255;
        m[0x3f] = 1;
        for (int tick = 0; tick < 32 && !choice(); ++tick)
            frame();
    }
    void confirmReply()
    {
        if (!choice())
            return;
        decodeReply(reply);
        if (!choice())
            return;
        m[0x3d] = 1; // Fire latch. Resume the original selection and response logic.
        pc = 0xbc83;
        key = joy = 255;
    }
    bool walking() const
    {
        int dir = m[0x5adb];
        return dir < 4 && !page() && !choice() && !m[0x6a] && m[0xc331 + m[0x5ade + dir]] != m[0xf013 + dir];
    }
    bool cyberspace() const
    {
        // Cryptology temporarily replaces the deck overlay with the skill editor.
        return !epilogue && m[0xc347] == 1 && indirect(0x6b) == 0x750e &&
               (m[0x7403] == 1 || m[0x7403] == 3);
    }
    bool iceActive() const
    {
        // Declining database entry resumes flight with $fd instead of the initial $ff.
        return m[0xfa0b] == 0 && m[0x1d29] == 0xad;
    }
    bool inCombat() const { return fighting || iceActive(); }
    bool combatSoftware(int slot, bool ai) const
    {
        int id = m[0xc380 + slot * 4];
        if (id > 28)
            return false;
        int action = m[0xff78 + id];
        if (!ai)
            return (action & 0x30) == 0x20 && (action & 15);
        // The AI program handler at $1027 consumes only the matching program.
        return action == 0x20 && ((id == 25 && m[0xfa15] == 9) ||   // BattleChess
                                  (id == 27 && m[0xfa15] == 3) ||   // Hemlock
                                  (id == 28 && m[0xfa15] == 11));   // Kuang Eleven
    }
    bool combatSkill(int skill) const
    {
        if (!fighting || m[0xc300 + skill] == 0xff)
            return false;
        int weakness = m[indirect(0x48) + 7];
        switch (skill)
        {
        case 6: // Evasion cannot escape the final encounter.
            return m[0xfa15] != 11;
        case 10: // Psychoanalysis
            return !m[0xfa11] && weakness != 0xff;
        case 14: // Zen restores Constitution once per skill level.
            return m[0xc14c] <= m[0xc30e] &&
                   (m[0xc32e] + 256 * m[0xc32f] < m[0xc32b] + 256 * m[0xc32c]);
        case 9:  // Logic
        case 11: // Phenomenology
        case 12: // Philosophy
        case 13: // Sophistry
            return (m[0xfa11] || weakness == skill) && m[0xc13e + skill] < 4;
        default:
            return false;
        }
    }
    std::string_view itemName(int id) const
    {
        // The deck uses a zero-terminated name table at $b800.
        auto names = std::string_view(reinterpret_cast<const char *>(m.data() + 0xb800), 768);
        while (id--)
        {
            auto end = names.find('\0');
            if (end == names.npos)
                return {};
            names.remove_prefix(end + 1);
        }
        return names.substr(0, names.find('\0'));
    }
    bool combatProgram() const
    {
        return cyberspace() && inCombat() && m[0xfa08] && m[0x51d5] == 2 &&
               m[0x51d6] == 8 && m[0x51d7] == 27 && m[0x51da] == 16 && !page();
    }
    // Action 7 opens a second window. The menu stack is popped before
    // confirmation and name entry, but the disk window stays open.
    bool diskOpen() const
    {
        if (cyberspace())
            return m[0x51d5] == 2 && !m[0x51d6] && m[0x51d7] == 15 && m[0x51da] == 16;
        return !m[0xc347] && indirect(0x6b) == 0xfecc && m[0x4868] == 7 && m[0x51d5] == 2;
    }
    bool diskSlots() const
    {
        return diskOpen() && m[0x6a] == 1 && indirect(0x6d) == 0x72ed;
    }
    bool loadingSlot() const { return diskSlots() && m[0x729a] == 2; }
    bool newGameDialog() const
    {
        return diskOpen() && !m[0x6a] && m[0x72d1] == 0xa5 && m[0x72d2] == 0xbf;
    }
    bool editingLine() const
    {
        if (pc >= 0x5720 && pc <= 0x5725)
            return true;
        // After drawing the caret, the editor calls the shared key-release
        // wait. It pushes A above the return address ($5720) on the stack.
        return pc >= 0x593e && pc <= 0x5942 && m[0x100 + Byte(s + 2)] == 0x20 &&
               m[0x100 + Byte(s + 3)] == 0x57;
    }
    // The Panther Moderns overlay has its own message editor and Y/N loop.
    // Other databases load unrelated code at the same addresses.
    bool boardEditor() const
    {
        return databaseOpen() && indirect(0x6d) == 0x1033 && m[0x118c] == 0xa5 && m[0x118d] == 0x40 &&
               m[0x124f] == 0xa5 && m[0x1250] == 0x40;
    }
    bool editingBoardMessage() const
    {
        return pc >= 0x118c && pc <= 0x1199 && boardEditor();
    }
    bool confirmingBoardMessage() const
    {
        return pc >= 0x124f && pc <= 0x1257 && boardEditor();
    }
    bool mindprobe() const
    {
        return databaseOpen() && m[0x1000] == 5 && m[0x12b7] == 0xa5 && m[0x12b8] == 0x40 &&
               m[0x137a] == 0xa5 && m[0x137b] == 0x40;
    }
    bool editingMindprobe() const
    {
        return pc >= 0x12b7 && pc <= 0x12c4 && mindprobe();
    }
    bool confirmingMindprobe() const
    {
        return pc >= 0x137a && pc <= 0x1383 && mindprobe();
    }
    bool editingMessage() const { return pc >= 0x1199 && pc <= 0x119e && composing(); }
    bool confirmingNewGame() const { return newGameDialog() && pc >= 0x6931 && pc <= 0x6943; }
    bool databaseOpen() const
    {
        // Comlink and post-ICE access share the same terminal overlay.
        return m[0x7403] == 2 && (m[0xc347] == 2 || m[0xc347] == 1);
    }
    bool tacticalPolice() const
    {
        return databaseOpen() && m[0x1000] == 9 && indirect(0x6d) == 0x1061;
    }
    bool canEditWarrant() const { return tacticalPolice() && m[0x77bd] == 1; }
    bool page() const { return pc >= 0x5933 && pc < 0x593d; }
    bool menu() const { return pc >= 0x57e7 && pc <= 0x589d; }
    int translated(int budget);

    void pointerInput()
    {
        m[0x10c00] = joy;
        if (px >= 0 && m[0x9c])
        {
            x = std::min(px, 159);
            y = std::clamp(py, std::min(191, int(m[0xab])), 191);
            px = -1;
        }
        m[0x3f] = (joy & 15) == 15;
        if (!(joy & 1) && y != m[0xab])
            --y;
        if (!(joy & 2) && y != 191)
            ++y;
        if (!(joy & 4) && x)
            --x;
        if (!(joy & 8) && x != 159)
            ++x;
        carry(joy & 16);
        m[0x3b] = a = nz((joy & 16) != 0);
        ret();
    }

    void walkingDirection()
    {
        constexpr Byte keys[] = {'O', ':', 'L', 'K'};
        constexpr Byte masks[] = {1, 8, 2, 4};
        Byte direction = 255;
        for (Byte i = 0; i < 4; ++i)
            if (m[0x40] == keys[i])
                direction = i;
        if (direction == 255 && !m[0x9c])
            for (Byte i : {1, 3, 2, 0})
                if (!(m[0x10c00] & masks[i]))
                    direction = i;
        m[0x5ada] = a = nz(direction);
        ret();
    }

    // The torso and legs use separate zero-terminated animation cycles.
    // Restart the animation on a turn so a tap never commits to a full stride.
    void walk()
    {
        auto &direction = m[0x5adb];
        if (fast && direction != m[0x5ada])
            m[0x5adc] = m[0x5add] = 0;
        if (!m[0x5adc] && !m[0x5add])
            direction = m[0x5ada];
        x = direction;
        if (m[2] & 128)
        {
            pc = 0x59ec;
            return;
        } // Room entry placement.
        if (x == 255)
        {
            pc = 0x59e1;
            return;
        }
        y = m[0x5ade + x];
        auto &coordinate = m[0xc331 + y];
        bool atWall = coordinate == m[0xf013 + x];
        for (int step = 0; step < (fast ? 3 : 1) && coordinate != m[0xf013 + x]; ++step)
            coordinate += m[0x5ae2 + x];
        for (int part = 0; part < 2; part++)
        {
            int table = (part ? 0x5afa : 0x5ae6) + 2 * x;
            int pointer = 0x42 + 2 * part;
            m[pointer] = m[table];
            m[pointer + 1] = m[table + 1];
            auto &phase = m[0x5adc + part];
            auto frames = indirect(pointer);
            m[2 + 4 * part] = m[Word(frames + phase)];
            y = ++phase;
            if (!m[Word(frames + phase)])
                phase = 0;
        }
        carry(false);
        if (atWall)
        {
            // After updating sprite positions, check the door on this wall.
            push(0x59);
            push(0x8d);
        }
        // Dispatch the existing footstep event every fourth leg frame.
        a = nz(y & 3);
        pc = a ? 0x59e1 : 0x59d8;
    }

    void tryExit()
    {
        m[0x5adc] = m[0x5add] = 0;
        y = x + 4;
        a = m[Word(indirect(0x51) + y)];
        cmp(a, 255);
        if (a == 255)
            return ret();
        m[0x5a95] = a;
        x *= 4;
        // Exit rectangles are relative to each wall. Unsigned subtraction
        // rejects positions before the start as well as beyond the end.
        for (int axis = 0; axis < 2; ++axis)
        {
            a = m[0xc331 + axis] - m[0xf017 + x + axis];
            cmp(a, m[0xf019 + x + axis]);
            if (p & 1)
                return ret();
        }
        m[0xc330] = m[0x5a95];
        m[0x59ed] = a = nz(x ^ 8);
        push(0x5a);
        push(0xa1);
        pc = 0x6158;
    }

    void frame()
    {
        if (ended() || choice())
            return;
        if (cyberspace())
            returningFromNet = true;
        if (!probeReport[0].empty() && (!cyberspace() || !inCombat() || ticks - probeTick >= 250))
            probeReport = {};
        if (!cyberspace() || ticks - noticeTick >= 90)
            programNotice = {};
        bool slotsOpen = diskSlots();
        ++ticks;
        raster(22, 160);
        if (!choice())
            raster(182, 152);
        // $fb00 is the combat result. The disconnect loader overwrites it
        // before the clinic is ready, so latch the fatal hit until room unpack.
        if (!flatlineStart && m[0xc347] == 1 && m[0x7403] == 1 && m[0xfb00] == 0xfd)
            flatlineStart = ticks;
        if (combatCommand && (!cyberspace() || !inCombat() || m[0xfb00] >= 0x80 || page() || m[0x6a]))
            combatCommand = 0;
        if (!slotsOpen && diskSlots())
            drive->refreshSlots();
    }
    void raster(int first, int lines)
    {
        if (!(p & 4))
        {
            push(pc >> 8);
            push(pc);
            push(p);
            p |= 4;
            m[0x10019] = 1;
            pc = m[65534] | m[65535] << 8;
        }
        // The PAX and database text scroller copies the whole bitmap repeatedly before
        // accepting input. Give it extra CPU time without advancing the clock.
        const bool scroll = fast && (databaseOpen() ||
                                     (!m[0xc347] && indirect(0xab) == 0x0100 && indirect(0x6d) == 0x774d));
        for (int line = first; line < first + lines; line++)
        {
            // Accelerate the overlay's bitmap window outline, never the combat clock.
            bool outline = fast && pc >= 0x4ff5 && pc < 0x5034 && cyberspace();
            bool disconnect = fast && returningFromNet && !m[0xc347] && m[0x7403] == 255 && !flatlineStart;
            bool boost = disconnect || outline || (scroll && pc >= 0x536c && pc < 0x55cc);
            const int budget = boost ? 9000 : fast ? 90 : 18;
            for (int i = 0; i < budget; i++)
            {
                m[0x10012] = line % 312;
                switch (pc)
                {
                case 0x1940: // Program damage normally clamps HP without setting the win flag.
                    if (fighting && cyberspace() && m[pc] == 0xb0 && m[0xfb00] < 0x80 &&
                        (!(p & 1) || (!m[0xfa04] && !m[0xfa05])))
                    {
                        m[0xfb00] = 0xfe;
                        carry(false); // Keep the original clamp and hit feedback.
                    }
                    break;
                case 0xe26f: // Skill damage branches past victory on no borrow, including an exact hit.
                    if (fighting && cyberspace() && m[pc] == 0xb0 && !m[0xfa04] && !m[0xfa05])
                        carry(false);
                    break;
                case 0x1a21: // ICE and AI share this Constitution subtraction after shield damage.
                    if (noHealthLoss && cyberspace() && m[pc] == 0x38 && m[pc + 1] == 0xad &&
                        m[pc + 2] == 0x2e && m[pc + 3] == 0xc3)
                    {
                        pc = 0x1a60; // Keep hit feedback, skip damage and the lethal branch.
                        continue;
                    }
                    break;
                case 0xbb32: // Periodic drain. Healing takes a separate path.
                    if (noHealthLoss)
                    {
                        pc = 0xbb3d; // X/Y still contain the current Constitution.
                        continue;
                    }
                    break;
                case 0x483e:
                    // Booting from a cyberspace save returns through both the disconnect
                    // and startup paths. Only install the base room menu once.
                    if (!m[0x6a] && indirect(0x6b) == 0xfecc)
                    {
                        pc = 0x4845;
                        continue;
                    }
                    break;
                case 0x4354: // Supply the Skills selection to the normal AI battle loop.
                    if (quickKey >= skillKey && cyberspace() && fighting)
                    {
                        int skill = quickKey - skillKey;
                        quickKey = 0;
                        if (combatSkill(skill))
                        {
                            m[0xc144] = skill;
                            m[0xc145] = m[0xc300 + skill];
                        }
                        ret();
                        continue;
                    }
                    break;
                case 0x6958: // Return the chosen record to Software's normal dispatch routine.
                    if (quickKey >= programKey && quickKey < skillKey && m[0x101 + s] == 0xc0 && m[0x102 + s] == 0x6e &&
                        cyberspace() && inCombat())
                    {
                        m[0xc1c4] = 1;
                        m[0xbf] = 0;
                        a = nz(quickKey - programKey);
                        x = 0;
                        quickKey = 0;
                        carry(false);
                        ret();
                        continue;
                    }
                    break;
                case 0xe0ab: // Combat polls the action bar only between program executions.
                    quickKey = 0;
                    if (combatCommand && cyberspace() && inCombat() && !m[0x6a])
                    {
                        if (combatCommand >= programKey)
                        {
                            quickKey = combatCommand;
                            m[0x40] = quickKey >= skillKey ? 'S' : 'I';
                        }
                        else
                            m[0x40] = combatCommand;
                        combatCommand = 0;
                    }
                    break;
                case 0x4396: // Show short program notices without stopping for Space.
                    if (fast && cyberspace() && m[0x51d5] == 2 && m[0x51d6] == 8 && m[0x51d7] == 27)
                    {
                        int caller = m[0x101 + s] | (m[0x102 + s] << 8);
                        // Probe reveals successive fields according to the installed version.
                        // Collect only the pages that the program actually produced.
                        if (m[0xfa2b] == 12 && (caller == 0x112e || caller == 0x1161 ||
                                                caller == 0x1196 || caller == 0x11d4))
                        {
                            int db = indirect(0x48);
                            auto name = [&](int pos, int length) {
                                std::string value(reinterpret_cast<const char *>(m.data() + db + pos), length);
                                value = value.substr(0, value.find('\0'));
                                value.resize(value.find_last_not_of(' ') + 1);
                                return value;
                            };
                            if (caller == 0x112e)
                            {
                                probeReport = {};
                                probeReport[0] = name(25, 16) + "   Lv " + std::to_string(m[db + 3] + 1);
                            }
                            else if (caller == 0x1161)
                                probeReport[1] = "ICE strength   " + std::to_string(m[0xfa04] + 256 * m[0xfa05]);
                            else if (caller == 0x1196)
                                probeReport[2] = "AI   " + name(13, 11);
                            else if (m[db + 13] != 'n')
                                probeReport[3] = "AI strength   " + std::to_string(m[db + 8] + 256 * m[db + 9]);
                            probeTick = ticks;
                            ret();
                            continue;
                        }
                        if (caller == 0x13f5 || caller == 0x14f7 || caller == 0x15de)
                        {
                            if (caller == 0x14f7)
                                programNotice = m[0xfa2c] ? "EasyRider ON" : "EasyRider OFF";
                            else
                                programNotice = caller == 0x13f5 ? "Unable to run" : "No ICE";
                            noticeTick = ticks;
                            ret();
                            continue;
                        }
                    }
                    break;
                case 0x4bdc: // Simulated Comlink delays
                    // The native renderer holds the last flight frame while the room
                    // unpacks. Keep the four color fills but skip their invisible waits.
                    if (disconnect)
                    {
                        int caller = m[0x101 + s] | (m[0x102 + s] << 8);
                        if (caller == 0x809d || caller == 0x80a7 || caller == 0x80b1 || caller == 0x74fc)
                        {
                            ret();
                            continue;
                        }
                    }
                    // The original menu blinks and VIC screen shake block keyboard
                    // polling even though neither is drawn by the native renderer.
                    if (fast && cyberspace())
                    {
                        int caller = m[0x101 + s] | (m[0x102 + s] << 8);
                        // Native flight hides the portrait wipe and bitmap fade.
                        // Preserve the AI dialogue and the flatline sequence.
                        int parent = m[0x103 + s] | (m[0x104 + s] << 8);
                        bool victory = m[0xfb00] == 0xfe;
                        bool fade = !flatlineStart &&
                                    ((caller == 0x1c39 && parent == 0x1837 && victory) ||
                                     ((caller == 0x1ccf || caller == 0x1cfa) &&
                                      (parent == 0x1747 || parent == 0x1854 || (parent == 0x184e && victory))));
                        if (fade || caller == 0x5883 || caller == 0x588b || caller == 0x5893 ||
                            caller == 0x1bdf)
                        {
                            ret();
                            continue;
                        }
                    }
                    // Bank Gemeinschaft's Funds Transfer calls this delay before
                    // applying the debit and credit. Skip only the simulated wait.
                    if (fast && databaseOpen() && y == 180 && m[0x1000] == 0x12 &&
                        indirect(0x6d) == 0x1062 && m[0x124d] == 0xa0 && m[0x124e] == 180)
                    {
                        ret();
                        continue;
                    }
                    // Show every fourth Sequencer animation frame at the original 25 fps.
                    if (fast && databaseOpen() && y == 2 && m[0x101 + s] == 0x76 &&
                        m[0x102 + s] == 0x83 && (++sequencerFrame % 4) != 0)
                    {
                        ret();
                        continue;
                    }
                    if (fast && databaseOpen() && y == 180 && m[0x6a] == 2 &&
                        indirect(0x6f) == 0x127c && m[0x12bf] == 0x20)
                    {
                        // SEA calls the delay before checking the chip, then tail-calls
                        // it with either result. Preserve the original skill check.
                        int caller = m[0x101 + s] | (m[0x102 + s] << 8);
                        if (caller == 0x12c1)
                        {
                            ret();
                            continue;
                        }
                        if (caller == 0x79e3)
                        {
                            m[0x3d] = 0;
                            pc = 0x5933;
                            continue;
                        }
                    }
                    if (fast && databaseOpen() && y == 120 && m[0x102 + s] == 0x7b)
                    {
                        if (m[0x101 + s] == 0x34)
                        {
                            ret(); // Skip the simulated transmission delay.
                            continue;
                        }
                        if (m[0x101 + s] == 0x7f)
                        {
                            // Keep the actual result (including failures) until acknowledged.
                            m[0x3d] = 0;
                            pc = 0x5933;
                            continue;
                        }
                    }
                    break;
                case 0x6996: // Start scanning the deck. More also comes here on wraparound.
                case 0x6a88: // Page built, just before the picker reads input.
                    if (m[0xc1c4] == 1 && m[0x6ad3] == 4)
                    {
                        int caller = m[0x101 + s] | (m[0x102 + s] << 8);
                        bool debug = caller == 0x7621 && m[0x7403] == 3;
                        bool combat = caller == 0x6ec0 && cyberspace() && inCombat();
                        bool erase = caller == 0x6ee6;
                        if (!debug && !combat && !erase)
                            break;
                        Byte &offset = erase ? eraseOffset : debug ? debugOffset : combatOffset;
                        if (pc == 0x6a88)
                        {
                            // Count installed programs, not empty slots between them.
                            offset = 0;
                            for (int i = 0; i < m[0x6ad6] && i < 32 && m[0x6ad4]; ++i)
                                offset += m[0xc380 + 4 * i] != 0xff;
                        }
                        else if (!m[0x6a3f] && offset)
                        {
                            // Erasing the only row on the last page leaves the previous page visible.
                            int count = m[0x6ae0];
                            if (erase && count && offset >= count)
                                offset = (count - 1) / 4 * 4;
                            if (!offset || offset >= count)
                                break;
                            int slot = 0;
                            for (int skip = offset; skip && slot < 32; ++slot)
                                skip -= m[0xc380 + 4 * slot] != 0xff;
                            if (slot < 32)
                            {
                                m[0x6ad5] = slot;
                                pc = 0x699b; // Rebuild the live selection table.
                                continue;
                            }
                        }
                    }
                    break;
                case 0x6f1e: // Implanting a spare would reset an existing skill to level one.
                    if (installedLevel(m[indirect(0x46)]))
                    {
                        x = 0;
                        pc = 0x6f46; // Normal item feedback without consuming the chip.
                        continue;
                    }
                    break;
                case 0x6613: // Scripted room transfer
                    if ((room == 6 && indirect(0x66) == 0xf038 && m[0xf039] == 14) ||
                        (room == 45 && indirect(0x66) == 0xf092 && m[0xf093] == 44))
                    {
                        // The Cheap Hotel and Matrix Restaurant evictions replace the last text page.
                        // Execute the first PLA and resume at the second after Space or a click.
                        step();
                        push(0x66);
                        push(0x13);
                        m[0x3d] = 0;
                        pc = 0x5933;
                        continue;
                    }
                    break;
                case 0x57a6: // Enter with an empty New Game field uses the title screen default.
                    if (newGameDialog() && !m[0x53])
                    {
                        std::copy_n("Case", 4, m.data() + 0x200);
                        m[0x53] = 4;
                    }
                    break;
                case 0xc005: // The disk menu accepted a new character, leaving the old save intact.
                    if (newGameDialog())
                    {
                        activeSlot = -1;
                        readMessages.reset();
                        readBoards.clear();
                        visitedSites.clear();
                        notes.clear();
                        message.clear();
                    }
                    break;
                case 0x497a: // With no ROM installed the original just plays a sound.
                    if (!m[0xc175] && m[0x4868] == 6 && !m[0xc347])
                    {
                        emptyRom = true;
                        m[0x3d] = 0;
                        pc = 0x5933; // Use the game's normal click / Space wait and return.
                        continue;
                    }
                    break;
                case 0x4864: // Back from the selected action.
                    emptyRom = false;
                    break;
                case 0x1225: // WCC result after the game's random roll in A.
                    if (databaseOpen() && m[0x1000] == 3 && m[pc] == 0xe0 && m[pc + 1] == 2 &&
                        m[0x1229] == 0xdd && m[0x122a] == 0xb8 && m[0x122b] == 0x12)
                    {
                        // Resume at the original win/loss messages, promotion and payout.
                        pc = x <= 8 && a < chessWinningRolls(x) ? 0x1243 : 0x1230;
                        continue;
                    }
                    break;
                case 0x12d8: // WCC upload picker
                case 0x12ed: // WCC compares the selected program ID with BattleChess.
                    if (!databaseOpen() || m[0x101 + s] != 0xc6 || m[0x102 + s] != 0x11 ||
                        m[0x11c4] != 0x20 || m[0x11c5] != 0xc2 || m[0x11c6] != 0x12)
                        break;
                    if (pc == 0x12ed)
                    {
                        // Accept the combat variant without changing its deck record.
                        if ((a == 24 || a == 25) && m[pc] == 0xc9 && m[pc + 1] == 24)
                        {
                            chessVersion = m[indirect(0x46) + 1];
                            a = 24;
                        }
                    }
                    else if (x == 0xff && m[pc] == 0xe0 && m[pc + 1] == 0xff)
                    {
                        // Close the picker and resume the menu without reporting an invalid upload.
                        popWord();
                        pop(); // Tournament / challenge selector.
                        push(0x11);
                        push(0xdc); // Return to the normal menu cleanup at $11dd.
                        pc = 0x430f;
                        continue;
                    }
                    break;
                case 0x1280: // PAX looks up the addressee after Enter.
                    if (composing() && m[pc] == 0xa6 && m[pc + 1] == 0x42)
                        addressMessage();
                    break;
                case 0x126a: // Only the Yes branch reaches this instruction.
                    if (pendingReply >= 0 && composing() && m[pc] == 0xad && m[pc + 1] == 0x7f)
                    {
                        incoming = &Bulletin::replies[pendingReply];
                        remember(Bulletin::count + pendingReply);
                        pendingReply = -1;
                        // Resume the normal send routine after a click or Space.
                        push(0x12);
                        push(0x69);
                        m[0x3d] = 0;
                        pc = 0x5933;
                        continue;
                    }
                    break;
                case 0x1272: // Common return after send, cancel or an empty message.
                    if (composing())
                    {
                        pendingReply = -1;
                        incoming = nullptr;
                    }
                    break;
                case 0x802c: // Tactical Strike Warrants, after drawing the list.
                    if (tacticalPolice() && m[0x82fc] == 0x95 && m[0x82fd] == 0x10)
                    {
                        // Keep the row count in A for read-only access too. The detail
                        // menu uses a zero-based last index: Exit alone or Exit and Edit.
                        m[0x81f5] = canEditWarrant() ? 1 : 0;
                        pc = 0x8033;
                        continue;
                    }
                    break;
                case 0x77eb: // Shared welcome screen after Comlink or cyberspace entry.
                    if (databaseOpen() && databaseBlock && visitedSites.insert(databaseBlock).second)
                        persistHistory();
                    break;
                case 0x7d77: // Comlink opens the filtered message index in A.
                    if (databaseOpen() && m[pc] == 0x48 && m[pc + 1] == 0x20)
                        if (auto id = boardRecord(a); id && readBoards.insert(id).second)
                            persistHistory();
                    break;
                case 0x10f7: // Night City News opens the filtered entry in A.
                    if (m[0x6a] == 1 && indirect(0x6d) == 0x774d && indirect(0x6f) == 0x10d3 &&
                        m[pc] == 0x48 && m[pc + 1] == 0x20)
                        openBulletin(a, true);
                    break;
                case 0x13da: // Bulletin board opens the filtered entry in A.
                    if (m[0x6a] == 2 && indirect(0x6d) == 0x774d && indirect(0x6f) == 0x1a72 &&
                        m[pc] == 0x48 && m[pc + 1] == 0x20)
                        openBulletin(a);
                    break;
                case 0xbc7f:
                    if (choice())
                    {
                        reply = m[0xbcd7] % replyCount();
                        return;
                    }
                    break;
                case 0x545c:
                    if (epilogue)
                        std::copy_n(m.data() + 0x2000 + 19 * 320, endingLines.size(), endingLines.data());
                    break;
                case 0x1717: // Enter database? The original treats any key except Y as No.
                    if (cyberspace() && m[pc] == 0xa5 && m[pc + 1] == 0x40 &&
                        m[0x40] != 'Y' && m[0x40] != 'N')
                        m[0x40] = 255;
                    break;
                case 0x17d4: // Portrait decompressed into the foreground bank.
                    if (m[0xc347] && m[0x7403] == 1 && m[pc] == 0x20)
                    {
                        fighting = true;
                        std::copy_n(m.data() + 0x2000, arena.size(), arena.data());
                    }
                    break;
                case 0x1c92:
                case 0x1be8:
                    fighting = false;
                    break;
                case 0x18db:
                    if (m[0xc347] && m[0x7403] == 1 && m[0x1897] == 8 && m[0x191a] == 0x4c)
                        epilogue = true;
                    break;
                case 0x4bec:
                case 0x4bee:
                    transfer(pc == 0x4bee);
                    continue;
                case 0x4e84:
                    m[0x40] = key;
                    ret();
                    continue;
                case 0x4ee6:
                    pointerInput();
                    continue;
                case 0x5962:
                    walk();
                    continue;
                case 0x5aa3:
                    walkingDirection();
                    continue;
                case 0x5a62:
                    tryExit();
                    continue;
                case 0x4e65:
                    std::copy_n(m.data() + 0x10000, 48, bands.at(m[0x4cf3] ^ 1).begin());
                    break;
                case 0xf27d: // Alley entry normally consumes the encounter on a second visit.
                    if (room == 25 && (m[0xc188] & alleySaved))
                    {
                        bool absent = m[0xc188] & alleyAbsent;
                        m[0xc188] &= ~(alleySaved | alleyAbsent);
                        // Resume at the original hide/show instructions, after the visit check.
                        pc = absent ? 0xf287 : 0xf28f;
                        continue;
                    }
                    break;
                case 0x621b: // Room unpacked, before sprites and menus.
                    fighting = false;
                    returningFromNet = false;
                    flatlineStart = 0;
                    room = m[0xc330];
                    std::copy_n(m.data() + 0x2000, 5120, scenery.begin());
                    std::copy_n(m.data() + 0x400, 640, scenery.begin() + 5120);
                    std::copy_n(m.data() + 0x10800, 640, scenery.begin() + 5760);
                    break;
                }
                if (int count = translated(budget - i))
                    i += count - 1;
                else
                    step();
            }
        }
    }
};
} // namespace neuro
