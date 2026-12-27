# SPDX-License-Identifier: MIT
"""Build an offline Azahar move overlay for a private English Rev 2 project.

This reads the original image and the extracted native asset directory.
The builder pins the custom ARM module to the tested build.
"""

import argparse
import hashlib
import json
import struct
import tempfile
from pathlib import Path

TITLE = "000400000011C400"
FIELDS = "a/1/3/6"
LEARN = "a/1/9/1"
MOVES = "a/1/8/9"
IDS = (*range(659, 695), *range(704, 719), 720, 721, 722)
# Member hashes cover the exact original and the complete rebuilt archives.
# Read the file offsets from RomFS so a compatible rebased layout also works.
FILES = {
    MOVES: (
        0x51F4,
        "426aaeb0d3fd228acfaf103c496bfdd8fe9c97e58daacdb3c8d8dd573dc446cf",
        "d17226886ee956c06bdcfac24a7a715e6e6caefff7673db1fdfb63af4805525d",
    ),
    "a/0/7/3": (
        0x41A4,
        "e1b2a19aba46696d400bd2adf2d5394415b6db89d90ff2ddf448b6975912cfc6",
        "773969d873fd2e0dfdccc2049e6e77b99682fa01a5bbd09e672c83d94d495eef",
    ),
    "a/0/3/1": (
        0x3BBC,
        "daf1f5d60a074c79e811a929bfeed965d1b79fbd1dd3ac4230791575bb3a0fe4",
        "f3cb90e420c339cd64d6839b04cb9ee7263abe5cc5efb683fe8107bb1084e6a5",
    ),
    "a/0/3/2": (
        0x3BE0,
        "11100673467283d5d5ea7a78a69cef8258306af6e804af1a2a22cf6f0092f5a5",
        "bef453cb17293088feb85fd64acb4ad94277a33f3ed3a23c50256d4970250d94",
    ),
    "a/0/3/4": (
        0x3C28,
        "98bfa9082086e9a7aea61d3b71e14b4c6a27ee3e7eee55e728900ab83ac317b2",
        "2ca48b2e40d2962555dc75b1cb07bc6570f01b77d4669d804aa783444f08da81",
    ),
}
PERSONAL = "a/1/9/5"
ITEMS = "a/1/9/7"
MODULE = "DllBattle.cro"
CODE_DIGEST = "7046fdd23c28858856cea14b359b69caca68742fb21acaa49f737ca610fa9bd5"
BATTLE_DIGEST = "330170f6b71d9df5cad1245a30b95f9c0a9804811057960aab3ea62bfb638375"


def require(test, reason):
    if not test:
        raise ValueError(reason)


def verified(data, digest, name):
    require(hashlib.sha256(data).hexdigest() == digest, f"Unsupported or modified file {name}")
    return data


def word(d, off):
    return struct.unpack_from("<I", d, off)[0]


def read_image(filename, assignments, personal=False):
    entries = {key: (offset, old) for key, (offset, old, _) in FILES.items()}
    entries[FIELDS] = (0x4A80, "8d32cfadaf05adc55665db2cea7a54856946c9292d72f18d281485c113514557")
    entries[MODULE] = (0x1010, BATTLE_DIGEST)
    entries[ITEMS] = (0x5314, "07cab3d36afbc0498e7290c2c5cad3d3ef20bd9ea0e806fbe951760b01340f37")
    if personal:
        entries[PERSONAL] = (0x52CC, "24160782e12e3da8f9f4572a2d3c1ddf9af5821deba9d834b43846ade8f9313a")
    if assignments:
        entries[LEARN] = (0x523C, None)
    with filename.open("rb") as f:

        def get(pos, n):
            require(0 < n <= 64 * 1024 * 1024, "Invalid section length")
            f.seek(pos)
            data = f.read(n)
            require(len(data) == n, "Truncated game image")
            return data

        card = get(0, 0x4000)
        require(card[256:260] == b"NCSD", "Use a readable Rev 2 3DS or CCI image")
        start = 512 * word(card, 0x120)
        app = get(start, 512)
        require(
            app[0x150:0x15A] == b"CTR-P-ECRA"
            and app[0x112:0x114] == b"\x02\0"
            and app[0x118:0x120][::-1].hex().upper() == TITLE,
            "Expected Omega Ruby Rev 2",
        )
        exe = start + 512 * word(app, 0x1A0)
        head = get(exe, 16)
        require(head[:5] == b".code", "Unexpected ExeFS layout")
        verified(get(exe + 512 + word(head, 8), word(head, 12)), CODE_DIGEST, ".code")
        meta = start + 512 * word(app, 0x1B0) + 4096
        data = meta + word(get(meta, 40), 36)
        result = {}
        for key, (offset, digest) in entries.items():
            entry = get(meta + offset, 32)
            loc, size = struct.unpack_from("<QQ", entry, 8)
            contents = get(data + loc, size)
            result[key] = verified(contents, digest, key) if digest else contents
        return result


def members(raw):
    require(raw[:4] == b"CRAG" and word(raw, 20) == len(raw) and raw[28:32] == b"OTAF", "Invalid GARC")
    n = struct.unpack_from("<H", raw, 36)[0]
    table = 28 + word(raw, 32)
    start = word(raw, 16)
    require(
        raw[table : table + 4] == b"BTAF" and word(raw, table + 8) == n and start == table + 24 + 16 * n,
        "Invalid GARC table",
    )
    blocks = []
    for i in range(n):
        mask, a, b, size = struct.unpack_from("<4I", raw, table + 12 + word(raw, 40 + 4 * i))
        require(mask == 1 and a + size <= b <= len(raw) - start, "Invalid GARC member")
        blocks.append(raw[start + a : start + a + size])
    return blocks


def rebuild(raw, blocks):
    n = len(blocks)
    header = bytearray(raw[:28])
    header += struct.pack("<4sIHH", b"OTAF", 12 + n * 4, n, 65535)
    header += b"".join(struct.pack("<I", i * 16) for i in range(n))
    header += struct.pack("<4sII", b"BTAF", 12 + n * 16, n)
    body = bytearray()
    for block in blocks:
        offset = len(body)
        body += block
        body += b"\xff" * (-len(body) % 4)
        header += struct.pack("<4I", 1, offset, len(body), len(block))
    header += struct.pack("<4sII", b"BMIF", 12, len(body))
    struct.pack_into("<3I", header, 16, len(header), len(header) + len(body), max(map(len, blocks)))
    raw = bytes(header + body)
    require(members(raw) == blocks, "GARC readback failed")
    return raw


