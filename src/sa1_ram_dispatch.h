#pragma once
// Stack-copied agb_flash routines (third_party/sa2 src/lib/agb_flash).
//
// ReadFlashId/SetReadFlash1, ReadFlash, VerifyFlashSector{,NBytes} and the
// LE/AT ProgramFlashSector variants copy these position-independent Thumb
// routines into a buffer in their own stack frame and call it there, so the
// RAM entry PC depends on call depth and cannot be a fixed dispatch entry.
// Each ROM original is statically recompiled from the decomp seed; a RAM PC is
// canonicalized to it only when the live bytes match the whole ROM routine
// (addresses and sizes are the decomp ELF's st_value/st_size), so a reused
// stack slot can never enter stale native code.
#include "runtime_arm.h"

// Sio32MultiLoadIntr is also copied into gMultiSioIntrFuncBuf (sio32_multi_load.c)
// in place of the statically mapped MultiSioIntr; dispatch it the same way.
extern "C" void gf_Sio32MultiLoadIntr(void);

extern "C" void gf_ReadFlash1(void);
extern "C" void gf_ReadFlash_Core(void);
extern "C" void gf_VerifyFlashSector_Core(void);
extern "C" void gf_VerifyEraseSector_Core(void);

namespace sa1 {

inline bool ram_matches_rom(uint32_t ram_pc, uint32_t rom_pc, uint32_t size) {
    for (uint32_t offset = 0; offset < size; ++offset)
        if (bus_read_u8(ram_pc + offset) != bus_read_u8(rom_pc + offset)) return false;
    return true;
}

// Shared by the regular runner and each independent multiplayer instance.
inline int ram_dispatch(uint32_t pc, int thumb) {
    struct Routine { uint32_t rom_pc; uint32_t size; void (*fn)(void); };
    static constexpr Routine kRoutines[] = {
        {0x08007BCCu, 200u, gf_Sio32MultiLoadIntr},
        {0x080991C0u, 4u,  gf_ReadFlash1},             // ldrb r0,[r0]; bx lr
        {0x08099288u, 34u, gf_ReadFlash_Core},
        {0x08099328u, 46u, gf_VerifyFlashSector_Core},
        {0x08099738u, 34u, gf_VerifyEraseSector_Core}, // agb_flash_le_512k.c
    };
    if (!thumb) return 0;
    for (const Routine& r : kRoutines) {
        if (ram_matches_rom(pc, r.rom_pc, r.size)) {
            r.fn();
            return 1;
        }
    }
    return 0;
}

}  // namespace sa1
