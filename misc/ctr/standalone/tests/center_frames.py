"""Verify the nine center-lane trials in a regular-checks SD log."""

import argparse
import csv
from itertools import groupby
from pathlib import Path

# Expected Omega Ruby sequence, frame count and first visible result.
TRIALS = [
    ("Surf", 176, 100, 60),
    ("Fire Blast", 245, 130, 97),
    ("Synchronoise", 604, 85, 26),
    ("Bulldoze", 642, 85, 10),
    ("Eruption", 403, 110, 50),
    ("Earthquake", 208, 110, 70),
    ("Psystrike", 659, 145, 91),
    ("Water Spout", 442, 109, 40),
    ("Judgment", 568, 170, 106),
]


def check(log):
    groups = groupby(csv.DictReader(log), key=lambda row: int(row["Sequence"]))
    previous = -1
    for name, sequence, length, impact in TRIALS:
        actual, rows = next(groups, (None, ()))
        if actual != sequence:
            raise ValueError(f"Expected {name} (sequence {sequence}), got {actual}.")
        frames = []
        for row in rows:
            refresh = int(row["Refresh"])
            frame = int(row["Frame"])
            if refresh <= previous or int(row["Lanes"]) != 3:
                raise ValueError(f"Bad refresh order or lane count for {name} at refresh {refresh}.")
            previous = refresh
            if int(row["Impact"]) != impact or int(row["Visible"]) != int(frame >= impact):
                raise ValueError(f"Unexpected impact or result visibility for {name} at frame {frame}.")
            frames.append(frame)
        # Interpolation can submit the same source frame more than once.
        if [frame for frame, _ in groupby(frames)] != list(range(length)):
            raise ValueError(f"Expected every {name} frame from 0 through {length - 1} in order.")
        print(f"{name} submitted {length} source frames in {len(frames)} scenes. Result on frame {impact}.")
    if next(groups, None) is not None:
        raise ValueError("Unexpected attack after Judgment.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path, help="mte-center-frames.csv from the SD card")
    args = parser.parse_args()
    try:
        with args.log.open(newline="", encoding="utf-8-sig") as log:
            check(log)
    except (KeyError, OSError, TypeError, ValueError) as error:
        parser.error(str(error))
