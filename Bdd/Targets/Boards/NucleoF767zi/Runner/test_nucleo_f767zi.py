"""Tests for what a run reads from the board and its build (nucleo_f767zi.py).

Run:  python -m unittest discover -s Bdd/Targets/Boards/NucleoF767zi/Runner -p 'test_*.py'
"""

import os
import sys
import time
import unittest
import unittest.mock

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import nucleo_f767zi  # noqa: E402
import serial_console  # noqa: E402
from test_serial_console import FakePort  # noqa: E402


BANNER = (
    "\r\nSolidSyslog BDD target on NUCLEO-F767ZI, image CMSIS_LWIP, commit 0123456789\r\n"
    "[board] link up\r\nSolidSyslog> "
)
COMMIT = "0123456789abcdef0123456789abcdef01234567"


class BannerTest(unittest.TestCase):
    def test_the_image_under_test_built_from_the_commit_under_test_is_accepted(self):
        nucleo_f767zi.check_image(BANNER, "CMSIS_LWIP", COMMIT)

    def test_an_image_built_from_another_commit_is_refused(self):
        with self.assertRaisesRegex(RuntimeError, "0123456789.*fedcba9876"):
            nucleo_f767zi.check_image(BANNER, "CMSIS_LWIP", "fedcba9876543210fedcba9876543210fedcba98")

    # The build marks a tree with uncommitted changes.
    def test_an_image_built_from_a_changed_tree_is_refused(self):
        dirty = BANNER.replace("0123456789", "0123456789-dirty")

        with self.assertRaisesRegex(RuntimeError, "0123456789-dirty"):
            nucleo_f767zi.check_image(dirty, "CMSIS_LWIP", COMMIT)

    # Several images are built from one commit, and a run tests one of them.
    def test_another_image_built_from_the_commit_under_test_is_refused(self):
        with self.assertRaisesRegex(RuntimeError, "CMSIS_LWIP.*FREERTOS_LWIP"):
            nucleo_f767zi.check_image(BANNER, "FREERTOS_LWIP", COMMIT)

    def test_a_board_that_shows_no_banner_is_refused(self):
        with self.assertRaisesRegex(RuntimeError, "no banner"):
            nucleo_f767zi.check_image("SolidSyslog> ", "CMSIS_LWIP", COMMIT)


class RunSettingsTest(unittest.TestCase):
    def test_the_image_under_test_is_the_one_the_run_names(self):
        with unittest.mock.patch.dict(os.environ, {"NUCLEO_F767ZI_IMAGE": "CMSIS_LWIP"}):
            self.assertEqual("CMSIS_LWIP", nucleo_f767zi.image_under_test())

    def test_a_run_that_names_no_image_is_refused(self):
        with unittest.mock.patch.dict(os.environ):
            os.environ.pop("NUCLEO_F767ZI_IMAGE", None)

            with self.assertRaisesRegex(RuntimeError, "NUCLEO_F767ZI_IMAGE"):
                nucleo_f767zi.image_under_test()

    def test_the_build_directory_is_the_one_the_run_names(self):
        with unittest.mock.patch.dict(os.environ, {"NUCLEO_F767ZI_BUILD_DIR": "build/somewhere"}):
            self.assertEqual("build/somewhere", nucleo_f767zi.build_directory())

    # Each image has its own build directory, so there is no default.
    def test_a_run_that_names_no_build_directory_is_refused(self):
        with unittest.mock.patch.dict(os.environ):
            os.environ.pop("NUCLEO_F767ZI_BUILD_DIR", None)

            with self.assertRaisesRegex(RuntimeError, "NUCLEO_F767ZI_BUILD_DIR"):
                nucleo_f767zi.build_directory()


class OutputToPromptTest(unittest.TestCase):
    def setUp(self):
        self.port = FakePort()
        self.console = serial_console.SerialConsole(self.port, lambda: None)
        self.addCleanup(self.console.kill)

    def test_everything_the_board_shows_up_to_its_prompt_is_returned(self):
        self.port.arrived.put(b"banner\r\nSolid")
        self.port.arrived.put(b"Syslog> ")

        self.assertEqual("banner\r\nSolidSyslog> ", nucleo_f767zi.output_to_prompt(self.console, 5))

    def test_a_board_that_never_shows_its_prompt_is_refused_with_what_it_did_show(self):
        self.port.arrived.put(b"[board] link down\r\n")

        with self.assertRaisesRegex(TimeoutError, "link down"):
            nucleo_f767zi.output_to_prompt(self.console, 0.2)


