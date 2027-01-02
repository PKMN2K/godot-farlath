"""Check uninterrupted D-pad walks on both screens of a lossless 60 Hz recording."""

import argparse
from pathlib import Path


def read_hashes(path):
    with path.open(encoding="utf-8") as source:
        return [line.rsplit(",", 1)[-1].strip() for line in source if line.strip() and not line.startswith("#")]


def check_walk(upper, lower, start, end, tiles):
    """The touch-screen map advances only at the end of each seven-tick step."""
    if len(upper) != len(lower) or not 0 < start < end <= len(lower) or tiles < 2:
        raise ValueError("Supply matching screens and a valid window of at least two walking steps.")
    changes = [i for i in range(start, end) if lower[i] != lower[i - 1]]
    if len(changes) != tiles:
        raise ValueError(f"Expected {tiles} map updates, observed {len(changes)}.")
    for a, b in zip(changes, changes[1:]):
        if b - a != 14:
            raise ValueError(f"Step at refresh {a} took {b - a} refreshes instead of 14.")
    # The first map change coincides with pose seven, not the first pose.
    first, stop = changes[0] - 12, changes[-1] + 2
    if first < start or stop > end:
        raise ValueError("Include the full first and last steps.")
    for i in range(first, stop, 2):
        if upper[i] == upper[i - 1] or upper[i] != upper[i + 1]:
            raise ValueError(f"Expected a distinct walking image lasting two refreshes at {i}.")
    if stop < end and upper[stop] == upper[stop - 1]:
        raise ValueError(f"The final walking image lasted more than two refreshes at {stop - 2}.")
    return first, stop


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("upper", type=Path)
    parser.add_argument("lower", type=Path)
    parser.add_argument("--walk", type=int, nargs=3, action="append", required=True, metavar=("START", "END", "TILES"))
    args = parser.parse_args()
    try:
        top, bottom = read_hashes(args.upper), read_hashes(args.lower)
        for start, end, tiles in args.walk:
            first, stop = check_walk(top, bottom, start, end, tiles)
            print(f"{tiles} tiles, {7 * tiles} poses over {stop - first} refreshes, starting at {first}.")
    except (OSError, ValueError) as exc:
        parser.error(str(exc))
