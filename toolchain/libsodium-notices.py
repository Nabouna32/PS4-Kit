#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Conserver les avis légaux des sources exactes, en plus de LICENSE/AUTHORS."""
import argparse
from pathlib import Path
import re

CC0 = Path(__file__).with_name("libsodium-CC0-1.0.txt")


def generate(source):
    source = source.resolve()
    base = source / "src/libsodium"
    if not base.is_dir():
        raise ValueError("Sources Sodium absentes")
    groups = {}
    pattern = re.compile(r"/\*.*?\*/|(?m:^\s*//[^\n]*(?:\n\s*//[^\n]*)*)", re.S)
    legal = re.compile(r"\b(?:copyright|licen[cs]e|public domain|redistribution|SPDX-License-Identifier)\b", re.I)
    for path in sorted(base.rglob("*")):
        if path.suffix not in (".c", ".h", ".S", ".s") or not path.is_file():
            continue
        if path.is_symlink() or path.resolve() != path:
            raise ValueError("Source de notice redirigée")
        for comment in pattern.findall(path.read_text(encoding="utf-8")):
            if legal.search(comment):
                groups.setdefault(comment.strip(), []).append(path.relative_to(source).as_posix())
    result = ["Avis légaux embarqués dans les sources Libsodium 1.0.23 stable.\n"
              "Les avis ci-dessous sont reproduits sans modification ; les chemins identifient les sources.\n"
              "Pour la licence alternative BLAKE2, le profil retient CC0-1.0.\n"
              "Voir également LICENSE, AUTHORS et CC0-1.0.txt."]
    for comment, paths in sorted(groups.items(), key=lambda item: min(item[1])):
        result.append("\n".join(sorted(set(paths))) + "\n" + comment)
    text = "\n\n".join(result) + "\n"
    if not all(name in text for name in ("Colin Percival", "Public domain", "CC0", "Thomas Pornin")):
        raise ValueError("Avis légaux incomplets")
    return text.encode("utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("notice_directory", type=Path)
    args = parser.parse_args()
    args.notice_directory.mkdir(parents=True, exist_ok=True)
    (args.notice_directory / "NOTICES.txt").write_bytes(generate(args.source))
    (args.notice_directory / "CC0-1.0.txt").write_bytes(CC0.read_bytes())


if __name__ == "__main__":
    main()
