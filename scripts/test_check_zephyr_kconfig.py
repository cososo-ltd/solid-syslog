"""Tests for check_zephyr_kconfig.py, against a fake repository.

Run:  python3 -m unittest discover -s scripts -p 'test_*.py'
"""

import contextlib
import io
import os
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import check_zephyr_kconfig  # noqa: E402

HEADER = "Core/Interface/SolidSyslogTunablesDefaults.h"
KCONFIG = "zephyr/Kconfig"


def a_tunable(name, default):
    return a_tunable_written(name, f"{default}U")


def a_tunable_written(name, value):
    return f"#ifndef {name}\n#define {name} {value}\n#endif\n\n"


def a_symbol(name, default):
    return f'config {name}\n\tint "{name}"\n\tdefault {default}\n\n'


class ZephyrKconfigTest(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)
        self.given_file(HEADER)
        self.given_file(KCONFIG)
        self.given_no_symbol_for()

    def given_file(self, path, text=""):
        target = self.root / path
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(text, encoding="utf-8")

    def given_no_symbol_for(self, *names):
        patch = mock.patch.object(check_zephyr_kconfig, "NO_SYMBOL", names)
        patch.start()
        self.addCleanup(patch.stop)

    def run_main(self):
        self.output = io.StringIO()
        with contextlib.redirect_stdout(self.output):
            return check_zephyr_kconfig.main(["--root", str(self.root)])

    def test_passes_when_there_are_no_tunables(self):
        self.assertEqual(0, self.run_main())

    def test_the_headers_include_guard_is_not_a_tunable(self):
        self.given_file(HEADER, "#ifndef SOLIDSYSLOG_TUNABLES_DEFAULTS_H\n#define SOLIDSYSLOG_TUNABLES_DEFAULTS_H\n#endif\n")
        self.assertEqual(0, self.run_main())

    def test_fails_naming_a_tunable_with_no_symbol(self):
        self.given_file(HEADER, a_tunable("SOLIDSYSLOG_POOL_SIZE", 1))
        self.assertEqual(1, self.run_main())
        self.assertIn("SOLIDSYSLOG_POOL_SIZE has no symbol in zephyr/Kconfig", self.output.getvalue())

    def test_fails_naming_a_tunable_with_no_symbol_however_its_value_is_written(self):
        self.given_file(HEADER, a_tunable_written("SOLIDSYSLOG_POOL_SIZE", "0x2U"))
        self.assertEqual(1, self.run_main())
        self.assertIn("SOLIDSYSLOG_POOL_SIZE has no symbol in zephyr/Kconfig", self.output.getvalue())

    def test_passes_when_a_tunable_has_a_symbol_with_its_default(self):
        self.given_file(HEADER, a_tunable("SOLIDSYSLOG_POOL_SIZE", 1))
        self.given_file(KCONFIG, a_symbol("SOLIDSYSLOG_POOL_SIZE", 1))
        self.assertEqual(0, self.run_main())

    def test_fails_when_a_symbols_default_is_not_the_headers(self):
        self.given_file(HEADER, a_tunable("SOLIDSYSLOG_MAX_MESSAGE_SIZE", 480))
        self.given_file(KCONFIG, a_symbol("SOLIDSYSLOG_MAX_MESSAGE_SIZE", 512))
        self.assertEqual(1, self.run_main())
        self.assertIn(
            "SOLIDSYSLOG_MAX_MESSAGE_SIZE defaults to 480 in the header and 512 in zephyr/Kconfig",
            self.output.getvalue(),
        )

    def test_fails_when_a_symbols_tunable_is_not_written_as_the_module_reads_it(self):
        self.given_file(HEADER, a_tunable_written("SOLIDSYSLOG_POOL_SIZE", "0x2U"))
        self.given_file(KCONFIG, a_symbol("SOLIDSYSLOG_POOL_SIZE", 2))
        self.assertEqual(1, self.run_main())
        self.assertIn(
            "SOLIDSYSLOG_POOL_SIZE is written 0x2U in the header, and the module reads only digits with a U suffix",
            self.output.getvalue(),
        )

    def test_fails_when_a_tunables_symbol_has_no_default(self):
        self.given_file(HEADER, a_tunable("SOLIDSYSLOG_POOL_SIZE", 1))
        self.given_file(KCONFIG, 'config SOLIDSYSLOG_POOL_SIZE\n\tint "Loggers"\n')
        self.assertEqual(1, self.run_main())
        self.assertIn("SOLIDSYSLOG_POOL_SIZE defaults to 1 in the header and has no default in zephyr/Kconfig", self.output.getvalue())

    def test_passes_when_a_tunable_with_no_symbol_is_listed_as_having_none(self):
        self.given_file(HEADER, a_tunable("SOLIDSYSLOG_TLS_STREAM_POOL_SIZE", 1))
        self.given_no_symbol_for("SOLIDSYSLOG_TLS_STREAM_POOL_SIZE")
        self.assertEqual(0, self.run_main())

    def test_fails_when_a_tunable_listed_as_having_no_symbol_has_one(self):
        self.given_file(HEADER, a_tunable("SOLIDSYSLOG_TLS_STREAM_POOL_SIZE", 1))
        self.given_file(KCONFIG, a_symbol("SOLIDSYSLOG_TLS_STREAM_POOL_SIZE", 1))
        self.given_no_symbol_for("SOLIDSYSLOG_TLS_STREAM_POOL_SIZE")
        self.assertEqual(1, self.run_main())
        self.assertIn(
            "SOLIDSYSLOG_TLS_STREAM_POOL_SIZE is listed as having no symbol, and zephyr/Kconfig has one",
            self.output.getvalue(),
        )

    def test_fails_when_the_list_names_something_the_header_does_not_define(self):
        self.given_no_symbol_for("SOLIDSYSLOG_RETIRED_POOL_SIZE")
        self.assertEqual(1, self.run_main())
        self.assertIn(
            "SOLIDSYSLOG_RETIRED_POOL_SIZE is listed as having no symbol, and the header does not define it",
            self.output.getvalue(),
        )

    def test_fails_when_a_symbol_holds_a_number_the_header_does_not_define(self):
        self.given_file(KCONFIG, a_symbol("SOLIDSYSLOG_RETIRED_POOL_SIZE", 1))
        self.assertEqual(1, self.run_main())
        self.assertIn(
            "SOLIDSYSLOG_RETIRED_POOL_SIZE is a symbol in zephyr/Kconfig, and the header does not define it",
            self.output.getvalue(),
        )

    def test_a_number_the_zephyr_pack_owns_is_not_held_to_the_header(self):
        self.given_file(KCONFIG, a_symbol("SOLIDSYSLOG_ZEPHYR_STREAM_ATTEMPTS", 3))
        self.assertEqual(0, self.run_main())

    def test_a_number_the_logger_owns_is_not_held_to_the_header(self):
        self.given_file(KCONFIG, a_symbol("SOLIDSYSLOG_LOGGER_UDP_PORT", 514))
        self.assertEqual(0, self.run_main())

    def test_a_symbol_that_is_not_a_number_is_not_held_to_the_header(self):
        self.given_file(
            KCONFIG,
            'menuconfig SOLIDSYSLOG\n\tbool "SolidSyslog"\n\n'
            'config SOLIDSYSLOG_ZEPHYR_STREAM\n\tbool "TCP stream"\n\tdefault y\n',
        )
        self.assertEqual(0, self.run_main())

    def test_a_pass_says_how_many_tunables_are_in_each_place(self):
        self.given_file(HEADER, a_tunable("SOLIDSYSLOG_POOL_SIZE", 1) + a_tunable("SOLIDSYSLOG_TLS_STREAM_POOL_SIZE", 1))
        self.given_file(KCONFIG, a_symbol("SOLIDSYSLOG_POOL_SIZE", 1))
        self.given_no_symbol_for("SOLIDSYSLOG_TLS_STREAM_POOL_SIZE")
        self.assertEqual(0, self.run_main())
        self.assertEqual(
            "Zephyr Kconfig agrees with the tunables header: 1 with a symbol, 1 listed as having none.\n",
            self.output.getvalue(),
        )

    def test_a_failure_lists_every_fault_under_a_count(self):
        self.given_file(HEADER, a_tunable("SOLIDSYSLOG_POOL_SIZE", 1) + a_tunable("SOLIDSYSLOG_MAX_PATH_SIZE", 128))
        self.assertEqual(1, self.run_main())
        self.assertEqual(
            "Zephyr Kconfig disagrees with the tunables header: 2\n"
            "  SOLIDSYSLOG_POOL_SIZE has no symbol in zephyr/Kconfig\n"
            "  SOLIDSYSLOG_MAX_PATH_SIZE has no symbol in zephyr/Kconfig\n"
            "Give each tunable a symbol with the header's default, or a place in NO_SYMBOL in scripts/check_zephyr_kconfig.py.\n",
            self.output.getvalue(),
        )


if __name__ == "__main__":
    unittest.main()
