"""Starts and stops the BDD target that BDD_TARGET names.

The feature files are the same on every target, and so is the
`SolidSyslog> ` prompt protocol each one speaks, so wait_for_prompt and
send_command in syslog_steps.py work on whatever spawn_example_process
returns. What differs is how a target is started and how it takes its
settings. Linux and Windows run a native binary with the settings in argv.
`mps2-an385` runs a cross-built image under qemu-system-arm, `native-sim` runs
a Zephyr application built as a program of this machine, `nucleo-f767zi` opens
the board's serial port and `vxworks64` goes through its runner; those take
each setting as a `set NAME VALUE` line after the prompt.

environment.before_all reads BDD_TARGET into context.target. Steps call
spawn_example_process, wait for the prompt, then apply_extra_args.
"""

import io
import os
import socket
import ssl
import subprocess
import sys
import time

from stack_marks import stack_marks_in

# An RTOS image is named by the board it runs on, whatever its RTOS: every
# image for a board is driven the same way. QEMU emulates the MPS2-AN385,
# Zephyr's native_sim board is a program of the machine Behave runs on, and
# the NUCLEO-F767ZI is driven over its serial port.
MPS2_AN385 = "mps2-an385"
NATIVE_SIM = "native-sim"
NUCLEO_F767ZI = "nucleo-f767zi"
BOARD_TARGETS = (MPS2_AN385, NATIVE_SIM, NUCLEO_F767ZI)

# Targets that run where Behave runs, from a binary built here. A remote target
# is built and run on another machine, through the VxWorks 6.4 runner, and the
# NUCLEO-F767ZI's image is already flashed.
_LOCAL_TARGETS = ("linux", "windows", MPS2_AN385, NATIVE_SIM)

# Targets configured by `set NAME VALUE` lines after the prompt, rather than by
# argv.
_SET_LINE_TARGETS = BOARD_TARGETS + ("vxworks64",)

# The targets whose interactive task prints its stack high-water marks as `quit` ends it.
STACK_MARK_TARGETS = BOARD_TARGETS

_VXWORKS64_RUNNER_DIR = os.path.join(
    os.path.dirname(os.path.abspath(__file__)), "..", "..", "Targets", "VxWorks64", "Runner"
)
_VXWORKS64_RUNNER_HOME = os.path.join(os.path.expanduser("~"), ".solidsyslog-runner")
_VXWORKS64_SERVICE_URL = "https://127.0.0.1:8765"
_VXWORKS64_CONSOLE_PORT = 8766
# Boot takes seconds; the runner collects the start job on its next poll.
_VXWORKS64_CONNECT_TIMEOUT_SECONDS = 120
_VXWORKS64_JOB_TIMEOUT_SECONDS = 300
# The QEMU target loses console input that arrives faster than it takes it, or
# resets, so the console types as a person would: each line after the target's
# prompt for the last, and at 9600 baud, whose bursts of one host tick (about 14
# bytes) fit the UART's 16-byte receive FIFO.
_VXWORKS64_CONSOLE_BAUD = 9600
_VXWORKS64_PROMPT = b"SolidSyslog> "
_VXWORKS64_BUILD_TIMEOUT_SECONDS = 1800

_NUCLEO_F767ZI_RUNNER_DIR = os.path.join(
    os.path.dirname(os.path.abspath(__file__)), "..", "..", "Targets", "Boards", "NucleoF767zi", "Runner"
)
# From reset to prompt, which includes a few seconds for the network.
_NUCLEO_F767ZI_BOOT_TIMEOUT_SECONDS = 60
_NUCLEO_F767ZI_ANSWER_TIMEOUT_SECONDS = 30


