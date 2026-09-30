# Base ROM identity

Required input: Sonic Advance (Europe) (En,Ja,Fr,De,Es), game code `ASOP`,
revision 0. This is the only Sonic Advance ROM the SAT-R decomp reproduces
(`third_party/sa2`, `sa1.sha1`); the USA dump (sha1 `d842afa7…`) is not a
decomp target and is not supported.

- Local ROM: `roms/sonic_advance_europe.gba`
- Size: 8,388,608 bytes
- SHA-1: `eb00f101af23d728075ac2117e27ecd8a4b4c3e9`
- MD5: `93a2f28339858e955e4f17060e038bcd`
- CRC32: `6232839b`
- SHA-256: `a57c8c1a3e19a65baadc4a2fb4aa669e5ef462153ae9536634adbe6e03154b08`
- Header entry branch target: `0x080000C0`
- Header title: `SONIC ADVANC`
- Save signature: `FLASH_V126` at ROM offset `0x007BF554`

The ROM and BIOS are user-provided inputs and must never be committed.
