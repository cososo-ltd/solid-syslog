"""The channel's reports on the target's error stream, read back as values."""

import re

from tls_reports import reported_output


def reported_channel_losses(process):
    """Every report of requests lost on their way to the logger, as (severity, count)."""
    pattern = re.compile(
        r"severity=(\d+) \[PosixChannelReceiver cat=\d+ detail=-?\d+\] CHANNEL_REQUESTS_LOST.* native=(\d+)"
    )
    return [(int(severity), int(count)) for severity, count in pattern.findall(reported_output(process))]
