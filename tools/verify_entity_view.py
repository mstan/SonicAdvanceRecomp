"""Check exact-ROM hook metadata and run original Thumb bound snippets.

Build tests/entity_view_test.cpp with the selected profile's compile flags.
Pass that executable as --probe. Guest snippet checks additionally need
Unicorn (development validation only); no emulator ships with the game.
"""
from pathlib import Path
import argparse, hashlib, json, struct, subprocess, tomllib

PROFILES = {
    'sa1-eu': ('eb00f101af23d728075ac2117e27ecd8a4b4c3e9', 'game.toml',
               [(0x0801D600, 0x0801D60A, 0, False, 128, 496)],
               (0x08008902, 0x08008926, 0x030059D0, 2, [0, 2, 4, 6])),
    'sa1-usa': ('d842afa7dd1e84de08addb94a51506f1bcafd551', 'game-usa.toml',
                [(0x0801D5D0, 0x0801D5DA, 0, False, 128, 496)],
                (0x08008902, 0x08008926, 0x030059D0, 2, [0, 2, 4, 6])),
    'sa2-usa': ('7bcd6a07af7c894746fa28073fe0c0e34408022d', 'game2-usa.toml',
                [(0x0800B8C2, 0x0800B8CE, 1, True, 128, 496),
                 (0x0800EA3A, 0x0800EA42, 0, False, 128, 496)],
                (0x08008A26, 0x08008A48, 0x03005960, 4, [0, 4, 8, 12])),
    'sa3-usa': ('30db467effa5014806d42db57e2299398a51355b', 'game3-usa.toml',
                [(0x0802C204, 0x0802C20C, 0, False, 128, 496)],
                (0x0802BC02, 0x0802BC22, 0x03001D10, 4, [0x34, 0x38, 0x3C, 0x40])),
}


# Keep the development validator bound to this standalone repository too.
_title = json.loads((Path(__file__).resolve().parents[1] / 'release.json').read_text())['title']
PROFILES = {name: value for name, value in PROFILES.items() if name.startswith(f'sa{_title}-')}
if _title != 1:
    PROFILES = {name: (value[0], 'game.toml', *value[2:]) for name, value in PROFILES.items()}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--profile', choices=PROFILES, required=True)
    parser.add_argument('--rom', type=Path, required=True)
    parser.add_argument('--probe', type=Path, required=True)
    parser.add_argument('--output', type=Path)
    args = parser.parse_args()
    sha1, config_name, cases, spawn = PROFILES[args.profile]
    rom = args.rom.read_bytes()
    assert hashlib.sha1(rom).hexdigest() == sha1, 'ROM identity mismatch'
    project = Path(__file__).resolve().parents[1]
    config = tomllib.loads((project / config_name).read_text())
    allowed = {s['addr'] for s in config['thumb_alu_immediate_override']}
    subprocess.run([str(args.probe.resolve())], check=True)

    import unicorn as uc
    from unicorn import arm_const as arm
    regs = [getattr(arm, f'UC_ARM_REG_R{n}') for n in range(13)]
    stack = 0x03007000
    assertions = 0
    sites = {}
    margins = [(0, 0), (0, 1), (1, 0), (22, 22), (66, 67),
               (164, 165), (324, 325), (328, 328)]

    def machine(overrides):
        emu = uc.Uc(uc.UC_ARCH_ARM, uc.UC_MODE_THUMB)
        emu.mem_map(0x08000000, (len(rom) + 4095) & ~4095)
        emu.mem_write(0x08000000, rom)
        emu.mem_map(0x03000000, 0x8000)
        emu.reg_write(arm.UC_ARM_REG_CPSR, 0x3F)
        emu.reg_write(arm.UC_ARM_REG_SP, stack)

        def operand(machine, pc, size, unused):
            if pc not in overrides:
                return
            op, value = overrides[pc]
            rd = regs[(op >> 8) & 7]
            old = machine.reg_read(rd)
            flags = machine.reg_read(arm.UC_ARM_REG_CPSR)
            if op & 0xF800 == 0x2000:  # MOVS immediate
                result = value
                flags &= 0x3FFFFFFF
            else:
                assert op & 0xF800 in (0x3000, 0x3800), hex(op)
                subtract = op & 0xF800 == 0x3800
                total = old - value if subtract else old + value
                result = total & 0xFFFFFFFF
                carry = old >= value if subtract else total > 0xFFFFFFFF
                overflow = (((old ^ value) if subtract else ~(old ^ value)) &
                            (old ^ result) & 0x80000000) != 0
                flags = (flags & 0x0FFFFFFF) | (int(carry) << 29) | (int(overflow) << 28)
            flags |= (result & 0x80000000) | (int(result == 0) << 30)
            machine.reg_write(rd, result)
            machine.reg_write(arm.UC_ARM_REG_CPSR, flags)
            machine.reg_write(arm.UC_ARM_REG_PC, (pc + 2) | 1)

        emu.hook_add(uc.UC_HOOK_CODE, operand)
        return emu

    for left, right in margins:
        text = subprocess.check_output([str(args.probe.resolve()), '--dump', str(left), str(right)], text=True)
        overrides = {}
        for line in text.splitlines():
            pc, original, opcode, value, handled = map(int, line.split())
            assert pc in allowed, f'No static hook metadata at {pc:08X}'
            assert struct.unpack_from('<H', rom, pc - 0x08000000)[0] == opcode, f'Opcode drift at {pc:08X}'
            assert opcode & 0xF800 in (0x2000, 0x3000, 0x3800), hex(opcode)
            assert opcode & 255 == original
            sites[pc] = opcode
            if handled:
                overrides[pc] = opcode, value
            else:
                assert not (left | right) and value == original
        for start, end, xreg, shifted, bias, extent in cases:
            low = -bias - left
            high = extent - bias + right + ((left + right) & 1)
            for x in [low - 1, low, low + 1, -bias, 0, 120, 240, high - 1, high, high + 1]:
                emu = machine(overrides)
                value = ((x & 0xFFFF) << 16) if shifted else x & 0xFFFFFFFF
                emu.reg_write(regs[xreg], value)
                emu.emu_start(start | 1, end, count=100)
                assert emu.reg_read(arm.UC_ARM_REG_PC) == end
                flags = emu.reg_read(arm.UC_ARM_REG_CPSR)
                outside = bool(flags & (1 << 29)) and not bool(flags & (1 << 30))
                assert outside == (x < low or x > high), (args.profile, left, right, x, low, high, hex(flags))
                assertions += 1
        start, end, camera, size, offsets = spawn
        emu = machine(overrides)
        emu.mem_write(camera, struct.pack('<hh' if size == 2 else '<ii', 1000, 2000))
        emu.emu_start(start | 1, end, count=100)
        values = [int.from_bytes(emu.mem_read(stack + off, size), 'little', signed=True) for off in offsets]
        assert values == [1000 - 128 - left, 2000 - 128,
                          1000 + 368 + 2 * ((right + 1) // 2), 2000 + 288], (args.profile, left, right, values)
        assertions += 4
    result = dict(profile=args.profile, rom_sha1=sha1, checked_opcodes=len(sites),
                  guest_bound_assertions=assertions, margins=margins, passed=True)
    if args.output:
        args.output.write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(result))


if __name__ == '__main__':
    main()
