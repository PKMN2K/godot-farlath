"""Check uninterrupted D-pad walks and battle entry on both screens of a lossless 60 Hz recording."""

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


def check_entry(upper, lower, start, end):
    """A single trainer sends out a foe and the lead, then waits at Fight."""
    if len(upper) != len(lower) or not 0 < start < end < len(upper):
        raise ValueError("Supply matching LCD captures with a complete trainer entry.")
    # The field map is stationary during the challenge. Both progress bars
    # advance each frame until the first stable command panel appears.
    events = [i for i in range(start, end) if lower[i] != lower[i - 1]]
    if len(events) < 2 or events[0] - start < 10 or end - events[-1] < 10:
        raise ValueError("Include trainer dialogue and the idle command menu around both send-outs.")
    for a, b in zip(events, events[1:]):
        if b - a != 2:
            raise ValueError(f"Lower image at {a} lasted {b - a} refreshes during entry.")
    # 940 ms foe and 670 ms lead, with whole display frames at each cut.
    if not 48 <= len(events) - 1 <= 50:
        raise ValueError(f"Expected both full send-outs, got {len(events) - 1} frames.")
    # Anchor the upper track to the *same* transition. Include the last
    # dialogue images and the first command images so a stalled cut fails.
    first = events[0]
    for i in range(first - 2 * ((first - start - 1) // 2), end - 1, 2):
        if upper[i] == upper[i - 1] or upper[i] != upper[i + 1]:
            raise ValueError(f"Expected a new upper image lasting two refreshes at {i}.")
    return first, events[-1]


def check_wild(upper, lower, start, end, pair=False, fight_by=None, ready_cut=False):
    """Check the last step, any camera push-in, both send-outs and arrival at Fight."""
    if len(upper) != len(lower) or not 0 < start < end < len(upper):
        raise ValueError("Supply matching LCD captures with a complete wild entry.")
    changes = [i for i in range(start, end) if lower[i] != lower[i - 1]]
    if len(changes) < 2 or end - changes[-1] < 10:
        raise ValueError("Include both send-outs and the stable command menu.")
    # The last map marker update can precede the first portrait. Work
    # backwards from Fight, requiring a full uninterrupted progress run.
    command = changes[-1]
    if fight_by is not None and command > fight_by:
        raise ValueError(f"Fight at refresh {command} missed the deadline by {command - fight_by} refreshes.")
    first = command
    for i in reversed(changes[:-1]):
        if first - i != 2:
            break
        first = i
    # In a multi-step approach the last marker must be followed by
    # the first send-out on the next tile, with no hold for a cold read.
    if ready_cut:
        markers = [i for i in changes if i < first]
        if len(markers) < 2 or markers[-1] - markers[-2] != 14:
            raise ValueError("Include two completed walking steps before the encounter.")
        if first - markers[-1] != 14:
            raise ValueError(f"Expected an immediate battle cut. Last step took {first - markers[-1]} refreshes.")
    count = (command - first) // 2
    # The arena lead has a 580 ms beat. The ordinary one has 670 ms.
    expected = 46 if pair else 49
    if abs(count - expected) > 1 or first - start < 10:
        raise ValueError(f"Expected {expected} send-out frames and the last step, observed {count} frames.")
    # Validate the whole upper window, including any cold loading period,
    # not just the camera after the cut. Allow one partial image at each edge.
    for i in range(start + (first - start) % 2, end - 1, 2):
        if upper[i] == upper[i - 1] or upper[i] != upper[i + 1]:
            raise ValueError(f"Expected a distinct upper image lasting two refreshes at {i}.")
    return first, command


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("upper", type=Path)
    parser.add_argument("lower", type=Path)
    parser.add_argument("--walk", type=int, nargs=3, action="append", default=[], metavar=("START", "END", "TILES"))
    parser.add_argument("--entry", type=int, nargs=2, metavar=("START", "END"))
    parser.add_argument("--wild", type=int, nargs=2, metavar=("START", "END"))
    parser.add_argument("--pair", action="store_true", help="Expect the arena lead timing with --wild.")
    parser.add_argument("--fight-by", type=int, help="Last allowed zero-based Fight refresh for a matched wild replay.")
    parser.add_argument("--ready-cut", action="store_true", help="Require an immediate cut after a multi-step walk.")
    args = parser.parse_args()
    if args.ready_cut and not args.wild:
        parser.error("--ready-cut requires --wild.")
    if args.fight_by is not None and not args.wild:
        parser.error("--fight-by requires --wild.")
    if args.pair and not args.wild:
        parser.error("--pair requires --wild.")
    if not args.walk and not args.entry and not args.wild:
        parser.error("Supply --walk, --entry or --wild.")
    try:
        top, bottom = read_hashes(args.upper), read_hashes(args.lower)
        for start, end, tiles in args.walk:
            first, stop = check_walk(top, bottom, start, end, tiles)
            print(f"{tiles} tiles, {7 * tiles} poses over {stop - first} refreshes, starting at {first}.")
        if args.wild:
            first, command = check_wild(top, bottom, *args.wild, args.pair, args.fight_by, args.ready_cut)
            print(f"Wild entry passed. First send-out at {first}, command at {command}.")
        if args.entry:
            first, command = check_entry(top, bottom, *args.entry)
            print(f"Both send-outs passed over {command - first} refreshes. Entry at {first}, command at {command}.")
    except (OSError, ValueError) as exc:
        parser.error(str(exc))