class TellTheTimeTest(unittest.TestCase):
    def setUp(self):
        self.port = FakePort()
        self.console = serial_console.SerialConsole(self.port, lambda: None)
        self.addCleanup(self.console.kill)
        self.waited = []

    def tell(self, now):
        nucleo_f767zi.tell_the_time(self.console, 5, now=lambda: now, wait=self.waited.append)

    def test_the_board_is_told_the_time_in_whole_seconds(self):
        self.port.arrived.put(b"SolidSyslog> ")

        self.tell(1794657600.0)

        self.assertEqual(b"set time 1794657600\n", self.port.written)

    # The board treats the second it is given as just beginning.
    def test_the_board_is_told_as_a_second_starts(self):
        self.port.arrived.put(b"SolidSyslog> ")

        self.tell(1794657600.25)

        self.assertEqual([0.75], self.waited)

    # The second told is the one the wait ended in, not the one it began in.
    def test_the_time_is_read_again_after_the_wait(self):
        self.port.arrived.put(b"SolidSyslog> ")
        readings = iter([1794657600.25, 1794657601.0])

        nucleo_f767zi.tell_the_time(self.console, 5, now=lambda: next(readings), wait=self.waited.append)

        self.assertEqual([0.75], self.waited)
        self.assertEqual(b"set time 1794657601\n", self.port.written)

    # A wait may end a little before the second does.
    def test_the_second_told_is_the_nearest(self):
        self.port.arrived.put(b"SolidSyslog> ")

        self.tell(1794657600.999)

        self.assertEqual(b"set time 1794657601\n", self.port.written)

    def test_a_board_that_refuses_the_time_is_refused(self):
        self.port.arrived.put(b"set: invalid\r\nSolidSyslog> ")

        with self.assertRaisesRegex(RuntimeError, "did not take the time"):
            self.tell(1794657600.0)


def name_no_store_path(test):
    environment = unittest.mock.patch.dict(os.environ)
    environment.start()
    test.addCleanup(environment.stop)
    os.environ.pop("NUCLEO_F767ZI_STORE_PATH", None)


class WipeTheDiskTest(unittest.TestCase):
    def setUp(self):
        self.port = FakePort()
        self.console = serial_console.SerialConsole(self.port, lambda: None)
        self.addCleanup(self.console.kill)
        name_no_store_path(self)

    def test_the_board_is_asked_to_wipe_its_disk(self):
        self.port.arrived.put(b"SolidSyslog> ")

        nucleo_f767zi.wipe_the_disk(self.console, 5)

        self.assertEqual(b"set store wipe\n", self.port.written)

    def test_a_board_that_does_not_wipe_its_disk_is_refused_with_what_it_showed(self):
        self.port.arrived.put(b"[board] disk: the card did not start: no answer\r\nset: invalid\r\nSolidSyslog> ")

        with self.assertRaisesRegex(RuntimeError, "did not wipe its disk.*no answer"):
            nucleo_f767zi.wipe_the_disk(self.console, 5)

    def test_the_store_path_the_run_names_is_told_before_the_wipe(self):
        self.port.arrived.put(b"set store-path=/lfs/STORE\r\nSolidSyslog> ")
        self.port.arrived.put(b"set store=wipe\r\nSolidSyslog> ")

        with unittest.mock.patch.dict(os.environ, {"NUCLEO_F767ZI_STORE_PATH": "/lfs/STORE"}):
            nucleo_f767zi.wipe_the_disk(self.console, 5)

        self.assertEqual(b"set store-path /lfs/STORE\nset store wipe\n", self.port.written)

    def test_a_wipe_is_given_the_time_to_erase_a_full_store(self):
        with unittest.mock.patch.object(nucleo_f767zi, "output_to_prompt", return_value="SolidSyslog> ") as waited:
            nucleo_f767zi.wipe_the_disk(self.console, 5)

        waited.assert_called_once_with(self.console, 120)


