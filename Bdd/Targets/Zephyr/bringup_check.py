"""Runs the Zephyr bring-up application under QEMU and checks what it proves.

The application logs to the Null sender alone, so Behave's scenarios do not
apply to it yet. This drives it the way they will: QEMU launched by the
harness's own target driver, the console over the emulated UART, and the
collector's output read from where the scenarios read it. It passes when the
banner arrives, the logger has logged with no error reported, the library was
built with the message size prj.conf sets, a line typed at the console is
echoed back, and the message the application sends is in the collector's
output.

Usage, from the repository root, in the Zephyr BDD container:

    python3 Bdd/Targets/Zephyr/bringup_check.py <zephyr.elf>
"""

import os
import queue
import sys
import threading
import time
import types

sys.path.insert(
    0,
    os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "features", "steps"),
)
import target_driver  # noqa: E402  (the path above has to be set first)

BANNER = "SolidSyslog Zephyr bring-up"
LOGGED = "logger: logged to the Null sender, 0 errors reported"
MESSAGE_SIZE_SYMBOL = "CONFIG_SOLIDSYSLOG_MAX_MESSAGE_SIZE"
ECHOED_LINE = "hello"
SENT_MESSAGE = "reached the collector from Zephyr"
BOOT_SECONDS = 30
ANSWER_SECONDS = 10
DELIVERY_SECONDS = 10
PRJ_CONF = os.path.join(os.path.dirname(os.path.abspath(__file__)), "prj.conf")


def configured(symbol):
    """What prj.conf sets a Kconfig symbol to."""
    with open(PRJ_CONF, encoding="utf-8") as settings:
        for line in settings:
            if line.startswith(symbol + "="):
                return line.split("=", 1)[1].strip()
    raise KeyError(f"prj.conf does not set {symbol}")


class Target:
    """The application under QEMU, with its console as lines."""

    def __init__(self, binary):
        # "freertos" is the harness's name for a cross-built ELF run under QEMU.
        context = types.SimpleNamespace(target="freertos", example_binary=binary)
        self._process = target_driver.spawn_example_process(context)
        self._lines = queue.Queue()
        self.seen = []
        threading.Thread(target=self._read, daemon=True).start()

    def _read(self):
        for line in self._process.stdout:
            self._lines.put(line.rstrip("\r\n"))

    def type(self, line):
        self._process.stdin.write(line + "\n")
        self._process.stdin.flush()

    def shows(self, text, seconds):
        """True once a console line contains text, within seconds."""
        return self._shows_a_line(lambda line: text in line, seconds)

    def shows_line(self, text, seconds):
        """True once a console line is text and nothing more, within seconds."""
        return self._shows_a_line(lambda line: line == text, seconds)

    def _shows_a_line(self, wanted, seconds):
        deadline = time.monotonic() + seconds
        while time.monotonic() < deadline:
            try:
                line = self._lines.get(timeout=0.1)
            except queue.Empty:
                continue
            self.seen.append(line)
            if wanted(line):
                return True
        return False

    def stop(self):
        self._process.kill()
        self._process.wait(timeout=10)


def collector_received(received_log, start, text, seconds):
    """True once text is in what the collector wrote after byte start."""
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        if os.path.exists(received_log):
            with open(received_log, encoding="utf-8", errors="replace") as log:
                log.seek(start)
                if text in log.read():
                    return True
        time.sleep(0.1)
    return False


def size_of(path):
    return os.path.getsize(path) if os.path.exists(path) else 0


def check(target, received_log):
    """The first thing that failed, or None."""
    if not target.shows(BANNER, BOOT_SECONDS):
        return f"no banner within {BOOT_SECONDS} seconds"
    if not target.shows(LOGGED, ANSWER_SECONDS):
        return "the logger did not log to the Null sender with no error reported"
    size = configured(MESSAGE_SIZE_SYMBOL)
    if not target.shows_line(f"logger: maximum message size {size}", ANSWER_SECONDS):
        return f"the library was not built with the message size prj.conf sets, {size}"
    target.type(ECHOED_LINE)
    if not target.shows(f"echo: {ECHOED_LINE}", ANSWER_SECONDS):
        return "the console did not echo the line typed"
    start = size_of(received_log)
    target.type("send")
    if not target.shows("send: sent", ANSWER_SECONDS):
        return "the application did not send its message"
    if not collector_received(received_log, start, SENT_MESSAGE, DELIVERY_SECONDS):
        return f"the message did not reach the collector's output, {received_log}"
    return None


def main():
    if len(sys.argv) != 2:
        print(__doc__, file=sys.stderr)
        return 2
    received_log = os.environ.get("RECEIVED_LOG", "Bdd/output/received.log")
    target = Target(sys.argv[1])
    try:
        failure = check(target, received_log)
    finally:
        target.stop()
    for line in target.seen:
        print(f"target: {line}")
    if failure is not None:
        print(f"Zephyr bring-up: FAILED, {failure}", file=sys.stderr)
        return 1
    print("Zephyr bring-up: the banner, the logger, the tunable, the echo and the message at the collector all passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
