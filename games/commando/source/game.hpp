#pragma once
#include "assets.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <filesystem>
#include <cstdio>
#include <stdexcept>

using Byte = uint8_t;
using Memory = std::array<Byte, 65536>;

struct Game
{
    Memory m {};
    Byte stick = 0x7f, keyboard = 0xff, charset = 0;
    enum class Screen { Title, Play, Name, Scores, Finale, Report };
    Screen screen = Screen::Play;
    int age = 0, page = 0, rank = 0;
    bool released = false, trainer = false;
    int track = 0;
    std::filesystem::path scoresPath;
    bool title() const { return screen == Screen::Title; }
    bool textMode() const
    {
        return (title() && !page) || screen == Screen::Name ||
               screen == Screen::Scores || screen == Screen::Report;
    }
    void clearText() { std::fill_n(&m[0xe000], 1024, 0x20); }
    int cue = -1;
    bool rescued=false;
    // Presentation events expire each tick, including scroll-only frames.
    struct Hit { int dx,dy; bool lethal,blast; };
    std::array<Hit,11> hits{};

    // Live values shared by the statically translated functions. No program
    // counter, opcode fetch, ROM, raster interrupts or CPU timing at runtime.
    Byte a = 0, x = 0, y = 0, nz = 0;
    bool carry = false, overflow = false, decimal = false;
    std::array<Byte, 16> saved {};
    size_t depth = 0;
    void push(Byte value) { saved.at(depth++) = value; }
    Byte pop() { return saved.at(--depth); }
    int word(int p) const { return m[p] + 256 * m[uint16_t(p+1)]; }
    void compare(Byte l, Byte r) { nz = l-r; carry = l >= r; }
    void adc(Byte v)
    {
        int sum = a + v + carry;
        overflow = (~(a ^ v) & (a ^ sum) & 128) != 0;
        if (decimal)
        {
            if ((a & 15) + (v & 15) + carry > 9) sum += 6;
            if (sum > 0x99) sum += 0x60;
        }
        carry = sum > 255;
        nz = a = Byte(sum);
    }
    void sbc(Byte v)
    {
        int diff = a - v - !carry;
        overflow = ((a ^ v) & (a ^ diff) & 128) != 0;
        if (decimal)
        {
            if ((a & 15) < (v & 15) + !carry) diff -= 6;
            if (diff < 0) diff -= 0x60;
        }
        carry = diff >= 0;
        nz = a = Byte(diff);
    }
    void rol(Byte& v) { int t = v*2 + carry; carry = t > 255; nz = v = Byte(t); }
    void ror(Byte& v) { int t = v + 256*carry; carry = v & 1; nz = v = Byte(t/2); }
    void asl(Byte& v) { carry = false; rol(v); }
    void lsr(Byte& v) { carry = false; ror(v); }
    void effect(Byte id) { cue = id; }
    void refresh() {} // Renderer reads updated map tiles directly.
    void sortSprites() {} // No VIC multiplexing limit.
    #include "logic.inc"

    void load()
    {
        *this = Game {};
        mango::filesystem::File file(assets(),"commando.bin");
        if (file.size()!=m.size())
            throw std::runtime_error("Expected a 64 KiB commando.bin");
        std::copy_n(file.data(),m.size(),m.data());
        std::copy_n(&m[0xa4e], 9, &m[0x8001]);
        std::copy_n(&m[0xa7f], 64, &m[0xd040]);
        m[0x400] = 71; // fixed seed in place of the raster line at $401d
        m[0x401] = 142;
    }

    void start(int area = 0)
    {
        load();
        Byte initialScroll = m[0x404]; // loader residue present on entry to $089c
        newGame(area);
        m[0x404] = initialScroll;
    }

    void newGame(int area = 0)
    {
        screen = Screen::Play;
        track = 0;
        m[0x4f8] = m[0x4f9] = m[0x404] = m[0x4e6] = 0;
        m[0x4f3] = area;
        m[0x4ff] = m[0x500] = 5;
        m[0x403] = 0xa5;
        respawn();
    }

    void respawn()
    {
        f3dfe();
        std::copy_n(&m[0x40de], 40, &m[0xe348]);
        f138d();
        f13f5();
        f140f();
        f13c1();
    }

    // Eight fixed-width screen-code names and eight packed BCD scores.
    // Leave the tape defaults intact if a saved table is missing or corrupt.
    void boot(const std::filesystem::path& path = {})
    {
        load();
        scoresPath = path;
        if (!path.empty())
        {
            std::ifstream file(path, std::ios::binary);
            std::array<Byte,80> table {};
            if (file.read(reinterpret_cast<char*>(table.data()), table.size()) && file.peek() == EOF)
            {
                bool valid = true;
                int previous = 0x9999;
                for (int i = 0; i < 64; ++i)
                    valid &= table[i] == 32 || (table[i] >= 0x5b && table[i] <= 0x76);
                for (int i = 64; i < 80; ++i)
                {
                    valid &= (table[i] & 15) <= 9 && table[i] < 0xa0;
                    if (i & 1)
                    {
                        int score = table[i-1]*256 + table[i];
                        valid &= score <= previous;
                        previous = score;
                    }
                }
                if (valid)
                {
                    std::copy_n(table.begin(), 64, &m[0xeee]);
                    std::copy_n(table.begin()+64, 16, &m[0xf36]);
                }
            }
        }
        attract();
    }

