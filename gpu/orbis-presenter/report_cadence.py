#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Summarize observed VideoOut confirmations from one application session."""

import argparse
import json
from pathlib import Path
import re

MAX_BYTES = 65536
MAX_CLOCK_US = (2**64 - 1) // 1000
WINDOW_FRAMES = 60
PREFIX = "Orbis VideoOut timing: "
TIMING = re.compile(
    r"frames=60 serial=([0-9]{1,19}) end_us=([0-9]{1,20}) "
    r"gpu_max_us=[0-9]{1,20} copy_max_us=[0-9]{1,20} "
    r"submit_max_us=[0-9]{1,20} confirm_max_us=[0-9]{1,20} interval_max_us=[0-9]{1,20} "
    r"interval_gpu_us=[0-9]{1,20} interval_copy_us=[0-9]{1,20} "
    r"interval_submit_us=[0-9]{1,20} interval_confirm_us=[0-9]{1,20}"
    r"(?: compact_frames=[0-9]{1,2} padded_frames=[0-9]{1,2} "
    r"compact_max_us=[0-9]{1,20} padded_max_us=[0-9]{1,20})?"
)
LOG_PREFIX = re.compile(r"(?: *(?:\[[0-9A-Za-z ._:/-]{1,64}\]|<[0-7]>))* *")


def summarize(raw):
    if len(raw) > MAX_BYTES:
        raise ValueError("Capture supérieure à 64 Kio")

    report = dict(windows=0, intervals=[], discontinuities=0, invalid_markers=0,
                  hdmi="UNVERIFIED")
    previous = None
    for line in raw.decode("utf-8", "replace").splitlines():
        prefix, tag, payload = line.strip().partition(PREFIX)
        if not tag or len(prefix) > 96 or not LOG_PREFIX.fullmatch(prefix):
            continue
        match = TIMING.fullmatch(payload)
        serial, end = map(int, match.groups()) if match else (0, 0)
        if not (0 < serial < 2**63 and 0 < end <= MAX_CLOCK_US):
            report["invalid_markers"] += 1
            previous = None
            continue
        report["windows"] += 1
        if previous is not None:
            start_serial, start = previous
            if serial - start_serial == WINDOW_FRAMES and end > start:
                elapsed = end - start
                report["intervals"].append(dict(
                    from_serial=start_serial, to_serial=serial, start_us=start, end_us=end,
                    observed_confirmations=WINDOW_FRAMES, elapsed_us=elapsed,
                    confirmations_per_second=round(WINDOW_FRAMES * 1_000_000 / elapsed, 3),
                ))
            else:
                report["discontinuities"] += 1
        previous = serial, end
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("capture", type=Path)
    args = parser.parse_args()
    try:
        if not args.capture.is_file() or args.capture.is_symlink():
            raise ValueError("Capture locale ordinaire requise")
        with args.capture.open("rb") as stream:
            report = summarize(stream.read(MAX_BYTES + 1))
    except (OSError, ValueError):
        parser.error("Capture locale ordinaire et lisible de 64 Kio maximum requise")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
