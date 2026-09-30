# symbols/

Generated from the SAT-R decomp pinned at `third_party/sa2` (its `sa1`
target). That build reproduces `eb00f101af23d728075ac2117e27ecd8a4b4c3e9` —
byte-for-byte the ROM this project recompiles — and
`tools/decomp/import-symbols.sh` refuses to emit anything if that stops being
true.

| File | Consumed by | Purpose |
|---|---|---|
| `imported_symbols.tsv` | `--symbols` | every decomp function as a seed + its name (the static coverage source) |
| `imported_data_symbols.tsv` | `--data-symbols` | data names for debug output |
| `ASOP_symbols.toml` | second `--config` | `[identity]` gate, `[[data_range]]` from the link map, IWRAM `[[code_copy]]` (IntrMain, SoundMainRAM) |
| `function_boundaries.tsv` | humans/tooling | exact extents |
| `sa1_decomp_revision.txt` | provenance | pinned decomp SHA |

The bulky `readelf` and link-map inputs (`sa1_readelf_*.txt`, `sa1.map`) are
gitignored. Regenerate everything with `tools/decomp/import-symbols.sh` under WSL.