class StorePathTest(unittest.TestCase):
    def setUp(self):
        self.port = FakePort()
        self.console = serial_console.SerialConsole(self.port, lambda: None)
        self.addCleanup(self.console.kill)

    def test_the_board_is_told_the_store_path_the_run_names(self):
        self.port.arrived.put(b"set store-path=/lfs/STORE\r\nSolidSyslog> ")

        with unittest.mock.patch.dict(os.environ, {"NUCLEO_F767ZI_STORE_PATH": "/lfs/STORE"}):
            nucleo_f767zi.name_the_store_path(self.console, 5)

        self.assertEqual(b"set store-path /lfs/STORE\n", self.port.written)

    def test_a_run_that_names_no_store_path_tells_the_board_nothing(self):
        with unittest.mock.patch.dict(os.environ):
            os.environ.pop("NUCLEO_F767ZI_STORE_PATH", None)

            nucleo_f767zi.name_the_store_path(self.console, 5)

        self.assertEqual(b"", self.port.written)

    def test_a_board_that_refuses_the_store_path_is_refused_with_what_it_showed(self):
        self.port.arrived.put(b"set: invalid\r\nSolidSyslog> ")

        with unittest.mock.patch.dict(os.environ, {"NUCLEO_F767ZI_STORE_PATH": "/lfs/STORE"}):
            with self.assertRaisesRegex(RuntimeError, "did not take the store path.*set: invalid"):
                nucleo_f767zi.name_the_store_path(self.console, 5)


class UseTheFileStoreTest(unittest.TestCase):
    def setUp(self):
        self.port = FakePort()
        self.console = serial_console.SerialConsole(self.port, lambda: None)
        self.addCleanup(self.console.kill)
        name_no_store_path(self)

    def test_the_board_is_asked_for_the_file_store(self):
        self.port.arrived.put(b"SolidSyslog> ")

        nucleo_f767zi.use_the_file_store(self.console, 5)

        self.assertEqual(b"set store file\n", self.port.written)

    def test_a_board_that_does_not_take_the_file_store_is_refused(self):
        self.port.arrived.put(b"set: invalid\r\nSolidSyslog> ")

        with self.assertRaisesRegex(RuntimeError, "did not take the file store"):
            nucleo_f767zi.use_the_file_store(self.console, 5)

    def test_the_store_path_the_run_names_is_told_before_the_file_store_is_asked_for(self):
        self.port.arrived.put(b"set store-path=/lfs/STORE\r\nSolidSyslog> ")
        self.port.arrived.put(b"set store=file\r\nSolidSyslog> ")

        with unittest.mock.patch.dict(os.environ, {"NUCLEO_F767ZI_STORE_PATH": "/lfs/STORE"}):
            nucleo_f767zi.use_the_file_store(self.console, 5)

        self.assertEqual(b"set store-path /lfs/STORE\nset store file\n", self.port.written)


class StoreReportTest(unittest.TestCase):
    def setUp(self):
        self.port = FakePort()
        self.console = serial_console.SerialConsole(self.port, lambda: None)
        self.addCleanup(self.console.kill)

    def test_the_board_is_asked_for_its_report(self):
        self.port.arrived.put(b"SolidSyslog> ")

        nucleo_f767zi.store_report(self.console, 5)

        self.assertEqual(b"set store report\n", self.port.written)

    def test_the_counts_the_board_gives_are_returned(self):
        self.port.arrived.put(b"[store] flash: erases 12, programs 340, reads 5120\r\nset store=report\r\nSolidSyslog> ")

        self.assertEqual({"erases": 12, "programs": 340, "reads": 5120}, nucleo_f767zi.store_report(self.console, 5))

    def test_an_image_that_does_not_count_gives_none(self):
        self.port.arrived.put(b"set: invalid\r\nSolidSyslog> ")

        self.assertIsNone(nucleo_f767zi.store_report(self.console, 5))