    void save()
    {
        if (scoresPath.empty()) return;
        auto temp = scoresPath;
        temp += ".tmp";
        std::ofstream file(temp, std::ios::binary);
        file.write(reinterpret_cast<char*>(&m[0xeee]), 64);
        file.write(reinterpret_cast<char*>(&m[0xf36]), 16);
        file.close();
        std::error_code error;
        if (file) std::filesystem::rename(temp, scoresPath, error);
        if (!file || error) std::fputs("Could not save Commando scores\n", stderr);
    }

    void textBlock(int source, int dest, int stride)
    {
        clearText();
        int col = 0;
        for (; m[source] != 0xfe; ++source)
        {
            if (m[source] == 0xff) { dest += stride; col = 0; }
            else m[dest + col++] = m[source];
        }
    }

    void attract()
    {
        screen = Screen::Title;
        track = page = age = 0;
        released = false;
        m[0x402] = m[0x404] = 0;
        f3dd3();
        textBlock(0x1143, 0xe029, 80);
        for (int i = 0; i < 7; ++i)
        {
            m[0x432+i] = 0x48;
            m[0x422+i] = m[0xfec+i];
            m[0x412+i] = m[0xff3+i];
            m[0x462+i] = m[0xffa+i];
            m[0x452+i] = 8;
        }
    }

    void scores()
    {
        screen = Screen::Scores;
        age = 0;
        released = false;
        f3dd3();
        f0e0f();
    }

    void finish()
    {
        int value = word(0x4f8);
        for (rank = 0; rank < 8; ++rank)
            if (value >= 256*m[0xf36+2*rank] + m[0xf37+2*rank]) break;
        if (rank == 8) { scores(); return; }
        screen = Screen::Name;
        track = 1;
        released = false;
        m[0x402] = m[0x404] = 0;
        f3dd3();
        textBlock(0xd09, 0xe082, 40);
        f0b94();
    }

    void submit()
    {
        for (int i = 7; i > rank; --i)
        {
            std::copy_n(&m[0xeee + 8*(i-1)], 8, &m[0xeee + 8*i]);
            std::copy_n(&m[0xf36 + 2*(i-1)], 2, &m[0xf36 + 2*i]);
        }
        for (int i = 0; i < 8; ++i)
            m[0xeee + rank*8 + i] = i < m[0x50f] ? m[0x506+i] : 32;
        m[0xf36 + 2*rank] = m[0x4f9];
        m[0xf37 + 2*rank] = m[0x4f8];
        save();
        scores();
    }

    static constexpr int reportTicks=355;

    void report()
    {
        screen = Screen::Report;
        track = 2;
        age = 0;
        released = false;
        clearText();
        f3dd3();
        int area = m[0x4f3] & 3;
        if (area != 3)
        {
            std::copy_n(&m[0x1324 + area*4], 3, &m[0x12e0]);
            std::copy_n(&m[0x1328 + area*4], 3, &m[0x12f5]);
        }
    }

    void menu(Byte joystick, bool holdScores)
    {
        stick = joystick;
        if (stick & 16) released = true;
        bool fire = released && !(stick & 16);
        if (screen != Screen::Scores || !holdScores) ++age;
        switch (screen)
        {
            case Screen::Title:
                if (fire) { newGame(); return; }
                if (age == 255)
                {
                    age = 0;
                    if (++page == 8) { attract(); return; }
                    m[0x403] = m[0x1007+page];
                    m[0x4f3] = m[0x1000+page];
                    f1445();
                }
                break;
            case Screen::Name:
                if (!released) stick |= 16;
                f0c0a(); // steer target
                f0d59(); // shoot, erase or accept
                f0abe(); // flash selected glyph
                f3d48();
                f0c6f(); // stop on grid
                if (m[0x510] == 0x78) submit();
                break;
            case Screen::Scores:
                if (fire || age >= 356) attract();
                break;
            case Screen::Finale:
                for (int i = 0; i < 11; ++i)
                {
                    f4006();
                    m[0x462+i] = (a & 3) ? 0xee : 0xff;
                }
                if (age == 255) report();
                break;
            case Screen::Report:
            {
                bool last = (m[0x4f3] & 3) == 3;
                int count = std::min(39, 1 + age/6);
                std::copy_n(&m[last ? 0x12fd : 0x12d6], std::min(18,count), &m[0xe19a]);
                if (count > 18) std::copy_n(&m[last ? 0x130f : 0x12e8], count-18, &m[0xe1e9]);
                if (age >= reportTicks || (fire && count == 39))
                {
                    ++m[0x4f3];
                    if ((m[0x4f3] & 3) == 2) ++m[0x4f3];
                    m[0x403] = 0xa5;
                    screen = Screen::Play;
                    track = 0;
                    respawn();
                }
                break;
            }
            case Screen::Play: break;
        }
    }

