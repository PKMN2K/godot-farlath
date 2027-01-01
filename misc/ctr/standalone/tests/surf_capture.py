"""Check the fixed-hit triple Surf trial against a lossless 60 Hz upper-screen recording."""

import argparse
import csv
from itertools import groupby
from pathlib import Path


def check(log, hashes, start, end):
    if not 0 <= start < end:
        raise ValueError("Expected the first Surf refresh and the first refresh after Surf.")
    rows = [row for row in csv.DictReader(log) if int(row["Sequence"]) == 176]
    frames = [int(row["Frame"]) for row in rows]
    if [key for key, _ in groupby(frames)] != list(range(100)):
        raise ValueError("Expected one ordered triple Surf with every source frame from 0 to 99.")
    for row, frame in zip(rows, frames):
        if int(row["Lanes"]) != 3 or int(row["Impact"]) != 60 or int(row["Visible"]) != int(frame >= 60):
            raise ValueError(f"Unexpected lane count, impact or result at frame {frame}.")

    # Count changes in the recorded image independently of the application
    # counter. Multiple interpolated images can belong to one source frame.
    images = [line.rsplit(",", 1)[-1].strip() for line in hashes if not line.startswith("#") and line.strip()]
    if end > len(images):
        raise ValueError("The capture ended before the requested interval.")
    holds = [sum(1 for _ in group) for _, group in groupby(images[start:end])]
    if len(holds) != len(rows):
        raise ValueError(
            f"Cannot align {len(holds)} upper images with {len(rows)} submissions. Check the capture bounds."
        )
    impact = frames.index(60)
    print(f"Triple Surf, 100 frames in {end - start} refreshes. Pre-impact image held {holds[impact - 1]} refreshes.")
    # A stall must not simply move to the preceding pose or first reaction.
    for frame, hold in zip(frames, holds):
        if 58 <= frame <= 61 and hold > 2:
            raise ValueError(f"Frame {frame} held one image for {hold} display refreshes.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path, help="mte-attack-frames.csv from regular-checks")
    parser.add_argument("hashes", type=Path, help="FFmpeg framemd5 of the upper screen only")
    parser.add_argument("start", type=int, help="First refresh with the Surf message, zero-based")
    parser.add_argument("end", type=int, help="First refresh after the message disappears")
    args = parser.parse_args()
    try:
        with args.log.open(newline="", encoding="utf-8-sig") as log, args.hashes.open(encoding="utf-8") as hashes:
            check(log, hashes, args.start, args.end)
    except (KeyError, OSError, ValueError) as error:
        parser.error(str(error))
