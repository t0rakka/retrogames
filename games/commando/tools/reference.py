"""Reproduce the native regression fingerprints using the supplied machine code."""
from pathlib import Path
from py65.devices.mpu6502 import MPU

root = Path(__file__).resolve().parents[1] / 'data'
data = (root / 'commando.bin').read_bytes()
fields = [*range(0x402, 0x405), *range(0x40d, 0x4c2), *range(0x4ea, 0x505)]


def run(cpu, target):
    for _ in range(50000):
        cpu.step()
        if cpu.pc == target:
            return
    raise RuntimeError(cpu)


def fingerprint(value, memory, addresses):
    for i in addresses:
        value = ((value ^ memory[i]) * 16777619) & 0xffffffff
    return value


def play(campaign):
    cpu = MPU(pc=0x89c)
    m = cpu.memory
    m[:] = data
    m[0x400:0x402] = [71, 142]
    m[0x8001:0x800a] = m[0xa4e:0xa57]
    m[0xd040:0xd080] = m[0xa7f:0xabf]
    m[0x4b:0x5b] = range(16)
    # Skip raster IRQ setup, sound and the vertical blank wait.
    for pc in [0x4106, 0x5000, 0x500f, 0x402a]:
        m[pc] = 0x60

    if campaign:
        # Title sprite colors and neutral scroll, then skip intermission waits.
        m[0x404] = 0
        m[0x452:0x459] = [8]*7
        m[0x1240] = m[0x3cd0] = 0x60
        inputs = (root / 'demo.input').read_bytes()
    else:
        inputs = [(0x6e if i % 10 < 7 else 0x7e) | (128 if i % 100 == 50 else 0)
                  for i in range(800)]
    run(cpu, 0x8cb)
    value = 2166136261
    for frame, control in enumerate(inputs):
        if campaign and (1795 <= frame < 2150 or 3886 <= frame < 4241 or frame >= 6177):
            continue
        value = fingerprint(value, m, fields)
        m[0xdc00] = control & 127
        m[0xdc01] = 0xef if control & 128 else 0xff
        run(cpu, 0x8cb)
    return value


def audio():
    cpu = MPU()
    cpu.memory[:] = data

    def call(pc):
        cpu.pc = pc
        cpu.stPushWord(0x7ffe)
        run(cpu, 0x7fff)

    value = 2166136261
    for song in range(3):
        cpu.a = song
        call(0x5000)
        for i in range(6000):
            if 1000 <= i < 1600 and i % 50 == 0:
                cpu.a = (i-1000)//50
                call(0x500f)
            call(0x5012)
            value = fingerprint(value, cpu.memory, range(0xd400, 0xd419))
    return value


for actual, expected in [(play(False), 0x82342467), (play(True), 0x46073217), (audio(), 0xa9aa9d8d)]:
    print(hex(actual))
    if actual != expected:
        raise RuntimeError('Reference trace changed')
