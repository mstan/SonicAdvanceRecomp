"""Build Sonic Advance (usa) with the pinned GBA builder."""
from argparse import ArgumentParser
from pathlib import Path

from gbarecomp.tools.consumer_build import main


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("rom", help="Original Sonic Advance (usa) cartridge image")
    parser.add_argument("bios", help="Retail GBA BIOS image")
    parser.add_argument("--plan", action="store_true", help="Check inputs and show build commands")
    args = parser.parse_args()
    main(["--project-root", str(Path(__file__).resolve().parent),
          "--rom", args.rom, "--bios", args.bios, "--profile", "release",
          "--usa", *(["--plan"] if args.plan else [])])
