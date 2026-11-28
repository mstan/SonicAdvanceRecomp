#!/usr/bin/env python3
"""Use the build/release driver from this title's pinned engine."""
import argparse
from pathlib import Path
import runpy
import sys

ROOT = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(add_help=False)
parser.add_argument("--engine", type=Path, default=ROOT / "gbarecomp")
engine, _ = parser.parse_known_args()
sys.argv[1:1] = ["--project-root", str(ROOT)]
runpy.run_path(str(engine.engine / "tools/consumer_package.py"), run_name="__main__")
