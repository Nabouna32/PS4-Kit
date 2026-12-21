#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Recouper les intervalles A14 avec les compteurs de la sonde."""
import argparse
from pathlib import Path
import re
from statistics import median

FIELDS = "image calls slot gap decode flush read copy wait hash release info other".split()
STAGES = FIELDS[4:]


def require(condition, message):
    if not condition:
        raise ValueError(message)


def analyse(lines):
    rows = []
    counters = {}
    for line in lines:
        if line.startswith("A14 "):
            parts = line.split()[1:]
            require(len(parts) == len(FIELDS) and all(x.isdecimal() for x in parts), line)
            row = dict(zip(FIELDS, map(int, parts)))
            require(row["image"] == len(rows) + 1 and row["slot"] < 4, line)
            require(sum(row[k] for k in STAGES if k != "hash") == row["gap"], line)
            rows.append(row)
        match = re.fullmatch(r"VD2-199 \S+ \d+ (\w+) rc=0 bytes=(\d+)", line)
        if match:
            name, value = match.groups()
            counters.setdefault(name, []).append(int(value))

    require(len(rows) == 510, "Nombre de mesures incorrect")
    gaps = [r["gap"] for r in rows]
    require(len(counters.get("DRAIN_US", [])) == 1, "DRAIN_US")
    if "qualification" in lines[0] or " HOST " in lines[0]:
        require(counters.get("VALIDATED") == [510], "Validation incomplète")
        require(len(counters.get("QUEUE_PEAK", [])) == 1 and
                1 <= counters["QUEUE_PEAK"][0] <= 4, "Capacité dépassée")
    checks = {"FRAMES": 510, "NV12_BYTES": 1586304000, "ELAPSED_US": sum(gaps) + counters["DRAIN_US"][0],
              "MAX_GAP_US": max(gaps), "GAPS_OVER_40MS": sum(t > 40000 for t in gaps)}
    for stage in ("decode", "flush", "copy", "wait", "hash"):
        checks[stage.upper() + "_US"] = sum(r[stage] for r in rows)
    for name, value in checks.items():
        require(counters.get(name) == [value], name)
    require(len(counters.get("FLUSHES", [])) == 1, "FLUSHES")
    calls = 0
    for row in rows:
        calls += row["calls"]
        require(row["calls"] > 0 and calls >= row["image"], "Appels manquants")
    require(calls == 510 + counters["FLUSHES"][0], "Total des appels")
    return rows


def report(rows):
    baseline = {k: median(r[k] for r in rows[1:]) for k in STAGES}
    print("Cumuls (µs)", {k: sum(r[k] for r in rows) for k in STAGES})
    print("Médianes hors démarrage (µs)", baseline)
    gaps = [r["gap"] for r in rows[1:]]
    threshold = 2 * median(gaps)
    worst = max(r["gap"] for r in rows)
    print(" ".join(FIELDS), "plus_grand_écart")
    for row in rows:
        if row["image"] in (1, 510) or row["gap"] == worst or row["gap"] > threshold:
            stage = max((k for k in STAGES if k != "hash"), key=lambda k: row[k] - baseline[k])
            print(*row.values(), stage)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    args = parser.parse_args()
    lines = args.log.read_text().splitlines()
    starts = [i for i, line in enumerate(lines) if " BEGIN rc=" in line]
    require(starts, "Journal sans début")
    for n, start in enumerate(starts, 1):
        block = lines[start:starts[n] if n < len(starts) else len(lines)]
        require(block[-1].endswith(" END PASS rc=0 bytes=0"), "Exécution incomplète ou en échec")
        print("Essai", n)
        report(analyse(block))