# The `set` name each command-line flag becomes on a target that takes `set`
# lines. Only the flags the features pass are here, and apply_extra_args
# refuses any other, so a new flag fails its scenario rather than being
# dropped.
_SET_NAME_BY_FLAG = {
    "--facility": "facility",
    "--severity": "severity",
    "--msgid": "msgid",
    "--message": "msg",
    # `--transport <udp|tcp>` lands as `set transport <value>` on the UART;
    # OnSet routes it through BddTargetSwitchConfig_SetByName to flip the
    # SolidSyslogSwitchingSender's active inner sender.
    "--transport": "transport",
    # S08.05 store-and-forward keys. `--store file` is the rebuild trigger
    # — it must be emitted AFTER the four configuration keys so the rebuild
    # sees the final pending values (see apply_extra_args sorting below).
    # `--max-blocks`, `--max-block-size`, `--discard-policy`,
    # `--halt-exit`, and `--no-sd` update pending globals; `--store file`
    # consumes them.
    "--max-blocks": "max-blocks",
    "--max-block-size": "max-block-size",
    "--discard-policy": "discard-policy",
    "--halt-exit": "halt-exit",
    "--no-sd": "no-sd",
    "--no-reporting": "no-reporting",
    # The threshold byte count must reach the rebuild before `--store file`.
    "--capacity-threshold": "capacity-threshold",
    # S17.02 at-rest integrity policy selector — like the other store keys it
    # must reach the rebuild before `--store file` (the order key sorts it ahead).
    "--security-policy": "security-policy",
    "--store": "store",
    # The TLS settings, whose `set` names BddTargetTlsConfig owns.
    "--tls-host": "tls-host",
    "--tls-port": "tls-port",
    "--tls-ca": "tls-ca",
    "--tls-name": "tls-name",
    "--tls-pin": "tls-pin",
}

# Flags a scenario passes with no value. A `set` line always carries one, so
# these are written as `set NAME 1`.
_BARE_FLAG_VALUE = {
    "--halt-exit": "1",
    "--no-sd": "1",
    "--no-reporting": "1",
}

# Emit order for the `set` lines. `--store` must be last
# because `set store file` is the rebuild trigger that consumes the
# preceding pending values (max-blocks, max-block-size, discard-policy,
# halt-exit). Other flags are order-independent — sorted by name for
# deterministic output.
def _set_line_order_key(flag):
    if flag == "--store":
        return (1, flag)
    return (0, flag)


# The emulated board: mps2-an385 / Cortex-M3 / 16 MiB / LAN9118
# NIC / -serial stdio for the CMSDK UART. -icount counts guest time in
# instructions, so the code the target runs takes the same guest time
# however loaded the host is. sleep=on makes an idle guest wait in real
# time: the collector and QEMU's own network answer in real time, and a
# guest that skipped its idle time would run its deadlines out ahead of
# them. It only matters to a target that idles its CPU.
_QEMU_BASE_ARGS = [
    "qemu-system-arm",
    "-M", "mps2-an385",
    "-m", "16M",
    "-display", "none",
    "-serial", "stdio",
    "-icount", "shift=auto,sleep=on,align=off",
    "-netdev", "user,id=net0",
    "-net", "nic,netdev=net0,model=lan9118",
    # Semihosting opens the FatFs disk image and (when --halt-exit fires)
    # terminates QEMU. diskio.c issues BKPT 0xAB traps for SYS_OPEN /
    # SYS_SEEK / SYS_READ / SYS_WRITE / SYS_FLEN / SYS_CLOSE / SYS_EXIT.
    "-semihosting-config", "enable=on,target=native",
]


def assert_binary_present(context):
    """A local target's binary must be built before the run. A remote target
    is built on its own machine, and the NUCLEO-F767ZI's image is already
    flashed."""
    if getattr(context, "target", "linux") in _LOCAL_TARGETS:
        binary = context.example_binary
        assert os.path.exists(binary), (
            f"BDD target binary not found at {binary} — build with cmake first"
        )


def _import_from_vxworks64_runner(module_name):
    if _VXWORKS64_RUNNER_DIR not in sys.path:
        sys.path.insert(0, _VXWORKS64_RUNNER_DIR)
    return __import__(module_name)


def run_vxworks64_job(job_type, args=None, timeout_seconds=_VXWORKS64_JOB_TIMEOUT_SECONDS):
    """Runs a job on the VxWorks 6.4 runner through the job service on this
    machine, and returns its summary. Raises if the job did not succeed."""
    job_service = _import_from_vxworks64_runner("job_service")
    with open(os.path.join(_VXWORKS64_RUNNER_HOME, "token"), encoding="ascii") as token_file:
        token = token_file.read().strip()
    tls = ssl.create_default_context(cafile=os.path.join(_VXWORKS64_RUNNER_HOME, "certificate.pem"))
    # The certificate is pinned by its own file, not by a name.
    tls.check_hostname = False
    log = io.StringIO()
    outcome, summary = job_service.run_job(
        _VXWORKS64_SERVICE_URL, token, job_type, args or {}, log,
        context=tls, timeout_seconds=timeout_seconds,
    )
    if outcome != "succeeded":
        raise RuntimeError(f"VxWorks 6.4 runner job {job_type} {outcome}: {summary}\n{log.getvalue()}")
    return summary


