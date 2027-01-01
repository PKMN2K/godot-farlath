"""Check triple Surf in a lossless 60 Hz upper-screen recording."""

import argparse
import csv
from itertools import groupby
from pathlib import Path


def image_holds(hashes, start, end):
    if not 0 <= start < end:
        raise ValueError("Expected the first Surf refresh and the first refresh after the test.")
    images = [line.rsplit(",", 1)[-1].strip() for line in hashes if not line.startswith("#") and line.strip()]
    if end > len(images):
        raise ValueError("The capture ended before the requested interval.")
    return [sum(1 for _ in group) for _, group in groupby(images[start:end])]


def check_transition(hashes, start, switch, end, next_move="Scratch"):
    """The release build has no SD log. Use the two move messages to mark the boundary."""
    expected_next = {"Scratch": 108, "Earthquake": 220}[next_move]
    if not start < switch < end:
        raise ValueError(f"Expected Surf, {next_move} and the first refresh after {next_move} in order.")
    # Group across the boundary as well. A changing message alone must
    # not turn a repeated upper image into two apparently short holds.
    holds = image_holds(hashes, start, end)
    position = start
    for index, duration in enumerate(holds):
        if position < switch < position + duration:
            raise ValueError(f"The upper image did not change when {next_move} started.")
        if position == switch:
            print(
                f"Last Surf image held {holds[index - 1]} refreshes. First {next_move} image held {duration} refreshes."
            )
        position += duration
    for name, count, expected in (("Surf", switch - start, 200), (next_move, end - switch, expected_next)):
        if abs(count - expected) > 2:
            raise ValueError(f"{name} lasted {count} refreshes. Expected about {expected}.")
    position = start
    for duration in holds:
        if duration > 2:
            name = "Surf" if position < switch else next_move
            raise ValueError(f"{name} held one image for {duration} refreshes at recording index {position}.")
        position += duration


def check(log, hashes, start, end):
    rows = [row for row in csv.DictReader(log) if int(row["Sequence"]) == 176]
    frames = [int(row["Frame"]) for row in rows]
    if [key for key, _ in groupby(frames)] != list(range(100)):
        raise ValueError("Expected one ordered triple Surf with every source frame from 0 to 99.")
    for row, frame in zip(rows, frames):
        if int(row["Lanes"]) != 3 or int(row["Impact"]) != 60 or int(row["Visible"]) != int(frame >= 60):
            raise ValueError(f"Unexpected lane count, impact or result at frame {frame}.")

    # Count changes in the recorded image independently of the application
    # counter. Multiple interpolated images can belong to one source frame.
    holds = image_holds(hashes, start, end)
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
    parser.add_argument("log", type=Path, nargs="?", help="mte-attack-frames.csv for the fixed-hit trial only")
    parser.add_argument("hashes", type=Path, help="FFmpeg framemd5 of the upper screen only")
    parser.add_argument("start", type=int, help="First refresh with the Surf message, zero-based")
    parser.add_argument("end", type=int, help="First refresh after the message disappears")
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--scratch-end", type=int, help="For a trainer battle, first refresh after Scratch")
    group.add_argument("--earthquake-end", type=int, help="For a trainer battle, first refresh after Earthquake")
    args = parser.parse_args()
    if (args.log is None) == (args.scratch_end is None and args.earthquake_end is None):
        parser.error("Supply the fixed-hit log or one of --scratch-end and --earthquake-end for a trainer battle.")
    try:
        with args.hashes.open(encoding="utf-8") as hashes:
            if args.earthquake_end is not None:
                check_transition(hashes, args.start, args.end, args.earthquake_end, "Earthquake")
            elif args.scratch_end is not None:
                check_transition(hashes, args.start, args.end, args.scratch_end)
            else:
                with args.log.open(newline="", encoding="utf-8-sig") as log:
                    check(log, hashes, args.start, args.end)
    except (KeyError, OSError, ValueError) as error:
        parser.error(str(error))
