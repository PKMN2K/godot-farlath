"""Check triple Surf in a lossless 60 Hz upper-screen recording."""

import argparse
import csv
from itertools import groupby
from pathlib import Path

WINDOWS = {
    "Surf": 200,
    "Scratch": 108,
    "Earthquake": 220,
    "Bulldoze": 170,
    "Eruption": 220,
    "Fire Blast": 260,
    "Synchronoise": 170,
    "Psystrike": 290,
    "Water Spout": 218,
    "Judgment": 340,
}


def image_holds(hashes, start, end):
    if not 0 <= start < end:
        raise ValueError("Expected the first Surf refresh and the first refresh after the test.")
    images = [line.rsplit(",", 1)[-1].strip() for line in hashes if not line.startswith("#") and line.strip()]
    if end > len(images):
        raise ValueError("The capture ended before the requested interval.")
    return [sum(1 for _ in group) for _, group in groupby(images[start:end])]


# Half-open intervals in a 60 Hz recording. The last pose always
# lasts a full source interval, even if the wave finishes earlier.
CAPPED_RANGES = {
    "Surf": (116, 146),
    "Earthquake": (132, 204),
    "Fire Blast": (186, 234),
    "Eruption": (96, 108),
    "Water Spout": (78, 84),
    "Judgment": (210, 216),
    "Bulldoze": (84, 162),
    "Psystrike": (174, 210),
}


def capped_ticks(name):
    """40 FPS triple timing, including the exclusive end of the move."""
    start, stop = CAPPED_RANGES[name]
    end = WINDOWS[name]
    lead = [tick for tick in range(start) if tick % 3 != 1]
    tail = [tick for tick in range(stop, end - 2) if tick % 3 != 1]
    return [*lead, *range(start, stop, 2), *tail, end - 2, end]


def check_capped_holds(name, holds):
    ticks = capped_ticks(name)
    if holds != [b - a for a, b in zip(ticks, ticks[1:])]:
        raise ValueError(f"{name} display timing changed at the 40 FPS cap.")


def synchronoise_ticks(cap):
    """Offsets in a 60 Hz recording, including the exclusive end."""
    if cap == 30:
        return list(range(0, WINDOWS["Synchronoise"] + 1, 2))
    if cap not in (40, 60):
        raise ValueError(f"Unexpected Synchronoise cap {cap}.")
    windup = [tick for tick in range(2, 50) if cap == 60 or tick % 3 != 1]
    return [0, *windup, *range(50, 171, 2)]


def check_synchronoise_holds(holds, cap):
    ticks = synchronoise_ticks(cap)
    if holds != [b - a for a, b in zip(ticks, ticks[1:])]:
        raise ValueError(f"Synchronoise display timing changed at the {cap} FPS cap.")


def check_source_holds(name, holds):
    if holds != [2] * (WINDOWS[name] // 2):
        raise ValueError(f"{name} must show each 30 FPS pose for exactly two refreshes.")


def check_turn(hashes, start, actions, cap=60):
    """Each action gives the move and the exclusive end from the lower screen."""
    if not actions or any(a[1] >= b[1] for a, b in zip(actions, actions[1:])):
        raise ValueError("Supply move boundaries in increasing order.")
    # Group the entire turn first. A message change or progress bar reset
    # must never split one frozen upper image into two short holds.
    position = start
    holds = iter(image_holds(hashes, start, actions[-1][1]))
    for name, end in actions:
        expected = WINDOWS[name]
        count = end - position
        if abs(count - expected) > 2:
            raise ValueError(f"{name} lasted {count} refreshes. Expected about {expected}.")
        longest = 0
        durations = []
        while position < end:
            duration = next(holds)
            if position + duration > end:
                raise ValueError(f"The upper image did not change after {name} at recording index {end}.")
            if duration > 2:
                raise ValueError(f"{name} held one image for {duration} refreshes at recording index {position}.")
            longest = max(longest, duration)
            durations.append(duration)
            position += duration
        if cap == 30:
            check_source_holds(name, durations)
        elif name in CAPPED_RANGES and cap == 40:
            check_capped_holds(name, durations)
        if name == "Synchronoise":
            check_synchronoise_holds(durations, cap)
        print(f"{name} showed {len(durations)} upper images in {count} refreshes. Longest hold was {longest}.")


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
    if any(row.get("Cap") == "30" for row in rows):
        check_source_holds("Surf", holds)
        if any(row["Cap"] != "30" or int(row["FractionQ16"]) != 0 for row in rows):
            raise ValueError("Expected only whole Surf frames at 30 FPS.")
    elif any(row.get("Cap") == "40" for row in rows):
        if any(row.get("Cap") != "40" for row in rows):
            raise ValueError("FPS cap changed during Surf.")
        check_capped_holds("Surf", holds)
        samples = [(int(row["Frame"]), int(row["FractionQ16"])) for row in rows]
        if samples != [(tick // 2, (tick % 2) * 32768) for tick in capped_ticks("Surf")[:-1]]:
            raise ValueError("Unexpected Surf frame or interpolation fraction.")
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
    parser.add_argument("--surf-reset", type=int, nargs="+", default=[], help="First refresh of each additional Surf")
    parser.add_argument("--cap", type=int, choices=(30, 40, 60), default=60, help="Game FPS cap in the 60 Hz recording")
    group = parser.add_mutually_exclusive_group()
    for move in WINDOWS:
        if move != "Surf":
            group.add_argument(
                f"--{move.lower().replace(' ', '-')}-end",
                dest=move,
                type=int,
                nargs="+",
                metavar="STOP",
                help=f"First refresh after each {move}",
            )
    args = parser.parse_args()
    following = [(move, end) for move in WINDOWS if move != "Surf" for end in vars(args)[move] or []]
    if (args.log is None and not following) or (args.log is not None and (following or args.surf_reset)):
        parser.error("Supply either the fixed-hit log or the end of each following move in a trainer battle.")
    try:
        with args.hashes.open(encoding="utf-8") as hashes:
            if following:
                surfs = [("Surf", end) for end in [*args.surf_reset, args.end]]
                check_turn(hashes, args.start, surfs + following, args.cap)
            else:
                with args.log.open(newline="", encoding="utf-8-sig") as log:
                    check(log, hashes, args.start, args.end)
    except (KeyError, OSError, ValueError) as error:
        parser.error(str(error))