# The ST-LINK buffers what the board printed while the port was closed, and
# delivers it when the port opens.
class DiscardTest(unittest.TestCase):
    def test_what_the_port_held_before_the_reset_is_discarded(self):
        port = FakePort()
        port.arrived.put(b"commit 0000000000\r\n")
        port.arrived.put(b"SolidSyslog> ")

        nucleo_f767zi.discard_until_quiet(port, 0.05, 5)

        self.assertTrue(port.arrived.empty())

    def test_a_quiet_port_is_left_once_it_has_been_quiet_for_the_time_given(self):
        port = FakePort()
        started = time.monotonic()

        nucleo_f767zi.discard_until_quiet(port, 0.05, 5)

        self.assertGreaterEqual(time.monotonic() - started, 0.05)

    def test_a_board_that_never_falls_quiet_is_refused(self):
        port = FakePort()
        port.read = lambda: b"tick\r\n"

        with self.assertRaisesRegex(RuntimeError, "not been quiet"):
            nucleo_f767zi.discard_until_quiet(port, 0.05, 0.2)


# The banner is the first thing a boot prints, so a board that shows none
# soon after a reset has not started.
class ResetTest(unittest.TestCase):
    def setUp(self):
        self.port = FakePort()
        self.resets = 0
        self.reports = []
        self.starts_from_reset = 1
        self.shown_at_a_reset = [b"\r\nSolidSyslog BDD target on NUCLEO\r\n[board] link up"]

    def reset(self):
        self.resets += 1
        if self.resets >= self.starts_from_reset:
            for shown in self.shown_at_a_reset:
                self.port.arrived.put(shown)
        return "MCU Reset"

    def reset_until_started(self):
        return nucleo_f767zi.reset_until_started(self.port, self.reset, 0.05, 0.05, 3, self.reports.append)

    def test_a_board_that_starts_is_reset_once_and_nothing_is_reported(self):
        self.reset_until_started()

        self.assertEqual(1, self.resets)
        self.assertEqual([], self.reports)

    def test_what_the_board_showed_from_its_banner_on_is_returned(self):
        self.shown_at_a_reset = [b"\r\nSolidSyslog BDD tar", b"get on NUCLEO\r\n[board] link up\r\n"]

        self.assertEqual(b"SolidSyslog BDD target on NUCLEO\r\n[board] link up\r\n", self.reset_until_started())

    # The previous boot can still be printing when the reset is requested,
    # and its prompt would be mistaken for this boot's.
    def test_what_the_boot_before_showed_ahead_of_the_banner_is_discarded(self):
        self.shown_at_a_reset = [b"[board] link up\r\nSolidSyslog> ", b"\r\nSolidSyslog BDD target on NUCLEO\r\n[board] link up"]

        self.assertEqual(b"SolidSyslog BDD target on NUCLEO\r\n[board] link up", self.reset_until_started())

    def test_a_board_that_shows_no_banner_is_reset_again_and_reported(self):
        self.starts_from_reset = 2

        self.reset_until_started()

        self.assertEqual(2, self.resets)
        self.assertEqual(1, len(self.reports))
        self.assertRegex(self.reports[0], "showed no banner.*reset 1.*MCU Reset")

    def test_the_report_holds_what_the_board_showed_instead(self):
        self.port.arrived.put(b"SolidSyslog> ")
        self.starts_from_reset = 2

        self.reset_until_started()

        self.assertRegex(self.reports[0], "It showed b'SolidSyslog> '")

    def test_a_board_that_never_shows_a_banner_is_refused(self):
        self.starts_from_reset = 99

        with self.assertRaisesRegex(RuntimeError, "no banner after any of 3 resets"):
            self.reset_until_started()

        self.assertEqual(3, self.resets)


# A boot reports its link before its prompt, so a board that shows a banner
# and no link has started without its network.
class ResetWithoutALinkTest(unittest.TestCase):
    def setUp(self):
        self.port = FakePort()
        self.resets = 0
        self.reports = []
        self.links_from_reset = 1

    def reset(self):
        self.resets += 1
        self.port.arrived.put(b"\r\nSolidSyslog BDD target on NUCLEO\r\n")
        if self.resets >= self.links_from_reset:
            self.port.arrived.put(b"[board] link up\r\n")
        return "MCU Reset"

    def reset_until_started(self):
        return nucleo_f767zi.reset_until_started(self.port, self.reset, 0.05, 0.05, 3, self.reports.append)

    def test_a_board_that_shows_no_link_is_reset_again_and_reported(self):
        self.links_from_reset = 2

        self.reset_until_started()

        self.assertEqual(2, self.resets)
        self.assertEqual(1, len(self.reports))
        self.assertRegex(self.reports[0], "showed no link.*reset 1.*It showed b'.*SolidSyslog BDD target.*MCU Reset")

    def test_a_board_that_never_shows_a_link_is_refused(self):
        self.links_from_reset = 99

        with self.assertRaisesRegex(RuntimeError, "no link after any of 3 resets"):
            self.reset_until_started()

        self.assertEqual(3, self.resets)

    # The boot before may have reported its link after the reset was asked for.
    def test_a_link_the_boot_before_reported_is_not_this_boot_s(self):
        self.links_from_reset = 2
        self.port.arrived.put(b"[board] link up\r\n")

        self.reset_until_started()

        self.assertEqual(2, self.resets)


