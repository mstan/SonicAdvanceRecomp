# Build and regenerate from verified private inputs using the common build driver.
# Example: tools/build-windows.ps1 --rom <ROM> --bios <BIOS> --package
& (Join-Path $PSScriptRoot 'build-windows.ps1') @args
exit $LASTEXITCODE
