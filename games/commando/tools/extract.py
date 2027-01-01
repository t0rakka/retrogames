"""Offline loader for the supplied Commando tape. No ROMs required."""
from hashlib import sha256
from pathlib import Path
import sys
from py65.devices.mpu6502 import MPU


def extract(tape):
    if sha256(tape).hexdigest() != '61c5187a58b9e4a8bdda45f462fdb2af880393cc8a0e5c76ab3088115c3e0d4e':
        raise ValueError('This loader requires the COMMANDO V5.0 tape')
    cpu = MPU(pc=0x812)
    cpu.memory[0x801:0x7e24] = tape[1024:]

    def until(pc):
        for _ in range(3000000):
            if cpu.pc == pc:
                return
            cpu.step()
        raise RuntimeError(f'Loader failed at ${cpu.pc:04x}')

    until(0xa660)  # BASIC relink, followed by RUN / SYS 2061
    cpu.pc = 0x810  # skip JSR $ff5b (screen init)
    cpu.x = 0
    until(0x881)  # second packer also executes $0850 during relocation
    until(0x850)
    memory = bytes(cpu.memory)
    if sha256(memory).hexdigest() != 'adc8e25f37613a23762b56675a1f9303f2afc5c268c5917f9b30472eab2b8fb1':
        raise RuntimeError('Unexpected unpacked game')
    return memory


if __name__ == '__main__':
    Path(sys.argv[2]).write_bytes(extract(Path(sys.argv[1]).read_bytes()))