def reset_vxworks64_store():
    """Gives the next VxWorks 6.4 boot a blank store disk. QEMU keeps the disk
    across a restart, which power_cycle_replay needs, so a scenario that leaves
    records there would hand them to the next."""
    run_vxworks64_job("store-reset")


def prepare_vxworks64_target():
    """Builds the commit under test on the build machine, once per run. The
    runner checks out from origin, so the commit has to have been pushed.
    VXWORKS64_SKIP_BUILD=1 reuses the image already built there."""
    if os.environ.get("VXWORKS64_SKIP_BUILD") == "1":
        print(f"VxWorks 6.4: {run_vxworks64_job('status')}", file=sys.stderr, flush=True)
        return
    commit = subprocess.run(
        ["git", "rev-parse", "HEAD"], check=True, capture_output=True, text=True
    ).stdout.strip()
    print(f"VxWorks 6.4: {run_vxworks64_job('checkout', {'ref': commit})}", file=sys.stderr, flush=True)
    summary = run_vxworks64_job("build", timeout_seconds=_VXWORKS64_BUILD_TIMEOUT_SECONDS)
    print(f"VxWorks 6.4: {summary.splitlines()[0]}", file=sys.stderr, flush=True)


def _spawn_vxworks64():
    remote_console = _import_from_vxworks64_runner("remote_console")
    with socket.create_server(("0.0.0.0", _VXWORKS64_CONSOLE_PORT)) as listener:
        return remote_console.open_remote_target(
            listener,
            lambda: run_vxworks64_job("qemu-start"),
            lambda: run_vxworks64_job("qemu-stop"),
            _VXWORKS64_CONNECT_TIMEOUT_SECONDS,
            _VXWORKS64_CONSOLE_BAUD,
            prompt=_VXWORKS64_PROMPT,
        )


def _import_from_nucleo_f767zi_runner(module_name):
    if _NUCLEO_F767ZI_RUNNER_DIR not in sys.path:
        sys.path.insert(0, _NUCLEO_F767ZI_RUNNER_DIR)
    return __import__(module_name)


def _open_nucleo_f767zi():
    """Resets the board and returns its console. The environment gives the
    ST-LINK's virtual COM port, and STM32_Programmer_CLI if it is not on PATH."""
    port = os.environ.get("NUCLEO_F767ZI_SERIAL_PORT")
    if not port:
        raise RuntimeError("NUCLEO_F767ZI_SERIAL_PORT is not set to the board's serial port")
    programmer = os.environ.get("STM32_PROGRAMMER_CLI") or "STM32_Programmer_CLI"
    return _import_from_nucleo_f767zi_runner("nucleo_f767zi").open_board(port, programmer)


def prepare_nucleo_f767zi_board():
    """Once per run, checks that the board holds the image under test, built
    from the commit under test, and sets the board's time, which its real-time
    clock keeps through the reset that starts each scenario. Returns the
    address the board was built with, which it sends as its HOSTNAME."""
    board = _import_from_nucleo_f767zi_runner("nucleo_f767zi")
    commit = subprocess.run(
        ["git", "rev-parse", "HEAD"], check=True, capture_output=True, text=True
    ).stdout.strip()
    console = _open_nucleo_f767zi()
    try:
        board.check_image(
            board.output_to_prompt(console, _NUCLEO_F767ZI_BOOT_TIMEOUT_SECONDS), board.image_under_test(), commit
        )
        board.tell_the_time(console, _NUCLEO_F767ZI_ANSWER_TIMEOUT_SECONDS)
    finally:
        console.kill()
    with open(os.path.join(board.build_directory(), "CMakeCache.txt"), encoding="utf-8") as cache:
        return board.board_address_in(cache.read())


