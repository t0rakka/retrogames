#pragma once
#include <array>
#include <utility>
#include <cstdint>
#include <stdexcept>
#include <string>

namespace neuro
{
using Byte = std::uint8_t;
using Word = std::uint16_t;

// Same NMOS 6502 subset as source/cpu.js. The engine modifies code in RAM.
struct Cpu
{
    std::array<Byte, 0x11000> m{};
    Byte a = 0, x = 0, y = 0, s = 255, p = 0x24;
    Word pc = 0x4300;

    Byte byte() { return m[pc++]; }
    Word word()
    {
        Byte lo = byte();
        return lo | byte() << 8;
    }
    Word indirect(Byte z) const { return m[z] | m[Byte(z + 1)] << 8; }
    void push(Byte v) { m[256 + s--] = v; }
    Byte pop() { return m[256 + (++s)]; }
    Word popWord()
    {
        Byte lo = pop();
        return lo | pop() << 8;
    }
    void ret() { pc = popWord() + 1; }
    Byte nz(Byte v)
    {
        p = (p & 0x7d) | (v & 128) | (v ? 0 : 2);
        return v;
    }
    void carry(bool c) { p = (p & 254) | int(c); }
    void cmp(Byte l, Byte r)
    {
        carry(l >= r);
        nz(l - r);
    }
    void add(Byte v)
    {
        if (p & 8)
            throw std::runtime_error("Unexpected decimal arithmetic");
        int sum = a + v + (p & 1);
        p = (p & 0xbf) | ((~(a ^ v) & (a ^ sum) & 128) >> 1);
        carry(sum > 255);
        a = nz(sum);
    }
    template <Byte op> Word address()
    {
        Byte index = (op == 0x96 || op == 0xb6 || op == 0xbe) ? y : x;
        switch ((op >> 2) & 7)
        {
        case 0:
            return (op & 1) ? indirect(byte() + x) : pc++;
        case 1:
            return byte();
        case 2:
            return pc++;
        case 3:
            return word();
        case 4:
            return indirect(byte()) + y;
        case 5:
            return Byte(byte() + index);
        case 6:
            return word() + y;
        default:
            return word() + index;
        }
    }
    template <Byte op> void execute()
    {
        ++pc;
        constexpr Byte group = op >> 5;
        if ((op & 31) == 16)
        {
            constexpr Byte flags[] = {128, 64, 1, 2};
            auto displacement = std::int8_t(byte());
            if (bool(p & flags[op >> 6]) == bool(op & 32))
                pc += displacement;
            return;
        }
        switch (op)
        {
        case 0x08:
            return push(p | 48);
        case 0x28:
            p = pop() | 32;
            return;
        case 0x48:
            return push(a);
        case 0x68:
            a = nz(pop());
            return;
        case 0x18:
            p &= ~1;
            return;
        case 0x38:
            p |= 1;
            return;
        case 0x58:
            p &= ~4;
            return;
        case 0x78:
            p |= 4;
            return;
        case 0xb8:
            p &= ~64;
            return;
        case 0xd8:
            p &= ~8;
            return;
        case 0xea:
            return;
        case 0x20:
        {
            Word dest = word();
            push((pc - 1) >> 8);
            push(pc - 1);
            pc = dest;
            return;
        }
        case 0x40:
            p = pop();
            pc = popWord();
            return;
        case 0x60:
            return ret();
        case 0x4c:
            pc = word();
            return;
        case 0x6c:
        {
            Word z = word();
            pc = m[z] | m[(z & 0xff00) | Byte(z + 1)] << 8;
            return;
        }
        case 0x88:
            y = nz(y - 1);
            return;
        case 0xc8:
            y = nz(y + 1);
            return;
        case 0xca:
            x = nz(x - 1);
            return;
        case 0xe8:
            x = nz(x + 1);
            return;
        case 0x8a:
            a = nz(x);
            return;
        case 0x98:
            a = nz(y);
            return;
        case 0x9a:
            s = x;
            return;
        case 0xba:
            x = nz(s);
            return;
        case 0xaa:
            x = nz(a);
            return;
        case 0xa8:
            y = nz(a);
            return;
        }
        const bool acc = (op & 31) == 10;
        unsigned addr = acc ? 0 : address<op>();
        if (addr >= 0xd000 && addr < 0xe000 && (m[1] & 4) && (m[1] & 3))
            addr += 0x3000;
        Byte &v = acc ? a : m[addr];
        const int c = p & 1;
        if ((op & 3) == 1)
        {
            switch (group)
            {
            case 0:
                a = nz(a | v);
                return;
            case 1:
                a = nz(a & v);
                return;
            case 2:
                a = nz(a ^ v);
                return;
            case 3:
                return add(v);
            case 4:
                v = a;
                return;
            case 5:
                a = nz(v);
                return;
            case 6:
                return cmp(a, v);
            case 7:
                return add(v ^ 255);
            }
        }
        if ((op & 3) == 2)
        {
            switch (group)
            {
            case 0:
            case 1:
                carry(v >= 128);
                v = nz(v * 2 + (group ? c : 0));
                return;
            case 2:
            case 3:
                carry(v & 1);
                v = nz((v >> 1) | (group == 3 ? c << 7 : 0));
                return;
            case 4:
                v = x;
                return;
            case 5:
                x = nz(v);
                return;
            case 6:
                v = nz(v - 1);
                return;
            case 7:
                v = nz(v + 1);
                return;
            }
        }
        switch (op)
        {
        case 0x24:
        case 0x2c:
            p = (p & 0x3d) | (v & 192) | ((a & v) ? 0 : 2);
            return;
        case 0x84:
        case 0x94:
        case 0x8c:
            v = y;
            return;
        case 0xa0:
        case 0xa4:
        case 0xac:
        case 0xb4:
        case 0xbc:
            y = nz(v);
            return;
        case 0xc0:
        case 0xc4:
        case 0xcc:
            return cmp(y, v);
        case 0xe0:
        case 0xe4:
        case 0xec:
            return cmp(x, v);
        default:
            throw std::runtime_error("Unsupported instruction at " + std::to_string(pc - 1));
        }
    }

    // Check each instruction before execution. Earlier stores in this very
    // block can change the next instruction. Stop exactly at a raster boundary.
    template <Byte... ops> int run(int budget)
    {
        int count = 0;
        ((count < budget && m[pc] == ops && (execute<ops>(), ++count, true)) && ...);
        return count;
    }

    void step()
    {
        // Indirect entries and modified code use the same operation semantics.
        static constexpr auto handlers = []<size_t... I>(std::index_sequence<I...>)
        { return std::array{&Cpu::execute<Byte(I)>...}; }(std::make_index_sequence<256>{});
        (this->*handlers[m[pc]])();
    }
};
} // namespace neuro
