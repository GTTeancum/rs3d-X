#!/usr/bin/env python3
"""Reject malformed synthetic controller replay plans before a guest boot."""

import argparse
import re
import sys
from pathlib import Path


def validate(path, max_events):
    count = 0
    for number, line in enumerate(path.read_bytes().splitlines(keepends=True), 1):
        if line.startswith((b"#", b"\r", b"\n")):
            continue
        fields = line.split()
        if len(line) > 255:
            raise ValueError(f"{number}: exceeds the 255-byte guest line buffer")
        if len(fields) != 16:
            raise ValueError(f"{number}: expected 16 fields, found {len(fields)}")
        if not 1 <= len(fields[0]) <= 63:
            raise ValueError(f"{number}: view token must be 1–63 bytes")
        values = []
        for index, field in enumerate(fields[1:], 1):
            if index == 3:
                pattern, radix = rb"(?:0[xX])?[0-9a-fA-F]+", 16
            elif index >= 12:
                pattern, radix = rb"[+-]?[0-9]+", 10
            else:
                pattern, radix = rb"[0-9]+", 10
            if not re.fullmatch(pattern, field):
                raise ValueError(f"{number}: invalid numeric field {index + 1}")
            values.append(int(field, radix))
        ranges = [(0, 30000), (50, 3000)] + [(0, 255)] * 9 + [(-32768, 32767)] * 4
        for index, (value, (low, high)) in enumerate(zip(values, ranges), 2):
            if not low <= value <= high:
                raise ValueError(f"{number}: field {index} outside {low}..{high}")
        count += 1
        if count > max_events:
            raise ValueError(f"{number}: exceeds build capacity of {max_events} events")
    if not count:
        raise ValueError("no replay events")
    return count


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("plans", nargs="+", type=Path)
    parser.add_argument("--max-events", type=int, default=32,
                        help="match the guest replay array (default: 32)")
    args = parser.parse_args()
    if args.max_events < 1:
        parser.error("--max-events must be positive")
    status = 0
    for path in args.plans:
        try:
            count = validate(path, args.max_events)
            print(f"PASS {path}: {count} events")
        except (OSError, ValueError) as exc:
            print(f"FAIL {path}: {exc}", file=sys.stderr)
            status = 1
    return status


if __name__ == "__main__":
    sys.exit(main())
