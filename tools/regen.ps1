param(
    [string]$Rom = (Join-Path $PSScriptRoot '..\roms\sonic_advance_europe.gba'),
    [string]$GbarecompRoot = (Join-Path $PSScriptRoot '..\gbarecomp'),
    [int]$MaxFunctions = 65536,
    # Recompile without the imported decomp symbols. Use this to produce the
    # A/B baseline when validating a symbol re-import: names cannot change
    # behaviour, so a no-overlay build on the same engine commit is what
    # proves any difference came from the engine, not the overlay.
    [switch]$NoSymbols,
    [switch]$USA,
    [ValidateSet(1,2,3)][int]$Title = 1
)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if (($USA -or $Title -ne 1) -and -not $PSBoundParameters.ContainsKey('Rom')) {
    $Rom = Join-Path $root $(if ($Title -eq 1) {'roms\sonic_advance_usa.gba'} else {"roms\sonic_advance_${Title}_usa.gba"})
}
$romPath = (Resolve-Path $Rom).Path
$engine = (Resolve-Path $GbarecompRoot).Path
$tool = Join-Path $engine 'build\gba_recompile.exe'
if (-not (Test-Path -LiteralPath $tool)) {
    throw "Missing $tool. Configure and build this game's gbarecomp worktree first."
}
$actual = (Get-FileHash -LiteralPath $romPath -Algorithm SHA1).Hash.ToLowerInvariant()
$expected = if ($Title -eq 2) {'7bcd6a07af7c894746fa28073fe0c0e34408022d'} elseif ($Title -eq 3) {'30db467effa5014806d42db57e2299398a51355b'} elseif ($USA) {'d842afa7dd1e84de08addb94a51506f1bcafd551'} else {'eb00f101af23d728075ac2117e27ecd8a4b4c3e9'}
if ($actual -ne $expected) { throw "Sonic Advance ROM SHA-1 mismatch: got $actual expected $expected" }

# Base config first: it owns [program]/[identity] and wins every conflict.
$recompArgs = @(
    '--rom', $romPath,
    '--config', (Join-Path $root $(if ($Title -ne 1) {"game${Title}-usa.toml"} elseif ($USA) {'game-usa.toml'} else {'game.toml'}))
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

if ($NoSymbols -or $USA -or $Title -ne 1) {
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
    '--out', (Join-Path $root $(if ($Title -ne 1) {"generated\usa${Title}"} elseif ($USA) {'generated\usa'} else {'generated'})),
    '--max-functions', $MaxFunctions
)

& $tool @recompArgs
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