def nucleo_f767zi_collector_address(family):
    """The address the board reaches the collector at in one family: over IPv4
    the one its image was built with, and over IPv6 the one the run names."""
    board = _import_from_nucleo_f767zi_runner("nucleo_f767zi")
    if family == socket.AF_INET6:
        return board.collector_ipv6_address()
    with open(os.path.join(board.build_directory(), "CMakeCache.txt"), encoding="utf-8") as cache:
        return board.collector_address_in(cache.read())


def wipe_nucleo_f767zi_disk():
    """Removes the filesystem from the board's disk before the next scenario.
    The disk is a card or a flash part and survives the reset that starts each
    scenario, as power_cycle_replay needs, so a scenario's records would
    otherwise carry over to the next."""
    board = _import_from_nucleo_f767zi_runner("nucleo_f767zi")
    console = _open_nucleo_f767zi()
    try:
        board.output_to_prompt(console, _NUCLEO_F767ZI_BOOT_TIMEOUT_SECONDS)
        board.wipe_the_disk(console, _NUCLEO_F767ZI_ANSWER_TIMEOUT_SECONDS)
    finally:
        console.kill()


def spawn_example_process(context, extra_args=None, binary=None):
    """Spawn the example-under-test for the active target.

    Returns a subprocess.Popen with text-mode stdin/stdout/stderr pipes
    so the caller can use the existing prompt-protocol helpers
    (wait_for_prompt / send_command) without modification.

    extra_args are appended to the binary's command line on Linux and
    Windows (where the example-runner parses argv via getopt). The other
    targets take their config as interactive `set` commands instead,
    delivered by apply_extra_args after the prompt is up.

    binary defaults to context.example_binary. Each supported runner
    ships one binary, buffered by default, so callers don't override the
    default in normal use. The Linux binary alone takes `--buffer
    passthrough`, which BDD_BUFFER selects.
    """
    target = getattr(context, "target", "linux")
    if target == "vxworks64":
        return _spawn_vxworks64()
    if target == NUCLEO_F767ZI:
        return _open_nucleo_f767zi()
    if binary is None:
        binary = context.example_binary

    if target == MPS2_AN385:
        cmd = list(_QEMU_BASE_ARGS) + ["-kernel", os.path.abspath(binary)]
    elif target == NATIVE_SIM:
        cmd = [os.path.abspath(binary)]
    else:
        cmd = [os.path.abspath(binary)]
        if extra_args:
            cmd.extend(extra_args)
        # Only the Linux target has the option; the lane that sets BDD_BUFFER
        # runs that target alone, and a Windows binary given it would exit at
        # the command line with nothing to say why.
        if (target == "linux") and (getattr(context, "buffer_wiring", "queue") == "passthrough"):
            cmd.extend(["--buffer", "passthrough"])

    # Stdout goes through PIPE because the prompt protocol reads it
    # byte-by-byte; _start_stdout_reader tees a copy into a sliding 16 KB
    # buffer that after_step dumps on failure.
    return subprocess.Popen(
        cmd,
        stdin=subprocess.PIPE,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
    )