def framed(raw):
    require(0 < len(raw) < 0x1000000, "Invalid effect file size")
    return struct.pack("<I", len(raw) * 256 + 17) + b"".join(b"\0" + raw[i : i + 8] for i in range(0, len(raw), 8))


# These four v2 timelines number particle groups past the ten local
# channels. Use an expired channel for each later group. These are offsets
# in the verified input, never offsets supplied on the command line.
PARTICLE_CHANNELS = {
    984: (1458, 1612, 1740),
    990: (1474, 1692, 1820, 2012),
    995: (1554, 1670, 1786, 1902),
    1045: (1510,),
}


def reuse_channels(effect, offsets):
    data = bytearray(effect)
    for channel, offset in enumerate(offsets):
        frame = word(data, offset)
        # Keep spawn, attachment and scale on the same channel. Resource
        # indices, position, texture, start/end frames and sound are unchanged.
        for pos, opcode in ((offset, 43), (offset + 26, 47), (offset + 64, 52)):
            group, flags, command = struct.unpack_from("<HHH", data, pos + 8)
            require(
                (group, flags, command) == (channel + 10, 0, opcode) and word(data, pos) == frame,
                "Unexpected particle group",
            )
            struct.pack_into("<H", data, pos + 8, channel)
        # A scale key may be followed by an animated scale on the same frame.
        # The latter must follow the emitter too, including when its end is later.
        pos = offset + 90
        while pos + 26 <= len(data):
            begin, end, group, flags, command = struct.unpack_from("<IIHHH", data, pos)
            if (begin, group, flags, command) != (frame, channel + 10, 0, 52):
                break
            require(begin <= end <= word(data, offset + 4), "Scale outlasts its particle")
            struct.pack_into("<H", data, pos + 8, channel)
            pos += 26
    return bytes(data)


# On the verified, expanded model bank only. Leave both main beams in RGBA8.
CORE_RGBA4 = (1054, 1055, 1056, 1058)


