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


def check(log, hashes=None, windows=()):
    if (hashes is None and windows) or (hashes is not None and len(windows) != len(TRIALS)):
        raise ValueError("Supply upper-screen hashes and one --window START END per trial, or omit both.")
    from surf_capture import CAPPED_RANGES, capped_ticks, synchronoise_ticks

    last_end = 0
    groups = groupby(csv.DictReader(log), key=lambda row: int(row["Sequence"]))
    previous = -1
    cap = None
    for index, (name, sequence, length, impact) in enumerate(TRIALS):
        actual, rows = next(groups, (None, ()))
        if actual != sequence:
            raise ValueError(f"Expected {name} (sequence {sequence}), got {actual}.")
        frames = []
        samples = []
        for row in rows:
            refresh = int(row["Refresh"])
            frame = int(row["Frame"])
            if refresh <= previous or int(row["Lanes"]) != 3:
                raise ValueError(f"Bad refresh order or lane count for {name} at refresh {refresh}.")
            previous = refresh
            if int(row["Impact"]) != impact or int(row["Visible"]) != int(frame >= impact):
                raise ValueError(f"Unexpected impact or result visibility for {name} at frame {frame}.")
            frames.append(frame)
            if name in CAPPED_RANGES or name == "Synchronoise":
                if cap is None:
                    cap = int(row["Cap"])
                    if cap not in (30, 40, 60):
                        raise ValueError(f"Unexpected FPS cap {cap} for {name}.")
                if cap != int(row["Cap"]):
                    raise ValueError(f"FPS cap changed during {name}.")
                samples.append((frame, int(row["FractionQ16"])))
        if cap == 30:
            if samples != [(i, 0) for i in range(length)]:
                raise ValueError(f"Expected one whole sample per {name} frame at 30 FPS.")
        elif name == "Synchronoise" or (name in CAPPED_RANGES and cap == 40):
            ticks = synchronoise_ticks(cap) if name == "Synchronoise" else capped_ticks(name)
            if samples != [(tick // 2, (tick % 2) * 32768) for tick in ticks[:-1]]:
                raise ValueError(f"Unexpected {name} frame or interpolation fraction.")
        # Interpolation can submit the same source frame more than once.
        if [frame for frame, _ in groupby(frames)] != list(range(length)):
            raise ValueError(f"Expected every {name} frame from 0 through {length - 1} in order.")
        print(f"{name} submitted {length} source frames in {len(frames)} scenes. Result on frame {impact}.")
        if hashes is not None:
            from surf_capture import check_capped_holds, check_source_holds, check_synchronoise_holds, image_holds

            start, end = windows[index]
            if start < last_end or abs(end - start - 2 * length) > 2:
                raise ValueError(f"Unexpected or overlapping display window for {name} at {start} through {end - 1}.")
            last_end = end
            holds = image_holds(hashes, start, end)
            if len(holds) != len(frames):
                raise ValueError(f"Cannot align {len(holds)} upper images with {len(frames)} submissions for {name}.")
            if cap == 30:
                check_source_holds(name, holds)
            elif name in CAPPED_RANGES and cap == 40:
                check_capped_holds(name, holds)
            if sequence == 604:
                check_synchronoise_holds(holds, cap)
            for frame, hold in zip(frames, holds):
                if hold > 2:
                    raise ValueError(f"{name} frame {frame} held one image for {hold} display refreshes.")
            print(f"{name} lasted {end - start} refreshes. Longest hold was {max(holds)}.")
    if next(groups, None) is not None:
        raise ValueError("Unexpected attack after Judgment.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path, help="mte-center-frames.csv from the SD card")
    parser.add_argument("--hashes", type=Path, help="FFmpeg framemd5 of the upper screen at 60 Hz")
    parser.add_argument(
        "--window",
        action="append",
        nargs=2,
        type=int,
        default=[],
        metavar=("START", "END"),
        help="First and exclusive end refresh of a move message. Repeat in trial order.",
    )
    args = parser.parse_args()
    try:
        hashes = args.hashes.read_text(encoding="utf-8").splitlines() if args.hashes else None
        with args.log.open(newline="", encoding="utf-8-sig") as log:
            check(log, hashes, args.window)
    except (KeyError, OSError, TypeError, ValueError) as error:
        parser.error(str(error))
