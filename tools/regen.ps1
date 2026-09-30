param(
    [string]$Rom = (Join-Path $PSScriptRoot '..\roms\sonic_advance_europe.gba'),
    [string]$GbarecompRoot = (Join-Path $PSScriptRoot '..\gbarecomp'),
    [int]$MaxFunctions = 65536,
    # Recompile without the imported decomp symbols. Use this to produce the
    # A/B baseline when validating a symbol re-import: names cannot change
    # behaviour, so a no-overlay build on the same engine commit is what
    # proves any difference came from the engine, not the overlay.
    [switch]$NoSymbols
)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$romPath = (Resolve-Path $Rom).Path
$engine = (Resolve-Path $GbarecompRoot).Path
$tool = Join-Path $engine 'build\gba_recompile.exe'
if (-not (Test-Path -LiteralPath $tool)) {
    throw "Missing $tool. Configure and build this game's gbarecomp worktree first."
}
$actual = (Get-FileHash -LiteralPath $romPath -Algorithm SHA1).Hash.ToLowerInvariant()
$expected = 'eb00f101af23d728075ac2117e27ecd8a4b4c3e9'
if ($actual -ne $expected) { throw "Sonic Advance ROM SHA-1 mismatch: got $actual expected $expected" }

# Base config first: it owns [program]/[identity] and wins every conflict.
$recompArgs = @(
    '--rom', $romPath,
    '--config', (Join-Path $root 'game.toml')
)

# Decomp symbol overlay, imported from the pinned third_party/sa2 (sa1 target) submodule
# by tools/decomp/import-symbols.sh. The overlay TOML
# contributes the code/data split from the decomp's own link map and carries
# an [identity] hash that must match game.toml's; the TSVs name the generated
# functions and the runtime data-symbol map. For Sonic Advance the function
# TSV is also the static coverage source: every decomp function is a seed, so
# no runtime miss manifest is harvested into game.toml. game.toml is never written by any
# tool. See gbarecomp/docs/SYMBOL_OVERLAY.md.
$symbolsDir  = Join-Path $root 'symbols'
$overlayToml = Join-Path $symbolsDir 'ASOP_symbols.toml'
$funcSyms    = Join-Path $symbolsDir 'imported_symbols.tsv'
$dataSyms    = Join-Path $symbolsDir 'imported_data_symbols.tsv'

if ($NoSymbols) {
    Write-Host '==> -NoSymbols: recompiling WITHOUT the decomp symbol overlay (A/B baseline)'
} elseif (Test-Path -LiteralPath $overlayToml) {
    $recompArgs += @('--config', $overlayToml)
    if (Test-Path -LiteralPath $funcSyms) { $recompArgs += @('--symbols', $funcSyms) }
    if (Test-Path -LiteralPath $dataSyms) { $recompArgs += @('--data-symbols', $dataSyms) }
} else {
    Write-Host "==> no $overlayToml; recompiling without decomp symbols."
    Write-Host '    Run tools/decomp/import-symbols.sh under WSL first.'
}

$recompArgs += @(
    '--out', (Join-Path $root 'generated'),
    '--max-functions', $MaxFunctions
)

& $tool @recompArgs
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