    // PAL gameplay loop at $08cb. Scrolling across a character boundary
    // uses a whole frame to move actors and copy the new screen.
    void probePlayerTerrain(bool remix)
    {
        f172f();
        auto flags=[&] { return m[uint16_t(word(0x2a)+m[word(0xfc)])]; };
        if(!remix || m[0x4f7] || !(flags()&1))return;

        // Keep the stick direction for aiming. Only change the pending step.
        int px=m[0x41d]+(m[0x40d]?256:0), py=m[0x42d];
        int dx=int8_t(m[0x46d]), dy=int8_t(m[0x47d])+int8_t(m[0x404]);
        if(!dx && !dy)return;
        auto probe=[&](int tx,int ty) {
            m[0x4f0]=Byte(tx);
            m[0x4f2]=tx>=256?0xff:0;
            m[0x4f1]=Byte(ty);
            f172f();
            return !(flags()&5); // No walls or lethal tiles on an assisted step.
        };
        auto slide=[&](int vx,int vy) {
            if(!probe(px+2*vx,py+3*vy))return false;
            m[0x46d]=Byte(vx);
            bool scroll=vy<0 && py<164 && m[0x403];
            m[0x47d]=scroll?0:Byte(vy);
            m[0x404]=scroll?0xff:0;
            return true;
        };
        if(dx && dy)
        {
            if(slide(0,dy) || slide(dx,0))return;
        }
        else
        {
            // Look at most one tile along either side for a nearby edge.
            constexpr int tileSize=8;
            int best=tileSize+1, sx=0, sy=0;
            for(int sign:{-1,1})
            {
                int vx=dy?sign*2:0, vy=dx?sign:0;
                int step=dy?2:1;
                for(int distance=step;distance<best;distance+=step)
                {
                    int tx=px+(dy?sign*distance:0), ty=py+(dx?sign*distance:0);
                    // Match the movement limits in f3aaa, including odd X positions.
                    if(vx && (tx<22 || tx>322))break;
                    if(vy && (ty<109 || ty>193))break;
                    if(!probe(tx,ty))break;
                    if(probe(tx+2*dx,ty+3*dy))
                    {
                        best=distance;
                        sx=vx;
                        sy=vy;
                        break;
                    }
                }
            }
            if(best<=tileSize && slide(sx,sy))return;
        }
        // Restore the original blocked probe for the tape's collision handler.
        probe(px+2*dx,py+3*dy);
    }

    void mapTriggers(bool remix)
    {
        Byte trigger=m[0x4e8];
        f1ba9();
        // The tape advances the trigger index before looking for a free or
        // replaceable enemy slot. Retry the general (type 13, f20b1) at the
        // stationary first gate if all eleven slots were busy.
        if(remix && !m[0x4f3] && !m[0x403] && m[0x4e8]!=trigger &&
           m[word(0x28)+trigger]==13 &&
           std::find(m.begin()+0x492,m.begin()+0x49d,0x1a)==m.begin()+0x49d)
            m[0x4e8]=trigger;
    }

    void tick(Byte joystick, bool grenade, bool remix=false)
    {
        hits.fill({});
        rescued=false;
        if (screen != Screen::Play)
        {
            menu(joystick,remix);
            return;
        }
        stick = joystick;
        keyboard = grenade ? 0xef : 0xff;
        if (m[0x404])
        {
            m[0x402] = (m[0x402] + m[0x404]) & 7;
            if (m[0x402] == 7)
            {
                --m[0x403];
                f3d48();
                return;
            }
        }
        ++m[0x40a];
        f3d48(); // integrate
        f38c3(); // grenades
        f24b3(); // actors
        mapTriggers(remix);
        f3641(); // projectiles
        if (m[0x503])
        {
            int age = ++m[0x4e6];
            m[0x45d] = m[0x503] == 2 ? (age < 20 ? 0xcb : 0xcc) : (age < 20 ? 0xdd : 0xb8);
            if (age >= 80)
            {
                if (--m[0x500]) respawn();
                else finish();
            }
            return;
        }
        f3aaa(remix); // joystick, walking, terrain and exit
        if (!trainer && !m[0x4f7]) f100f(); // contact damage
        if (m[0x42d] == 90)
        {
            a = 0x14;
            f136d();
            if ((m[0x4f3] & 3) == 3)
            {
                screen = Screen::Finale;
                age = 0;
                effect(9);
                f3dd3();
                for (int i = 0; i < 11; ++i)
                {
                    m[0x422+i] = m[0x3d27+i];
                    m[0x412+i] = m[0x3d32+i];
                    m[0x432+i] = m[0x3d3d+i];
                    m[0x462+i] = 0xee;
                    m[0x452+i] = 2;
                }
            }
            else report();
        }
    }
};
