#!/usr/bin/env python3
"""Hold the Zephyr module's Kconfig to the library's tunables header.

A Zephyr build sets the library's tunables from Kconfig, so zephyr/Kconfig
repeats names and defaults that Core/Interface/SolidSyslogTunablesDefaults.h
owns. This keeps the two from drifting. Every tunable the header defines, which
is every SOLIDSYSLOG_ macro it gives a value, is in exactly one of two places:

    zephyr/Kconfig   an int symbol of the tunable's name, with its default
    NO_SYMBOL below  a tunable nothing in a Zephyr build reads

A tunable added to the header fails here until it is given one or the other,
and so does a symbol or a listed name the header no longer defines. The module
takes a tunable from the header only where its value is digits with a U suffix,
so a symbol's tunable written any other way fails too. A symbol that is not an
int is the module's own and is not looked at.

Run:  python3 scripts/check_zephyr_kconfig.py
      python3 scripts/check_zephyr_kconfig.py --root /path/to/checkout
"""

import argparse
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent

HEADER = "Core/Interface/SolidSyslogTunablesDefaults.h"
KCONFIG = "zephyr/Kconfig"

# A symbol arrives with the Zephyr class that reads its tunable. The last four
# are another platform's own and never get one.
NO_SYMBOL = (
    "SOLIDSYSLOG_MUTEX_POOL_SIZE",
    "SOLIDSYSLOG_DATAGRAM_POOL_SIZE",
    "SOLIDSYSLOG_RESOLVER_POOL_SIZE",
    "SOLIDSYSLOG_FILE_POOL_SIZE",
    "SOLIDSYSLOG_TCP_STREAM_POOL_SIZE",
    "SOLIDSYSLOG_NOR_FLASH_POOL_SIZE",
    "SOLIDSYSLOG_DNS_RESOLVE_TIMEOUT_MS",
    "SOLIDSYSLOG_ATOMIC_COUNTER_POOL_SIZE",
    "SOLIDSYSLOG_TLS_STREAM_POOL_SIZE",
    "SOLIDSYSLOG_TLS_CREDENTIALS_POOL_SIZE",
    "SOLIDSYSLOG_HMAC_SHA256_POLICY_POOL_SIZE",
    "SOLIDSYSLOG_AES_GCM_POLICY_POOL_SIZE",
    "SOLIDSYSLOG_MAX_HMAC_KEY_SIZE",
    "SOLIDSYSLOG_ADDRESS_POOL_SIZE",
    "SOLIDSYSLOG_TCP_CONNECT_TIMEOUT_MS",
    "SOLIDSYSLOG_DATAGRAM_RESOLVE_WAIT_MS",
    "SOLIDSYSLOG_TCP_KEEPALIVE_IDLE_SECONDS",
    "SOLIDSYSLOG_TCP_KEEPALIVE_INTERVAL_SECONDS",
    "SOLIDSYSLOG_TCP_KEEPALIVE_PROBE_COUNT",
    "SOLIDSYSLOG_TLS_HANDSHAKE_TIMEOUT_MS",
    "SOLIDSYSLOG_POSIX_MESSAGE_QUEUE_BUFFER_POOL_SIZE",
    "SOLIDSYSLOG_LWIP_RAW_TCP_CONNECT_POLL_MS",
    "SOLIDSYSLOG_LWIP_RAW_DNS_RESOLVE_POLL_MS",
    "SOLIDSYSLOG_LWIP_RAW_TCP_RX_QUEUE_SIZE",
)

TUNABLE = re.compile(r"^#define (SOLIDSYSLOG_\w+) (\S.*)$", re.MULTILINE)
DECIMAL = re.compile(r"(\d+)U")
SYMBOL = re.compile(r"^config (\w+)\n((?:\t.*\n?)*)", re.MULTILINE)
INTEGER = re.compile(r"^\tint\b", re.MULTILINE)
DEFAULT = re.compile(r"^\tdefault (\S+)$", re.MULTILINE)


def header_tunables(text):
    """Each tunable's value, as the header writes it."""
    return dict(TUNABLE.findall(text))


def decimal_default(value):
    """The number in a value the module can read, or None."""
    decimal = DECIMAL.fullmatch(value)
    return decimal.group(1) if decimal else None


def integer_symbols(text):
    """Each int symbol's default, or None where it has none."""
    symbols = {}
    for name, body in SYMBOL.findall(text):
        if INTEGER.search(body):
            default = DEFAULT.search(body)
            symbols[name] = default.group(1) if default else None
    return symbols


def disagreements(tunables, symbols, no_symbol):
    faults = []
    for name, value in tunables.items():
        default = decimal_default(value)
        if name in no_symbol:
            if name in symbols:
                faults.append(f"{name} is listed as having no symbol, and {KCONFIG} has one")
        elif name not in symbols:
            faults.append(f"{name} has no symbol in {KCONFIG}")
        elif default is None:
            faults.append(f"{name} is written {value} in the header, and the module reads only digits with a U suffix")
        elif symbols[name] is None:
            faults.append(f"{name} defaults to {default} in the header and has no default in {KCONFIG}")
        elif symbols[name] != default:
            faults.append(f"{name} defaults to {default} in the header and {symbols[name]} in {KCONFIG}")
    for name in symbols:
        if name not in tunables:
            faults.append(f"{name} is a symbol in {KCONFIG}, and the header does not define it")
    for name in no_symbol:
        if name not in tunables:
            faults.append(f"{name} is listed as having no symbol, and the header does not define it")
    return faults


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=pathlib.Path, default=ROOT)
    root = parser.parse_args(argv).root.resolve()

    tunables = header_tunables((root / HEADER).read_text(encoding="utf-8"))
    symbols = integer_symbols((root / KCONFIG).read_text(encoding="utf-8"))
    faults = disagreements(tunables, symbols, NO_SYMBOL)

    if not faults:
        listed = sum(1 for name in tunables if name in NO_SYMBOL)
        print(
            f"Zephyr Kconfig agrees with the tunables header: {len(tunables) - listed} with a symbol, "
            f"{listed} listed as having none."
        )
        return 0

    print(f"Zephyr Kconfig disagrees with the tunables header: {len(faults)}")
    for fault in faults:
        print(f"  {fault}")
    print("Give each tunable a symbol with the header's default, or a place in NO_SYMBOL in scripts/check_zephyr_kconfig.py.")
    return 1


if __name__ == "__main__":
    sys.exit(main())
