#!/usr/bin/env python3
"""Hold the Zephyr module's Kconfig to the library's tunables header."""

import argparse
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent

HEADER = "Core/Interface/SolidSyslogTunablesDefaults.h"
KCONFIG = "zephyr/Kconfig"

TUNABLE = re.compile(r"^#define (SOLIDSYSLOG_\w+)", re.MULTILINE)
SYMBOL = re.compile(r"^config (\w+)", re.MULTILINE)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=pathlib.Path, default=ROOT)
    root = parser.parse_args(argv).root.resolve()

    tunables = TUNABLE.findall((root / HEADER).read_text(encoding="utf-8"))
    symbols = SYMBOL.findall((root / KCONFIG).read_text(encoding="utf-8"))
    missing = [name for name in tunables if name not in symbols]
    for name in missing:
        print(f"  {name} has no symbol in {KCONFIG}")
    return 1 if missing else 0


if __name__ == "__main__":
    sys.exit(main())