def rgba4(pixels):
    # Keep the PICA tile order and round each component to its nearest nibble.
    require(len(pixels) % 4 == 0, "Incomplete RGBA texel")
    return bytes((lo + 8) // 17 | (((hi + 8) // 17) << 4) for lo, hi in zip(pixels[::2], pixels[1::2]))


def compact_core_model(blob):
    data = bytearray(blob)
    require(data[:4] == b"BCH\0" and len(data) >= 68, "Unexpected Core Enforcer model")
    base, strings, gpu, raw, extra, reloc = struct.unpack_from("<6I", data, 8)
    require(68 <= base < strings < gpu < raw < extra == reloc < len(data), "Unexpected model sections")
    require(reloc + word(data, 52) == len(data) and (len(data) - reloc) % 4 == 0, "Bad relocation table")
    refs = []
    textures = {}
    for (entry,) in struct.iter_unpack("<I", data[reloc:]):
        kind = entry >> 25
        if kind in (0, 1, 2):
            continue
        address = gpu + 4 * (entry & 0x1FFFFFF)
        require(kind in (37, 38, 39, 40, 46) and address + 4 <= raw, "Unexpected GPU reference")
        offset = word(data, address) & 0x7FFFFFFF
        require(raw + offset < extra, "Bad GPU address")
        refs.append((address, offset))
        if kind == 37:
            require(gpu + 16 <= address and address + 16 <= raw, "Bad texture commands")
            width, height = struct.unpack_from("<HH", data, address - 16)
            require(word(data, address + 12) in (0xF008E, 0xF0096, 0xF009E), "Missing texture format")
            require(word(data, address + 8) == 0 and width and height, "Expected RGBA8 texture")
            struct.pack_into("<I", data, address + 8, 4)
            size = width * height * 4
            require(textures.setdefault(offset, size) == size, "Inconsistent texture dimensions")

    # Each texture object references three PICA lists and a format/mip pair.
    table = base + word(data, base + 36)
    count = word(data, base + 40)
    require(0 < len(textures) <= count and table + 4 * count <= strings, "Bad texture table")
    for i in range(count):
        fmt = base + word(data, table + 4 * i) + 24
        require(fmt + 4 <= strings and word(data, fmt) == 0x100, "Unexpected texture descriptor")
        struct.pack_into("<I", data, fmt, 0x104)

    # Vertex and index buffers move as well. Keep their high flag bits.
    for address, offset in refs:
        shift = sum(size // 2 for start, size in textures.items() if start < offset)
        require(shift <= offset, "Overlapping texture data")
        struct.pack_into("<I", data, address, word(data, address) - shift)
    shrink = sum(textures.values()) // 2
    for pos in (24, 28, 44):
        struct.pack_into("<I", data, pos, word(data, pos) - shrink)
    limit = extra
    for offset, size in sorted(textures.items(), reverse=True):
        start = raw + offset
        require(start + size <= limit, "Overlapping texture ranges")
        data[start : start + size] = rgba4(data[start : start + size])
        limit = start
    return bytes(data)


def mind_blown_surface(blob):
    # On the two verified face models, the first tile bank contains the
    # colored sphere. The source mask is not surface opacity. Using it
    # for alpha makes the sphere disappear and leaves only the dots.
    require(len(blob) == 1129332 and blob[:4] == b"BCH\0", "Unexpected Mind Blown model")
    gpu, raw = struct.unpack_from("<II", blob, 16)
    require(raw == 9600 and gpu + 28 <= raw, "Unexpected head texture offset")
    require(struct.unpack_from("<HH", blob, gpu) == (256, 128), "Unexpected head texture size")
    require(word(blob, gpu + 16) == 0 and word(blob, gpu + 24) == 0, "Expected first RGBA8 surface")
    data = bytearray(blob)
    data[raw : raw + 256 * 128 * 4 : 4] = b"\xff" * (256 * 128)
    return bytes(data)


# Use four model channels for playback. Reuse them only after the
# previous track ends. Mind Blown plays one head per timeline.
# All original sequences and model banks stay available in staging.
MODEL_CUES = {
    1010: (
        (0, 1, 2, 3, 0, 1),
        (
            218,
            256,
            294,
            524,
            562,
            588,
            626,
            818,
            856,
            882,
            920,
            1112,
            1150,
            1188,
            1214,
            1252,
            1278,
            1316,
            1342,
            1380,
            1406,
            1444,
            1642,
        ),
    ),
    1031: (
        (0, 1, 2, 3, 0),
        (
            414,
            452,
            478,
            516,
            670,
            696,
            734,
            760,
            798,
            824,
            1016,
            1054,
            1092,
            1156,
            1182,
            1220,
            1246,
            1284,
            1386,
            1424,
            1450,
            1488,
        ),
    ),
    1041: ((0, None), (256, 294, 332, 358, 396, 434)),
    1042: ((None, 0), (256, 294, 332, 358, 396, 434)),
}


def fit_models(data, index):
    groups, offsets = MODEL_CUES[index]
    lengths = {63: 38, 67: 38, 73: 26, 80: 26}
    out = bytearray(data)
    # End the two outgoing tracks just before the new phase at frame 180.
    if index == 1010:
        for p, expected in ((218, (22, 181, 0, 0, 63, 1055)), (524, (110, 180, 1, 0, 63, 1056))):
            require(len(out) >= p + 18 and struct.unpack_from("<IIHHHI", out, p) == expected, "Bad Core Enforcer track")
            struct.pack_into("<I", out, p + 4, 179)
    occupied = {}
    spans = {}
    limit = 16
    remove = []
    for p in offsets:
        require(limit <= p and p + 14 <= len(out) - 4, "Bad model event position")
        start, end, group, _, cmd = struct.unpack_from("<IIHHH", out, p)
        require(group < len(groups) and cmd in lengths and start <= end, "Unexpected model event")
        limit = p + lengths[cmd]
        require(limit <= len(out) - 4, "Truncated model event")
        channel = groups[group]
        if channel is None:
            remove.append((p, limit))
            continue
        if cmd == 63:
            require(group not in spans and occupied.get(channel, -1) < start, "Overlapping model tracks")
            spans[group] = (start, end)
            occupied[channel] = end
        else:
            require(group in spans and spans[group][0] <= start and end <= spans[group][1], "Orphaned model cue")
        struct.pack_into("<H", out, p + 8, channel)
    require(len(spans) == sum(c is not None for c in groups), "Missing model track")
    for start, end in reversed(remove):
        del out[start:end]
    return bytes(out)


# Only the new message records and their strings travel with the pack.
EXTRA_MESSAGES = {
    18: "1f7152f99e6aaca97b0670eb95e5645de6466866e6369b9c79ed80de5ff4e33d",
    36: "8fd1e29af5a71648c018f48d22ae59aa4203997282a3e90f8a103531cfd3b25f",
    37: "a91841a4df27de8efaf92914d5f803e37a87418b4b1b103c6952b10575d4b4d0",
    113: "4d7e4f4a36774ad70a26f67e0ead0a4c9c3b2f46e0cde77a25dcc55e52002a98",
    114: "4d7e4f4a36774ad70a26f67e0ead0a4c9c3b2f46e0cde77a25dcc55e52002a98",
    115: "9e514d17a8584204374a121927a59485caea4f13836e3571890c43c4b008391d",
    116: "4d7e4f4a36774ad70a26f67e0ead0a4c9c3b2f46e0cde77a25dcc55e52002a98",
    117: "4eec794f7471073e123b96adcb6e3d0cb02994b0857622a389c9fb8188f3f0e6",
    148: "10919d67444db354b7fbc840b9fa872697dcc2dee4ec5f1e15a1bf72caa8f31b",
    149: "cfb4122afd91e62c80c545780c425c6618a29a3a93df769f250a087f97ca5ba4",
}


def terrain_items(raw):
    blocks = members(raw)
    require(len(blocks) == 776 and all(len(row) == 36 for row in blocks), "Unexpected held item layout")
    # Keep the gap reserved. Reuse the regular held-item flags, with no
    # passive hold effect. Activation is registered by the exact item ID.
    blocks.extend([bytes(36)] * (885 - len(blocks)))
    for index in (879, 881, 882, 883, 884):
        item = bytearray(blocks[545])
        item[2:4] = bytes(2)
        item[6] = 60 if index == 879 else 10
        item[14] = int(index != 879)
        blocks[index] = bytes(item)
    return rebuild(raw, blocks)


def extend_messages(data, extra):
    require(len(data) >= 20 and len(extra) >= 4, "Missing message header")
    start, count = struct.unpack_from("<HH", extra)
    size = len(data) - 16
    require(struct.unpack_from("<HHIII", data) == (1, start, size, 0, 16), "Unexpected message section")
    require(word(data, 16) == size and 4 + 8 * start <= size, "Truncated message section")
    shift = 8 * count
    require(count > 0 and 4 + shift < len(extra) and count + start <= 65535, "Invalid new message count")
    output = bytearray(data[: 20 + 8 * start])
    for i in range(20, len(output), 8):
        struct.pack_into("<I", output, i, word(output, i) + shift)
    for i in range(4, 4 + shift, 8):
        offset, units, flags = struct.unpack_from("<IHH", extra, i)
        require(offset + units * 2 <= len(extra) - 4 - shift, "Incomplete message")
        output.extend(struct.pack("<IHH", size + shift + offset, units, flags))
    output.extend(data[20 + 8 * start :])
    output.extend(extra[4 + shift :])
    struct.pack_into("<HI", output, 2, start + count, len(output) - 16)
    struct.pack_into("<I", output, 16, len(output) - 16)
    return bytes(output)


def inflate_field(blob):
    require(blob[:4] in (b"\x11\x80\x39\x01", b"\x11\x80\x72\x01"), "Unexpected compressed terrain")
    size = int.from_bytes(blob[1:4], "little")
    out = bytearray()
    pos = 4
    while len(out) < size:
        flags = blob[pos]
        pos += 1
        for b in range(7, -1, -1):
            if len(out) == size:
                break
            if not flags & (1 << b):
                out.append(blob[pos])
                pos += 1
                continue
            tag = blob[pos] >> 4
            width = 3 if tag == 0 else 4 if tag == 1 else 2
            cmd = int.from_bytes(blob[pos : pos + width], "big")
            pos += width
            count = ((cmd >> 12) & 255) + 17 if not tag else ((cmd >> 12) & 65535) + 273 if tag == 1 else tag + 1
            distance = (cmd & 4095) + 1
            for _ in range(count):
                out.append(out[-distance])
    require(len(out) == size, "Truncated terrain")
    return out


def psychic_model(bg, field):
    """Repack the seven field meshes into the five compatible 3DS draw groups."""
    require(len(field) == 84844 and field[:4] == b"PTF1" and word(field, 4) == 750, "Invalid field packet")
    require(len(bg) == 80256 and bg[:4] == b"BG\x04\0", "Expected Rev 2 field container")
    mdl = bytearray(bg[128:0x12F00])
    raw, end = struct.unpack_from("<II", mdl, 20)
    require(raw == 0x3B80 and end == 0x12480, "Unexpected BCH layout")
    commands = bytearray(mdl[:raw])
    reloc = bytearray(mdl[end : end + word(mdl, 52)])
    # Original ETC blocks for ground, wall, glow and haze. Convert the narrow
    # halo to ETC1A4 with opaque coverage, retaining the color blocks.
    data = bytearray(field[17024:21120] + field[25216:27264])
    halo = field[27264:29312]
    for i in range(256):
        data += b"\xff" * 8 + halo[i * 8 : i * 8 + 8]
    data += field[21120:25216] + field[128:16512]
    require(len(data) == 0x7800, "Incorrect field texture layout")
    for cmd in [0x39C0, 0x39F0, 0x3A20]:
        require(word(commands, cmd) == 0x1800, "Incorrect halo address")
        struct.pack_into("<HH", commands, cmd - 16, 128, 32)

    # Each vertex contains position, three UV pairs and the original color.
    # The Ruby materials have a single animated UV set. Preserve native vertex
    # formats and use normals facing the center on the two curved walls.
    meshes = [
        (29312, 261, 900),
        (41552, 301, 1140),
        (55872, 151, 540),
        (62992, 122, 240),
        (68352, 41, 180),
        (70352, 301, 1140),
        (84672, 4, 6),
    ]
    vb = [0x3020, 0x31E0, 0x33A0, 0x3560, 0x3700]
    ib = [0x30C0, 0x3280, 0x3440, 0x35F0, 0x37A0]
    elements = []
    for slot, group in enumerate([(3,), (1, 2), (0,), (5,), (4, 6)]):
        struct.pack_into("<I", commands, vb[slot], len(data))
        indices = []
        count = 0
        for i in group:
            pos, n, num = meshes[i]
            for j in range(n):
                at = pos + 40 * j
                x, y, z, u, v = struct.unpack_from("<5f", field, at)
                red, green, blue, alpha = field[at + 36 : at + 40]
                data += struct.pack("<3f", x, y + 0.5, z)
                if slot in (1, 3):
                    height = max(y, 0)
                    length = (x * x + z * z + height * height) ** 0.5
                    normal = (0.0, 1.0, 0.0) if i == 2 or not length else (-x / length, -height / length, -z / length)
                    data += struct.pack("<3f", *normal)
                data += struct.pack("<ff", u, v)
                if slot != 1:
                    if i == 3:
                        red = green = blue = 255
                    data += bytes([red, green, blue, alpha])
            for index in struct.unpack_from("<%dH" % num, field, pos + 40 * n):
                require(index < n, "Invalid field triangle")
                indices.append(index + count)
            count += n
        elements.append((count, indices))
    for slot, (count, indices) in enumerate(elements):
        cmd = ib[slot]
        wide = count > 255
        struct.pack_into("<I", commands, cmd, len(data))
        struct.pack_into("<I", commands, cmd + 8, len(indices))
        data += struct.pack("<%d%s" % (len(indices), "H" if wide else "B"), *indices)
        data += bytes(-len(data) % 4)
        ref = (cmd - 0x2240) // 4
        old = struct.pack("<I", ((39 if slot == 1 else 40) << 25) | ref)
        require(reloc.count(old) == 1, "Field index relocation not found")
        offset = reloc.index(old)
        reloc[offset : offset + 4] = struct.pack("<I", ((39 if wide else 40) << 25) | ref)
    struct.pack_into("<I", commands, 44, len(data))
    data += bytes(-len(data) % 128)
    struct.pack_into("<II", commands, 24, raw + len(data), raw + len(data))
    model = commands + data + reloc
    model += bytes(-len(model) % 128)
    start = 128 + len(model)
    head = bytearray(bg[:128])
    for at in (8, 12, 16, 20):
        struct.pack_into("<I", head, at, word(head, at) + start - 0x12F00)
    tail = bytearray(bg[0x12F00:])
    # Material animation. Map the first source track of each material to
    # Ruby's linear float keys. Keep the secondary and mask tracks in PTF1.
    period = word(field, 4)
    tracks = struct.unpack_from("<18i", field, 16)
    anim = 0x280
    struct.pack_into("<f", tail, anim + 0x1C4, period)
    for j, delta in enumerate([tracks[0], tracks[1], tracks[17], 0, tracks[12], tracks[13], tracks[6], tracks[7]]):
        curve = anim + 0x250 + j * 60
        require(word(tail, curve + 4) == 0x44160000, "Unexpected UV curve")
        struct.pack_into("<f", tail, curve + 4, period)
        struct.pack_into("<f", tail, curve + 28, 1 / period)
        struct.pack_into("<6f", tail, curve + 36, 0, 0, delta / period, period, delta, delta / period)
    return bytes(head + model + tail)


def psychic_field(raw, field=None):
    if field is not None:
        blocks = members(raw)
        require(len(blocks) == 158, "Unexpected terrain slots")
        blocks.append(framed(psychic_model(inflate_field(blocks[154]), field)))
        return rebuild(raw, blocks)
    # Legacy packs do not carry the new scene.
    # Preserve the animation, geometry, ETC alpha, selector bits and mip layout
    # of the verified mist field. Only the base color pairs change.
    blocks = members(raw)
    require(len(blocks) == 158, "Unexpected terrain slots")
    bg = inflate_field(blocks[154])
    base = 128 + word(bg, 128 + 20)
    require(bg[128:131] == b"BCH" and base == 0x3C00, "Unknown field texture bank")

    def colors(top):
        if top & 2:
            a = [(top >> shift) & 31 for shift in (27, 19, 11)]
            b = [v + ((top >> shift & 7) ^ 4) - 4 for v, shift in zip(a, (24, 16, 8))]
            return (a, b), 31
        return [[(top >> shift - offset) & 15 for shift in (28, 20, 12)] for offset in (0, 4)], 15

    for start, end, stride in ((0, 0x1000, 16), (0x1000, 0x1800, 8), (0x1800, 0x3800, 16), (0x3800, 0x7800, 16)):
        for i in range(base + start + stride - 4, base + end, stride):
            top = word(bg, i)
            pair, scale = colors(top)
            result = top & 0xFD
            for side, (red, green, blue) in enumerate(pair):
                lum = max(0, min(15, (red * 3 + green * 5 + blue * 2) * 15 // (10 * scale)))
                rgb = (lum * 11 // 15, lum * 6 // 15, min(15, lum * 3 // 2))
                for shade, shift in zip(rgb, (28, 20, 12)):
                    result |= shade << (shift - 4 * side)
            struct.pack_into("<I", bg, i, result)
    blocks.append(framed(bg))
    return rebuild(raw, blocks)


def psychic_sequence(rows):
    # Pair the imported field particle with the Gen 6 environment commands.
    # The second particle channel of the stock Electric sequence is omitted.
    cue = rows[1001]
    seq = bytearray(rows[113])
    require(len(seq) == 530 and word(cue, 134) == 2131 and word(seq, 458) == 5, "Unexpected field cues")
    struct.pack_into("<I", seq, 458, 6)
    for i in (414, 476):
        struct.pack_into("<3f", seq, i, 0.69, 0.39, 0.98)
    seq[142:378] = cue[112:210]
    return bytes(seq)


def resources(source, folder):
    stage = folder / "OmegaRuby" / "Staging"

    def read(path):
        require(folder.resolve() in path.resolve().parents and path.stat().st_size < 0x1000000, "Invalid asset path")
        return path.read_bytes()

    def load(name):
        return json.loads(read(stage / (name + ".json")))

    particles = {v["slot"]: stage / "CGFX" / ("{}.bcres".format(v["slot"])) for v in load("particles").values()}
    models = {v["slot"]: folder / v["file"] for group in load("models").values() for v in group.values()}
    sequences = {v["slot"]: stage / "SESD" / ("{}.sesd".format(v["slot"])) for v in load("sequences").values()}
    additions = {"a/0/3/1": particles, "a/0/3/2": models, "a/0/3/4": sequences}
    field_path = folder / "Native" / "psychic.ptf"
    field = None
    if field_path.exists():
        field = verified(
            read(field_path), "af5e64706c57f421fdaa3ad72378eadf4e1cec970130a18107a5eac6f12b016c", "Native/psychic.ptf"
        )
    yield FIELDS, psychic_field(source[FIELDS], field)
    yield ITEMS, terrain_items(source[ITEMS])
    for key, (_, _, digest) in FILES.items():
        blocks = members(source[key])
        if key == MOVES:
            data = read(stage / "a-1-8-9.expanded.garc")
        else:
            if key == "a/0/7/3":
                for i in (14, 15, 16):
                    blocks[i] = read(stage / f"a-0-7-3-member-{i}.expanded.msg")
            else:
                for idx, path in sorted(additions[key].items()):
                    require(idx == len(blocks), "Non-contiguous effect slots")
                    effect = read(path)
                    if key == "a/0/3/4" and idx in PARTICLE_CHANNELS:
                        effect = reuse_channels(effect, PARTICLE_CHANNELS[idx])
                    blocks.append(effect if key == "a/0/3/4" else framed(effect))
            data = rebuild(source[key], blocks)
        verified(data, digest, key + " (expanded)")
        if key == "a/0/3/2":
            for idx in (*CORE_RGBA4, 1084, 1085):
                original = read(models[idx])
                require(framed(original) == blocks[idx], "Model changed after validation")
                convert = compact_core_model if idx in CORE_RGBA4 else mind_blown_surface
                blocks[idx] = framed(convert(original))
            data = rebuild(source[key], blocks)
        if key == "a/0/3/4":
            rows = members(data)
            # Keep the same charge, explosion and sound timing for both palettes.
            # The longer secondary sequence remains intact in staging.
            rows[1001] = psychic_sequence(rows)
            rows[1042] = rows[1041]
            for index in MODEL_CUES:
                rows[index] = fit_models(rows[index], index)
            data = rebuild(data, rows)
        if key == "a/0/7/3":
            rows = members(data)
            for index, checksum in EXTRA_MESSAGES.items():
                suffix = f"{index}.extra"
                extra = verified(read(folder / "Native" / suffix), checksum, suffix)
                rows[index] = extend_messages(rows[index], extra)
            data = rebuild(data, rows)
        yield key, data


def timeline_map(folder):
    raw = (folder / "OmegaRuby" / "Staging" / "move-to-sequences.json").read_bytes()
    verified(raw, "d0fc1b0d50c467142d51e80a2d67aece983d3fe340d4e9162c1bff4da5b24aba", "move-to-sequences.json")
    mapping = {int(k): v for k, v in json.loads(raw).items()}
    require(
        tuple(sorted(mapping)) == IDS
        and sorted(i for slots in mapping.values() for i in slots) == list(range(976, 1046)),
        "Incorrect timeline mapping",
    )
    return mapping


def code_patch():
    # Five literal pools in the move profile, cache and English text readers.
    # The resident WD allocation already uses the archive's actual row count.
    data = bytearray(b"PATCH")
    for addr in (0x169214, 0x17608C, 0x3B59F8, 0x3B5C14, 0x450890):
        data += (addr - 0x100000).to_bytes(3, "big") + b"\x00\x04" + struct.pack("<I", 723)
    return bytes(data + b"EOF")


# Native event registrations are keyed by move, independently of the WD routine field.
# Route shared mechanisms via existing registrations, retaining the incoming move ID.
# Spirit Shackle and Anchor Shot require the post-damage trap from Thousand
# Waves (615). Block (335) only applies its trap during a status action.
EVENTS = {660: 252, 662: 615, 663: 498, 669: 76, 674: 602, 677: 615, 681: 500, 706: 280, 717: 162}


# KCE1 only contains this project's ARMv6K callbacks and the per-move event
# descriptors. Build it with regular_move_native/compile_events.py. Never load
# an unverified callback table from the selected pack.
EVENT_SHA256 = "4d1f0c6c6b97c74891a0923675057af69238cf087b37044170add4937dbad749"
NATIVE_START = 0xD78C8
TEXT_GROWTH = 0x3000


def parse_events(blob):
    require(len(blob) >= 16, "Missing event module")
    magic, size, finish, count = struct.unpack_from("<4sIII", blob)
    require(magic == b"KCE1" and size % 4 == 0 and 16 + size + 8 * count == len(blob), "Invalid event module")
    require(
        NATIVE_START <= finish < NATIVE_START + size
        and finish % 4 == 0
        and NATIVE_START + size <= 0xD8000 + TEXT_GROWTH,
        "Invalid event code",
    )
    callbacks = {}
    for move, kind, target in struct.iter_unpack("<HHI", blob[16 + size :]):
        require(move in IDS and move not in EVENTS and 0 < kind < 256, "Invalid event registration")
        require(0x180 <= target < NATIVE_START + size and target % 4 == 0, "Invalid callback")
        require(kind not in callbacks.setdefault(move, {}), "Duplicate event")
        callbacks[move][kind] = target
    return blob[16 : 16 + size], finish, callbacks


def link_events(d, blob, slot):
    code, finish, callbacks = parse_events(verified(blob, EVENT_SHA256, "Native/events.arm"))

    def put(i, v):
        struct.pack_into("<I", d, i, v)

    def add(i, n):
        put(i, word(d, i) + n)

    # The dispatcher uses a count and a relative offset in the upper and
    # lower halfwords respectively. The callback arrays live in the original
    # read-only segment and receive absolute pointers at load time.
    offset = 0xE6690
    relocations = bytearray()
    # Field ID 4 is owned by slot 10 of the battle field, not by the caster.
    # Its lifetime, replacement, switch-out and expiration follow native terrain.
    field = callbacks[678]
    require(set(field) == {170, 61, 46}, "Invalid Psychic Terrain hooks")
    require(
        word(d, 0xC4DD8) == 0xE3510001 and word(d, 0xAD1A0) == 0xE59F1004, "Unknown native field or projectile selector"
    )
    require(word(d, 0x1AE54) == 0xEB026AC1 and word(d, 0xB5A98) == 0, "Unknown side registration")
    put(0x1AE54, 0xEB000000 | ((NATIVE_START + 0x120 - 0x1AE54 - 8) // 4))
    # Preserve stock comparisons and branch destinations outside Psychic Terrain.
    require(
        word(d, 0xBAB6C) == word(d, 0xBFE68) == 0xE3500006 and word(d, 0xC47A8) == 0xE3500001,
        "Unexpected terrain move selector",
    )
    for site in (0xBC37C, 0xBB5B4, 0xBA28C):
        require(word(d, site) == (0xEB000000 | (((0x50784 - site - 8) // 4) & 0xFFFFFF)), "Unexpected terrain timer")
        put(site, 0xEB000000 | ((NATIVE_START + 0x100 - site - 8) // 4))
    for site, delta in ((0xC4DD8, 0x40), (0xAD1A0, 0x80), (0xBAB6C, 0xA0), (0xBFE68, 0xC0), (0xC47A8, 0xE0)):
        put(site, 0xEA000000 | ((NATIVE_START + delta - site - 8) // 4))
    for kind in (61, 46):
        require(not any(d[offset : offset + 8]), "Occupied field descriptor")
        put(offset, kind)
        relocations.extend(
            struct.pack("<IBBBBi", ((offset + 4 - 0xD8000) << 4) | 1, 2, 0, 0, 0, field.pop(kind) - 0x180)
        )
        offset += 8
    require(word(d, 0x1AF1C) == 0xEB002A5F, "Unknown field application")
    put(0x1AF1C, 0xEB000000 | ((NATIVE_START + 0x24C - 0x1AF1C - 8) // 4))
    # Keep the two registries separate from move IDs. See init.S for
    # their original table bases and the item entry and transfer paths.
    for site, delta in ((0x6D2B8, 0x160), (0xAE6F0, 0x190), (0xB4AA8, 0x1C0), (0xB4B98, 0x1F0)):
        require(word(d, site) == 0xE3A04000 and word(d, site + 44) == 0xE0880184, "Unknown registry layout")
        put(site, 0xEA000000 | ((NATIVE_START + delta - site - 8) // 4))
    require(offset == 0xE66A0 and len(code) >= 0x250, "Missing terrain registry")
    for key, delta in (
        (226, 0x220),
        (881, 0x230),
        (94, 0x240),
        (148, 0x240),
        (94, 0x244),
        (156, 0x244),
        (97, 0x244),
        (123, 0x248),
        (205, 0x3E0),
        (17, 0x3F0),
    ):
        require(not any(d[offset : offset + 8]), "Occupied terrain descriptor")
        put(offset, key)
        relocations.extend(
            struct.pack("<IBBBBi", ((offset + 4 - 0xD8000) << 4) | 1, 2, 0, 0, 0, NATIVE_START + delta - 0x180)
        )
        offset += 8
    for move, events in callbacks.items():
        put(slot + 4 * (move - 659), (len(events) << 16) | (offset - 0xDDFA8))
        for kind, target in events.items():
            require(offset + 8 <= 0xE7000 and not any(d[offset : offset + 8]), "Event table overflow")
            put(offset, kind)
            relocations.extend(struct.pack("<IBBBBi", ((offset + 4 - 0xD8000) << 4) | 1, 2, 0, 0, 0, target - 0x180))
            offset += 8
    put(0xE701C, offset - 0xD8000)
    # Extend internal relocations into the space before initialized data.
    # Shift the initializer once and consume the equivalent file-end padding.
    count = len(relocations)
    data = word(d, 0xB8)
    require(
        count > 0
        and data == word(d, 0x128) + 12 * word(d, 0x12C)
        and data + count + word(d, 0xBC) <= len(d)
        and d[-count:] == bytes([0xCC]) * count,
        "Invalid relocation bounds",
    )
    d[data + count :] = d[data:-count]
    d[data : data + count] = relocations
    add(0x12C, count // 12)
    add(0xB8, count)
    add(0xE7024, count)
    # Grow text by whole pages. Only file offsets move. Existing segment-
    # relative relocations, import indices and export symbols stay unchanged.
    for i in [
        0x84,
        0x90,
        0xB4,
        0xB8,
        *range(0xC0, 0x134, 8),
        0xE7018,
        0xE7024,
        0xE7054,
        0xE705C,
        *range(0xEA7C8, 0xEC804, 8),
    ]:
        add(i, TEXT_GROWTH)
    for i in range(0xE70B0, 0xE70EC, 20):
        for j in (0, 4, 12):
            add(i + j, TEXT_GROWTH)
    put(0xE7010, 0xD8000 + TEXT_GROWTH - 0x180)
    d[0xD8000:0xD8000] = bytes(TEXT_GROWTH)
    # The trainer has finished scoring its move. Check the selected lane
    # before the command is packed. Never rewrite a manual or Instruct order.
    require(
        len(code) >= 0x414 and word(d, 0xD78C) == 0xE5940010 and word(d, 0xD790) == 0xEAFFFF77,
        "Unexpected trainer command site",
    )
    put(0xD790, 0xEA000000 | ((NATIVE_START + 0x3F4 - 0xD798) // 4))
    put(0x6F7F8, 0xEA000000 | ((NATIVE_START - 0x6F800) // 4))
    put(0x1C774, 0xEB000000 | ((finish - 0x1C77C) // 4))
    d[NATIVE_START : NATIVE_START + len(code)] = code
    return bytes(d)


def battle_module(original, timelines, blob):
    d = bytearray(verified(original, BATTLE_DIGEST, MODULE))

    def put(pos, value):
        struct.pack_into("<I", d, pos, value)

    def jump(src, dst, op=0xEA000000):
        require((dst - src) % 4 == 0 and abs(dst - src) < 0x2000000, "Invalid ARM branch")
        put(src, op | (((dst - src - 8) // 4) & 0xFFFFFF))

    for at in (0x79C60, 0x7A31C):
        require(word(d, at) == 622, "Unknown battle move limit")
        put(at, 723)

    # ARMv6K, position-independent within the original module's aligned code page.
    start = 0xD7628
    require(not any(d[start:0xD8000]), "Battle extension would overlap existing code")
    jump(0x5C324, start, 0xAA000000)  # bge, leaving the original fast path alone
    put(start, 0xE3520000)  # cmp r2,0 (special-event mode)
    jump(start + 4, 0x5C350, 0x0A000000)
    put(start + 8, 0xE2412C02)  # sub r2,r1,512
    put(start + 12, 0xE2422093)  # sub r2,r2,147
    put(start + 16, 0xE352003F)  # cmp r2,63
    jump(start + 20, 0x5C350, 0x8A000000)
    put(start + 24, 0xE28F0014)  # adr r0,table
    put(start + 28, 0xE7902102)  # ldr r2,[r0,r2,lsl 2]
    put(start + 32, 0xE3520000)
    jump(start + 36, 0x5C350, 0x0A000000)  # unassigned ID
    variant = start + 0x280
    require(timelines[720] == [1041, 1042], "Missing Mind Blown head variants")
    head = 0xDAF00
    put(start + 40, 0xE3510E2D)  # cmp r1,720
    jump(start + 44, head, 0x0A000000)
    jump(start + 48, variant)
    # Attack, defense and the damage event previously read a fixed category.
    # Keep the solved category in the hit history for subsequent reactions.
    for sites, callee, entry in (
        ((0xD2214,), 0x4A0, 0x2B0),
        ((0x28754,), 0x4A8, 0x2F0),
        ((0x20E98, 0x22E84, 0x6FBB4), 0x840, 0x250),
        ((0x1F6C0,), 0x75C30, 0x264),
        ((0x260AC,), 0x75C30, 0x26C),
        ((0x4FAD8, 0x4FCA0, 0x4FE38), 0x840, 0x28C),
    ):
        for site in sites:
            expected = 0xEB000000 | (((callee - site - 8) // 4) & 0xFFFFFF)
            require(word(d, site) == expected, "Unexpected native battle call")
            jump(site, NATIVE_START + entry, 0xEB000000)

    # Terrain 4 uses a distinct persistent scene with battle animations
    # disabled, and the matching transition when they are enabled.
    require(
        struct.unpack_from("<12I", d, 0xE30A8) == (1, 1, 2, 5, 3, 2, 638, 720, 721, 722, 638, 638),
        "Unknown terrain table",
    )
    put(0xE30B8, 6)
    put(0xE30D0, 1001)
    require(word(d, 0x5C410) == 0xE3510E3D, "Unknown system sequence limit")
    jump(0x5C410, NATIVE_START + 0x320)

    require(word(d, 0xCBA58) == 0xE92D4010, "Unknown Gale Wings callback")
    jump(0xCBA58, NATIVE_START + 0x3F0)

    # Solar Blade follows the same charge / attack cue as Solar Beam.
    require(timelines[669][1] == timelines[669][0] + 1, "Missing Solar Blade strike")
    put(variant, 0xE241CC02)  # sub ip,r1,512
    put(variant + 4, 0xE35C009D)  # cmp ip,157
    put(variant + 8, 0x05D4C749)  # ldrbeq ip,[r4,0x749]
    put(variant + 12, 0x035C0001)  # cmpeq ip,1
    put(variant + 16, 0x02822001)  # addeq r2,r2,1
    put(variant + 20, 0xE5944444)  # ldr r4,[r4,0x444]
    jump(variant + 24, 0x5C338)
    for move in IDS:
        put(start + 52 + 4 * (move - 659), timelines[move][0])

    # Select the existing handler index before the linear search. r5 stays
    # unchanged so duplicate checks, lookup of move data and PP keep the real ID.
    handlers = [word(d, 0xDDFA8 + 8 * i) for i in range(297)]
    slot = start + 0x140
    jump(0x6F78C, slot)
    put(slot, 0xE2454C02)  # sub r4,r5,512
    put(slot + 4, 0xE2444093)  # sub r4,r4,147
    put(slot + 8, 0xE354003F)
    jump(slot + 12, slot + 36, 0x8A000000)
    put(slot + 16, 0xE28FC014)  # adr ip,event_table
    put(slot + 20, 0xE79C4104)  # ldr r4,[ip,r4,lsl 2]
    put(slot + 24, 0xE3540000)
    jump(slot + 28, 0x6F7A0, 0x1A000000)
    jump(slot + 32, 0x6F84C)  # no event attached
    put(slot + 36, 0xE3A04000)  # original mov r4,0
    jump(slot + 40, 0x6F790)
    for move, donor in EVENTS.items():
        require(handlers.count(donor) == 1 and handlers.index(donor) > 0, "Unknown event registration")
        put(slot + 44 + 4 * (move - 659), handlers.index(donor))
    d = bytearray(link_events(d, blob, slot + 44))
    # Use the presentation manager's position mapping, just like the camera.
    # The displayed model holds the palette the game selected on entry.
    # A missing or inactive lane keeps the normal sequence in r2.
    selector = (
        0xE92D400E,  # push {r1,r2,r3,lr}
        0xE5D41744,  # ldrb r1,[r4,0x744] (user position)
        0xE3510006,  # cmp r1,6
        0x2A00000F,  # bhs normal
        0xE5940000,  # ldr r0,[r4]
        0xE590C148,  # ldr ip,[r0,0x148]
        0xE1A00004,  # mov r0,r4
        0xE12FFF3C,  # blx ip
        0xE3500006,  # cmp r0,6
        0x2A000009,  # bhs normal
        0xE59412C8,  # ldr r1,[r4,0x2c8] (actor count)
        0xE1500001,  # cmp r0,r1
        0x2A000006,  # bhs normal
        0xE0840100,  # add r0,r4,r0,lsl 2
        0xE5900100,  # ldr r0,[r0,0x100]
        0xE3500000,  # cmp r0,0
        0x15900164,  # ldrne r0,[r0,0x164]
        0xE3500000,  # cmp r0,0
        0x15D003D4,  # ldrbne r0,[r0,0x3d4] (shiny)
        0xEA000000,  # b restore
        0xE3A00000,  # normal: mov r0,0
        0xE8BD400E,  # restore: pop {r1,r2,r3,lr}
        0xE3500001,  # cmp r0,1
        0x02822001,  # addeq r2,r2,1
    )
    end = head + len(selector) * 4
    require(NATIVE_START + word(blob, 4) <= head and end + 4 <= 0xD8000 + TEXT_GROWTH, "Head selector overlap")
    require(not any(d[head : end + 4]), "Occupied head selector")
    for i, instruction in enumerate(selector):
        put(head + i * 4, instruction)
    jump(end, variant + 20)
    return bytes(d)


def learnset(raw, assignments):
    blocks = members(raw)
    require(len(blocks) == 826, "Unexpected level-up table")
    changes = {}
    for item in assignments:
        species, level, move = map(int, item.split(":"))
        require(
            1 <= species <= 825 and 1 <= level <= 100 and move in IDS, "Use SPECIES:LEVEL:MOVE with a regular addition"
        )
        changes.setdefault(species, []).append((move, level))
    for species, add in changes.items():
        pairs = list(struct.iter_unpack("<HH", blocks[species]))
        require(pairs and pairs.pop() == (65535, 65535) and pairs and pairs[0][1] == 1, "Unexpected species learnset")
        existing = {m for m, _ in pairs}
        for move, level in add:
            require(move not in existing, "Move already taught to this species")
            existing.add(move)
            pairs.append((move, level))
        # Stable sort leaves all original moves in order, including level ties.
        pairs.sort(key=lambda pair: pair[1])
        require(len(pairs) <= 64, "Choose a shorter level-up list (64 moves maximum)")
        blocks[species] = b"".join(struct.pack("<HH", *p) for p in pairs) + b"\xff" * 4
    return rebuild(raw, blocks)


def terrain_slots(raw, abilities, items):
    rows = members(raw)
    require(
        len(rows) == 827 and all(len(row) == 80 for row in rows[:-1]) and rows[-1] == b"".join(rows[:-1]),
        "Unexpected species or form table",
    )
    for options, allowed, start, width in (
        (abilities, (226, 227, 228, 229), 24, 1),
        (items, (879, 881, 882, 883, 884), 12, 2),
    ):
        used = set()
        for option in options:
            species, slot, value = map(int, option.split(":"))
            require(1 <= species <= 825 and 1 <= slot <= 3 and value in allowed, "Invalid terrain assignment")
            require((species, slot) not in used, "Duplicate terrain slot")
            used.add((species, slot))
            row = bytearray(rows[species])
            at = start + width * (slot - 1)
            row[at : at + width] = value.to_bytes(width, "little")
            rows[species] = bytes(row)
    rows[-1] = b"".join(rows[:-1])
    return rebuild(raw, rows)


def build(image, folder, destination, assignments, surges=(), wild_items=()):
    require(not destination.exists(), "Choose a new output folder")
    source = read_image(image, assignments, bool(surges or wild_items))
    timelines = timeline_map(folder)
    with tempfile.TemporaryDirectory(dir=destination.parent) as tmp:
        out = Path(tmp) / TITLE
        rom = out / "romfs"
        for key, data in resources(source, folder):
            path = rom / key
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
        event_path = folder / "Native" / "events.arm"
        require(
            folder.resolve() in event_path.resolve().parents and event_path.stat().st_size <= 0x4000,
            "Invalid event file",
        )
        (rom / MODULE).write_bytes(battle_module(source[MODULE], timelines, event_path.read_bytes()))
        (out / "code.ips").write_bytes(code_patch())
        if assignments:
            path = rom / LEARN
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(learnset(source[LEARN], assignments))
        if surges or wild_items:
            path = rom / PERSONAL
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(terrain_slots(source[PERSONAL], surges, wild_items))
        destination.mkdir()
        out.rename(destination / TITLE)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("image", type=Path, help="Readable Omega Ruby Rev 2 .3ds or .cci")
    parser.add_argument("pack", type=Path, help="Extracted KC-Moves-Ultra-Sun-ORAS folder")
    parser.add_argument("output", type=Path, help="New private staging directory")
    parser.add_argument(
        "--learn",
        action="append",
        default=[],
        metavar="SPECIES:LEVEL:MOVE",
        help="Append an optional level-up entry. Repeat for additional moves.",
    )
    parser.add_argument(
        "--surge",
        action="append",
        default=[],
        metavar="SPECIES:SLOT:ABILITY",
        help="Assign ability 226–229 to slot 1, 2 or 3 (hidden). Repeat for additional slots.",
    )
    parser.add_argument(
        "--wild-item",
        action="append",
        default=[],
        metavar="SPECIES:SLOT:ITEM",
        help="Assign item 879 or 881–884 to wild held-item slot 1–3. Original encounter odds apply.",
    )
    args = parser.parse_args()
    try:
        build(args.image, args.pack, args.output, args.learn, args.surge, args.wild_item)
    except (ValueError, KeyError, OSError, TypeError, struct.error) as err:
        parser.error(str(err))
    print(f"Built {args.output / TITLE} with 54 new move IDs and {len(args.learn)} level-up assignments.")
    print("Experimental native battle effects. Use an isolated English Azahar profile. Keep generated files private.")


if __name__ == "__main__":
    main()
