# SPDX-License-Identifier: MIT
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from report_cadence import MAX_BYTES, MAX_CLOCK_US, summarize


def window(serial, end, extra=""):
    return (
        f"Orbis VideoOut timing: frames=60 serial={serial} end_us={end} "
        "gpu_max_us=3000 copy_max_us=9000 submit_max_us=4000 confirm_max_us=18000 "
        "interval_max_us=34000 interval_gpu_us=2000 interval_copy_us=5000 "
        "interval_submit_us=1000 interval_confirm_us=18000" + extra
    ).encode()


class CadenceReport(unittest.TestCase):
    def test_adjacent_windows_and_optional_copy_fields(self):
        old = window(60, 12000000)
        new = window(120, 13200000,
                     " compact_frames=42 padded_frames=18 compact_max_us=8000 padded_max_us=9000")
        report = summarize(b"[ 12.000000] " + old + b"\n<3>" + new)
        self.assertEqual(report, dict(windows=2, intervals=[
            dict(from_serial=60, to_serial=120, start_us=12000000, end_us=13200000,
                 observed_confirmations=60, elapsed_us=1200000, confirmations_per_second=50.0),
        ], discontinuities=0, invalid_markers=0, hdmi="UNVERIFIED"))

    def test_no_rate_with_one_window_or_across_a_break(self):
        self.assertEqual(summarize(window(60, 123))["intervals"], [])
        report = summarize(b"\n".join((window(60, 100), window(180, 400), window(240, 399),
                                       window(1, 1000), window(61, 1100))))
        self.assertEqual(report["discontinuities"], 3)
        self.assertEqual([x["from_serial"] for x in report["intervals"]], [1])

    def test_invalid_marker_breaks_adjacency_without_leaking_payload(self):
        first, last = window(60, 12000000), window(120, 13000000)
        for marker in (first + b" private/path", window(2**63, 13000000),
                       window(61, MAX_CLOCK_US + 1), window(61, 0)):
            report = summarize(b"\n".join((first, marker, last)))
            self.assertEqual(report["invalid_markers"], 1)
            self.assertEqual(report["intervals"], [])
            self.assertNotIn("private/path", json.dumps(report))
        report = summarize(b"title " + first + b"\n" + last)
        self.assertEqual(report["windows"], 1)

    def test_cli_enforces_capture_limit(self):
        tool = Path(__file__).with_name("report_cadence.py")
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "trace.log"
            path.write_bytes(window(60, 12000000))
            cmd = [sys.executable, "-B", str(tool), str(path)]
            ok = subprocess.run(cmd, check=True, text=True, capture_output=True)
            self.assertEqual(json.loads(ok.stdout)["intervals"], [])
            path.write_bytes(b"x" * (MAX_BYTES + 1))
            bad = subprocess.run(cmd, text=True, capture_output=True)
            self.assertEqual(bad.returncode, 2)
            self.assertIn("64 Kio", bad.stderr)


if __name__ == "__main__":
    unittest.main()