class ProbeTest(unittest.TestCase):
    def setUp(self):
        self.asked = 0
        self.reports = []
        self.answers_from_attempt = 1
        self.waits = []

    def ask_probe(self):
        self.asked += 1
        if self.asked >= self.answers_from_attempt:
            return 0, "MCU Reset"
        return 1, "Error: No STM32 target found"

    def reset(self):
        return nucleo_f767zi.reset_through_probe(self.ask_probe, 3, self.reports.append, self.waits.append)

    def test_a_probe_that_resets_the_board_is_asked_once_and_what_it_said_is_returned(self):
        self.assertEqual("MCU Reset", self.reset())

        self.assertEqual(1, self.asked)
        self.assertEqual([], self.reports)

    def test_a_probe_that_fails_is_asked_again_and_reported_with_what_it_said(self):
        self.answers_from_attempt = 2

        self.assertEqual("MCU Reset", self.reset())

        self.assertEqual(1, len(self.reports))
        self.assertRegex(self.reports[0], "probe did not reset.*attempt 1.*No STM32 target found")

    def test_a_probe_that_never_resets_the_board_is_refused_with_what_it_last_said(self):
        self.answers_from_attempt = 99

        with self.assertRaisesRegex(RuntimeError, "3 attempts.*No STM32 target found"):
            self.reset()

        self.assertEqual(3, self.asked)

    def test_a_probe_that_fails_is_given_a_second_before_it_is_asked_again(self):
        self.answers_from_attempt = 3

        self.reset()

        self.assertEqual([1, 1], self.waits)

    def test_a_probe_that_resets_the_board_is_not_waited_for(self):
        self.reset()

        self.assertEqual([], self.waits)


class ConsoleAfterResetTest(unittest.TestCase):
    def setUp(self):
        self.port = FakePort()
        self.shown_at_reset = b"SolidSyslog BDD target on NUCLEO\r\n[board] link up\r\n"
        waits = unittest.mock.patch.multiple(
            nucleo_f767zi, _QUIET_SECONDS=0.05, _BANNER_WAIT_SECONDS=0.05, _LINK_WAIT_SECONDS=0.05, _RESET_ATTEMPTS=1
        )
        waits.start()
        self.addCleanup(waits.stop)

    def reset(self):
        self.port.arrived.put(self.shown_at_reset)
        return "MCU Reset"

    def test_the_console_starts_with_the_banner_the_reset_drew(self):
        console = nucleo_f767zi.console_after_reset(self.port, self.reset, None)
        self.addCleanup(console.kill)

        self.assertEqual(self.shown_at_reset, os.read(console.stdout.fileno(), len(self.shown_at_reset)))

    # A port left open cannot be opened by a later scenario.
    def test_a_board_that_does_not_start_leaves_the_port_closed(self):
        self.shown_at_reset = b""

        with self.assertRaises(RuntimeError):
            nucleo_f767zi.console_after_reset(self.port, self.reset, None)

        self.assertTrue(self.port.closed)


class BoardAddressTest(unittest.TestCase):
    def test_the_address_is_the_one_the_image_was_configured_with(self):
        cache = "CMAKE_BUILD_TYPE:STRING=Debug\nSOLIDSYSLOG_BDD_BOARD_IP:STRING=192.0.2.2\nSOLIDSYSLOG_BDD_BOARD_NETMASK:STRING=255.255.255.0\n"

        self.assertEqual("192.0.2.2", nucleo_f767zi.board_address_in(cache))

    def test_a_cache_with_no_address_is_refused(self):
        with self.assertRaisesRegex(RuntimeError, "SOLIDSYSLOG_BDD_BOARD_IP"):
            nucleo_f767zi.board_address_in("CMAKE_BUILD_TYPE:STRING=Debug\n")