def apply_extra_args(context, process, extra_args):
    """Deliver `--flag [value]` pairs to the example after the prompt is up.

    Linux and Windows are no-ops here — spawn already placed the flags
    in argv. A target that takes `set` lines is written one
    newline-terminated `set NAME VALUE` line per pair, named by
    _SET_NAME_BY_FLAG.

    Bare flags (no value, e.g. `--halt-exit`) are accepted on Linux because
    they map to getopt's `no_argument`; a `set` line is always
    `NAME VALUE`, so _BARE_FLAG_VALUE supplies a synthetic "1". Mixed
    bare-flag and key/value forms are tolerated.

    Pairs are emitted in deterministic order — `--store` last so the
    `set store file` rebuild trigger sees final values for the four
    pending globals (max-blocks, max-block-size, discard-policy,
    halt-exit). Other flags are sorted by name for stability.

    Raises ValueError if a flag is not in the translation table; the BDD
    scenario surfaces the gap immediately rather than silently no-op'ing
    or hitting a confusing UART-side `set: invalid` reply.

    Returns how many command lines were written. Each one draws a reply and a
    fresh prompt from the target, and the caller owns the reader, so the caller
    has to consume that many before any later step can read a reply of its own
    - without it every reply after this is one command behind.
    """
    target = getattr(context, "target", "linux")
    written = 0
    # The target has no battery-backed clock, so it takes this machine's UTC
    # time, the collector's address and port, and the run's file system first.
    if target == "vxworks64":
        process.stdin.write(f"set time {int(time.time())}\n")
        process.stdin.write(f"set host {process.collector_address}\n")
        written = 2
        collector_port = os.environ.get("VXWORKS64_COLLECTOR_PORT")
        if collector_port:
            process.stdin.write(f"set port {collector_port}\n")
            written += 1
        file_system = os.environ.get("VXWORKS64_FILE_SYSTEM")
        if file_system:
            process.stdin.write(f"set filesystem {file_system}\n")
            written += 1
    # A board image whose clock the harness sets says so in BDD_TARGET_SET_TIME.
    if os.environ.get("BDD_TARGET_SET_TIME"):
        process.stdin.write(f"set time {int(time.time())}\n")
        written += 1
    if (not extra_args) or (target not in _SET_LINE_TARGETS):
        process.stdin.flush()
        return written

    # An image with more than one medium for its store is told which, in the
    # path the run names, before the line that asks for the store.
    store_path = os.environ.get("BDD_TARGET_STORE_PATH")
    if (target == NUCLEO_F767ZI) and not store_path:
        store_path = os.environ.get("NUCLEO_F767ZI_STORE_PATH")
    if store_path and ("--store" in extra_args):
        process.stdin.write(f"set store-path {store_path}\n")
        written += 1

    # Walk extra_args sequentially; bare flags from _BARE_FLAG_VALUE
    # don't consume the next arg, key/value flags do. Collect into a list
    # of (flag, value) pairs so we can sort before emission.
    pairs = []
    iterator = iter(extra_args)
    for flag in iterator:
        if flag not in _SET_NAME_BY_FLAG:
            raise ValueError(
                f"Unknown cmdline flag for the {target} target: {flag!r}. "
                "Add it to _SET_NAME_BY_FLAG in target_driver.py if the "
                "target has a `set` name for it."
            )
        if flag in _BARE_FLAG_VALUE:
            value = _BARE_FLAG_VALUE[flag]
        else:
            try:
                value = next(iterator)
            except StopIteration as exc:
                raise ValueError(
                    f"extra_args flag {flag!r} expects a value but "
                    "extra_args ended."
                ) from exc
            # Guard against the next-token-is-another-flag mistake:
            # `--facility --severity 6` would silently use `--severity` as
            # facility's value. Match against the known-flag set so that
            # legitimate hyphen-prefixed values (e.g. `--message -hello`)
            # aren't rejected. Fail fast so the scenario builder fixes it.
            if value in _SET_NAME_BY_FLAG:
                raise ValueError(
                    f"extra_args flag {flag!r} expects a value but "
                    f"got another flag {value!r}."
                )
        pairs.append((flag, value))

    pairs.sort(key=lambda fv: _set_line_order_key(fv[0]))

    for flag, value in pairs:
        name = _SET_NAME_BY_FLAG[flag]
        process.stdin.write(f"set {name} {value}\n")
    process.stdin.flush()
    return written + len(pairs)


def stop_example_process(process, target, timeout=10):
    """Tear down the example process for the active target.

    Linux/Windows: the example exits cleanly on `quit`, so wait for the
    return code. A target that takes `set` lines: `quit` only ends the
    interactive task and the target runs on, so the session is killed
    once `quit` has had its say. The scenario has already verified the
    oracle received the frame, so that path returns None and callers
    don't assert on an exit code.
    """
    if target in _SET_LINE_TARGETS:
        # `quit` still ends the interactive task; where that prints the stack
        # high-water marks, give the line time to arrive before the kill so
        # the run can record it.
        try:
            process.stdin.write("quit\n")
            process.stdin.flush()
        except (BrokenPipeError, OSError):
            pass
        if target in STACK_MARK_TARGETS:
            log = getattr(process, "_solidsyslog_stdout_log", None)
            deadline = time.monotonic() + 2
            while (log is not None) and (stack_marks_in(log) is None) and (time.monotonic() < deadline):
                time.sleep(0.05)
        process.kill()
        process.wait(timeout=timeout)
        return None

    process.stdin.write("quit\n")
    process.stdin.flush()
    process.wait(timeout=timeout)
    return process.returncode