class CollectorAddressTest(unittest.TestCase):
    def test_the_ipv4_address_is_the_one_the_image_was_configured_with(self):
        cache = "SOLIDSYSLOG_BDD_BOARD_IP:STRING=192.0.2.2\nSOLIDSYSLOG_BDD_BOARD_ORACLE:STRING=192.0.2.1\n"

        self.assertEqual("192.0.2.1", nucleo_f767zi.collector_address_in(cache))

    def test_a_cache_with_no_collector_address_is_refused(self):
        with self.assertRaisesRegex(RuntimeError, "SOLIDSYSLOG_BDD_BOARD_ORACLE"):
            nucleo_f767zi.collector_address_in("SOLIDSYSLOG_BDD_BOARD_IP:STRING=192.0.2.2\n")

    def test_the_ipv6_address_is_the_one_the_run_names(self):
        with unittest.mock.patch.dict(os.environ, {"NUCLEO_F767ZI_COLLECTOR_IPV6_ADDRESS": "fe80::1"}):
            self.assertEqual("fe80::1", nucleo_f767zi.collector_ipv6_address())

    def test_a_run_that_names_no_ipv6_address_is_refused(self):
        with unittest.mock.patch.dict(os.environ):
            os.environ.pop("NUCLEO_F767ZI_COLLECTOR_IPV6_ADDRESS", None)

            with self.assertRaisesRegex(RuntimeError, "NUCLEO_F767ZI_COLLECTOR_IPV6_ADDRESS"):
                nucleo_f767zi.collector_ipv6_address()


class HostnameTest(unittest.TestCase):
    CACHE = "SOLIDSYSLOG_BDD_BOARD_IP:STRING=192.0.2.2\n"

    def test_an_image_with_no_name_of_its_own_sends_its_address(self):
        with unittest.mock.patch.dict(os.environ):
            os.environ.pop("BDD_TARGET_HOSTNAME", None)

            self.assertEqual("192.0.2.2", nucleo_f767zi.hostname_sent(self.CACHE))

    def test_an_image_the_run_gives_a_name_for_sends_that_name(self):
        with unittest.mock.patch.dict(os.environ, {"BDD_TARGET_HOSTNAME": "zephyr-bdd-target"}):
            self.assertEqual("zephyr-bdd-target", nucleo_f767zi.hostname_sent(self.CACHE))


# The record is taken at the port, ahead of the pipe and threads the run reads
# through.
class RecordedPortTest(unittest.TestCase):
    def setUp(self):
        self.port = FakePort()
        self.record = []
        self.recorded = nucleo_f767zi.RecordedPort(self.port, self.record.append)

    def test_what_arrives_is_passed_on_and_recorded(self):
        self.port.arrived.put(b"SolidSyslog> ")

        self.assertEqual(b"SolidSyslog> ", self.recorded.read())
        self.assertEqual(["from the board: b'SolidSyslog> '"], self.record)

    def test_a_read_that_brings_nothing_is_not_recorded(self):
        self.assertEqual(b"", self.recorded.read())
        self.assertEqual([], self.record)

    def test_what_is_written_reaches_the_port_and_is_recorded(self):
        self.recorded.write(b"send 1")

        self.assertEqual(b"send 1", self.port.written)
        self.assertEqual(["to the board: b'send 1'"], self.record)

    def test_closing_closes_the_port_and_is_recorded(self):
        self.recorded.close()

        self.assertTrue(self.port.closed)
        self.assertEqual(["port closed"], self.record)

    def test_a_record_that_cannot_be_written_does_not_keep_the_port_open(self):
        def fails(line):
            raise OSError("the record has gone")

        recorded = nucleo_f767zi.RecordedPort(self.port, fails)

        with self.assertRaises(OSError):
            recorded.close()

        self.assertTrue(self.port.closed)

    def test_a_reset_is_recorded_with_what_the_probe_said(self):
        reset = nucleo_f767zi.recorded_reset(lambda: "MCU Reset", self.record.append)

        self.assertEqual("MCU Reset", reset())
        self.assertEqual(["reset asked of the probe", "reset done, the probe said: MCU Reset"], self.record)


if __name__ == "__main__":
    unittest.main()
