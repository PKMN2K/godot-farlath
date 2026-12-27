#!/usr/bin/env python3
"""Attach the original material animation and texture banks to an MTE battler GLB.

Input is one extracted battler folder. Use --reader to point at the oras_bch
folder in Blender ORAS. The reader is imported without initializing Blender.
Requires Python 3, numpy and Pillow. No ROM, archive key or network required.
"""

import argparse
import copy
import hashlib
import io
import json
import struct
import sys
import types
from pathlib import Path

import numpy as np
from PIL import Image

EXT = "MTE_battler_materials"
VARIANT = "KHR_materials_variants"
BPP = (32, 24, 16, 16, 16, 16, 16, 8, 8, 8, 4, 4, 4, 8)


def load_reader(folder):
    package = types.ModuleType("oras_bch")
    package.__path__ = [str(folder)]
    sys.modules["oras_bch"] = package
    from oras_bch import material_anim, read_assets, read_pica

    return read_assets, read_pica, material_anim


def require(test, label):
    if not test:
        raise ValueError(label)


def words(*values):
    return struct.pack("<%dI" % len(values), *values)


def textures(source, reader):
    ra, rp, _ = reader
    result = {}
    for part in ra.parts(ra.decompress(source)):
        h = ra.H3D(part)
        for at in h.entries(3):
            name = h.name(at + 28)
            regs = dict(rp.commands(h.data, at))
            dim, pos, fmt = regs[0x82], regs[0x85], h.data[at + 24]
            w, height = (dim >> 16) & 2047, dim & 2047
            n = w * height * BPP[fmt] // 8
            raw = bytes(h.data[pos : pos + n])
            require(
                len(raw) == n and all(8 <= k <= 1024 and not (k & (k - 1)) for k in (w, height)), "Bad texture " + name
            )
            result[name] = (w, height, fmt, raw)
    return result


def states(source, reader):
    # The combined editing BCH resets stencil/blend state. Read those from
    # the original model, omitting the separate shadow model.
    ra, rp, _ = reader
    result = {}
    for part in ra.parts(ra.decompress(source)):
        h = ra.H3D(part)
        for mdl in h.entries(0):
            for at in h.array(mdl + 0x34, 44, 4096):
                mat = h.material(at)
                regs = dict(rp.commands(h.data, h.uint(at) + 0xC8))
                result.setdefault(mat.name, (mat, regs))
            if result:
                return result
    raise ValueError("Missing source model")


def coords(model, name, binary, doc, primitive):
    # Use triangle corners. A seam collapsed by a mirrored fallback UV can
    # have two distinct source coordinates on the same indexed GLB vertex.
    def array(i):
        a = doc["accessors"][i]
        view = doc["bufferViews"][a["bufferView"]]
        dim = {"SCALAR": 1, "VEC3": 3}[a["type"]]
        dt = {5121: "u1", 5123: "<u2", 5125: "<u4", 5126: "<f4"}[a["componentType"]]
        return np.ndarray(
            (a["count"], dim),
            dt,
            binary,
            view.get("byteOffset", 0) + a.get("byteOffset", 0),
            (view.get("byteStride", np.dtype(dt).itemsize * dim), np.dtype(dt).itemsize),
        )

    idx = array(primitive["indices"]).ravel()
    actual = array(primitive["attributes"]["POSITION"])[idx]
    positions, uv, colors = [], [], []
    for mesh in model.meshes:
        if model.materials[mesh.material].name != name:
            continue
        points = mesh.attributes[0]
        tex = mesh.attributes.get(4, np.zeros((len(points), 2)))
        color = mesh.attributes.get(3, np.ones((len(points), 4)))
        for triangles, _, _ in mesh.parts:
            colors.append(color[triangles.ravel(), :4])
            positions.append(points[triangles.ravel(), :3])
            uv.append(tex[triangles.ravel(), :2])
    require(
        np.allclose(np.vstack(positions), actual, atol=0.0001, rtol=0),
        "GLB topology or vertex order changed on " + name,
    )
    uv = np.vstack(uv).reshape(-1, 3, 2)
    require(np.isfinite(uv).all() and np.abs(uv).max() < 16, "Invalid UV on " + name)
    # GLTFDocument converts glTF winding to clockwise on import.
    rgba = np.vstack(colors).reshape(-1, 3, 4)
    require(np.isfinite(rgba).all(), "Invalid vertex color")
    rgb = np.rint(rgba[:, [0, 2, 1], :].clip(0, 1) * 255).astype("u1")
    st = np.rint(uv[:, [0, 2, 1], :] * 2048).astype("<i2")
    return np.concatenate([st.view("u1"), rgb], axis=-1).tobytes()


def visibility_tracks(source, reader, actions, model):
    """Read PB companions without renumbering missing movement slots."""
    if source is None:
        return {}
    ra = reader[0]
    data = ra.decompress(source)
    require(data[:2] == b"PB", "Expected the battle PB archive")
    slots = {int(name.partition("_")[0]) for name in actions}
    mesh_names = {mesh.name for mesh in model.meshes}
    tracks = {}
    for blob, number in ra.sections(data):
        slot = number - 1  # PB directory entry 0 holds the skeleton.
        if slot not in slots or blob[:4] != b"BCH\0":
            continue
        h = ra.H3D(blob)
        for pos in h.entries(10):
            end = struct.unpack_from("<f", h.data, pos + 8)[0]
            require(0 <= end <= 300 and end.is_integer(), "Bad visibility clip length")
            for ref in h.array(pos + 12, 4, 4096):
                at = h.uint(ref)
                name = h.name(at)
                if name not in mesh_names:
                    continue
                kind, start, last, _, ptr, count = struct.unpack_from("<IffIII", h.data, at + 4)
                require(
                    kind == 0x8002F and start == 0 and last == count - 1 and 1 <= count <= end + 1,
                    "Unsupported visibility curve on " + name,
                )
                size = (count + 7) // 8
                require(h.root <= ptr <= len(h.data) - size, "Missing visibility keys")
                keys = np.unpackbits(np.frombuffer(h.data, "u1", size, ptr), bitorder="little")[:count]
                values = np.pad(keys, (0, int(end) + 1 - count), mode="edge")
                curves = tracks.setdefault(name, {})
                require(slot not in curves, "Repeated visibility track")
                curves[slot] = values
    return {name: curves for name, curves in tracks.items() if any(not v.all() for v in curves.values())}


def split_surfaces(doc, model, binary, visibility):
    """Keep one draw per contiguous run of triangles controlled by the same node."""
    result = []
    for primitive in doc["meshes"][0]["primitives"]:
        material = doc["materials"][primitive["material"]]
        name = material["name"]
        raw = coords(model, name, binary, doc, primitive)
        runs = []
        for mesh in model.meshes:
            if model.materials[mesh.material].name != name:
                continue
            node = mesh.name if mesh.name in visibility else None
            count = sum(tris.size for tris, _, _ in mesh.parts)
            if runs and runs[-1][0] == node:
                runs[-1][1] += count
            else:
                runs.append([node, count])
        first = 0
        for node, count in runs:
            curves = visibility.get(node, {})
            hidden = 1 in curves and not curves[1][0]
            part = primitive
            if len(runs) > 1 or hidden:
                part = copy.deepcopy(primitive)
                accessor = doc["accessors"][primitive["indices"]].copy()
                require("sparse" not in accessor and primitive.get("mode", 4) == 4, "Need indexed triangles")
                width = {5121: 1, 5123: 2, 5125: 4}[accessor["componentType"]]
                accessor.update(byteOffset=accessor.get("byteOffset", 0) + width * first, count=count)
                for k in ("min", "max"):
                    accessor.pop(k, None)
                part["indices"] = len(doc["accessors"])
                doc["accessors"].append(accessor)
                mat = copy.deepcopy(material)
                mat["name"] += f"_Part{len(result)}"
                if hidden:
                    # A basic glTF viewer shows only the rest expression.
                    mat.update(alphaMode="MASK", alphaCutoff=0.5)
                    pbr = mat["pbrMetallicRoughness"]
                    pbr.setdefault("baseColorFactor", [1, 1, 1, 1])[3] = 0
                part["material"] = len(doc["materials"])
                doc["materials"].append(mat)
            result.append((part, name, raw[first * 8 : (first + count) * 8], curves, hidden))
            first += count
        require(first * 8 == len(raw), "Bad triangle partition on " + name)
    return result


def battle_record(source, reader):
    """Read a Rev 2 model group's final PC member, with or without LZ."""
    raw = source if source[:2] == b"PC" else reader[0].decompress(source)
    require(len(raw) >= 28 and raw[:4] == b"PC\x02\x00", "Expected an ORAS battle configuration")
    start, second, end = struct.unpack_from("<III", raw, 4)
    require(
        start == 16 and second == 80 and end == len(raw) and end >= 88 and end % 8 == 0, "Invalid configuration offsets"
    )
    height, adjusted, camera = struct.unpack_from("<III", raw, start)
    require(0 <= height <= 65535 and adjusted <= 65535 and camera <= 2, "Invalid battle dimensions")
    return dict(cm_per_unit=1, cm_height=height or 100, cm_adjust_height=adjusted, camera_class=camera if height else 1)


def encode(glb, bch, pc, regular, shiny, reader, lighting_reference=None, battle_config=None, battle=None):
    ra, rp, ma = reader
    json_size = struct.unpack_from("<I", glb, 12)[0]
    doc = json.loads(glb[20 : 20 + json_size])
    require(len(doc["meshes"]) == 1 and len(doc["buffers"]) == 1, "Expected one skinned mesh")
    binary = bytearray(glb[28 + json_size :])
    # Only remove the suffix appended by this exporter. Never silently discard
    # unknown extensions or materials from another program.
    if EXT in doc.get("extensions", {}):
        previous = doc["extensions"][EXT]
        require(
            previous["version"] in (1, 2) and previous["bufferView"] == len(doc["bufferViews"]) - 1,
            "Use the unmodified fallback GLB",
        )
        for key in (EXT, VARIANT):
            if key in doc["extensions"]:
                del doc["extensions"][key]
                doc["extensionsUsed"].remove(key)
        for primitive in doc["meshes"][0]["primitives"]:
            if VARIANT in primitive.get("extensions", {}):
                del primitive["extensions"][VARIANT]
        if previous["version"] == 2:
            require(battle is not None, "Supply the original battle PB for this GLB")
            doc["meshes"][0]["primitives"] = previous["originalPrimitives"]
        for key, count in previous["originalCounts"].items():
            require(key in ("images", "textures", "materials", "bufferViews", "accessors"), "Invalid saved sizes")
            del doc[key][count:]
        del binary[previous["originalBytes"] :]
    require(VARIANT not in doc.get("extensions", {}), "Input already defines material variants")
    sizes = {key: len(doc[key]) for key in ("images", "textures", "materials", "bufferViews")}
    original = len(binary)
    model_file = ra.H3D(bch)
    model = model_file.model(next(model_file.entries(0)))
    materials = states(pc, reader)
    # Custom test packs prefix their native materials to avoid collisions
    # with a simultaneously loaded opponent. Preserve the original GLB names.
    if lighting_reference is not None:
        materials = {name.removeprefix("GJ_"): data for name, data in materials.items()}
    banks = [textures(src, reader) for src in (regular, shiny)]
    clips = list(ma.clips(model_file))
    actions = {a["name"] for a in doc["animations"]}
    visibility = visibility_tracks(battle, reader, actions, model)
    original_parts = doc["meshes"][0]["primitives"]
    if visibility:
        original_parts = copy.deepcopy(original_parts)
        sizes["accessors"] = len(doc["accessors"])
    parts = split_surfaces(doc, model, binary, visibility)
    primitives = [x[0] for x in parts]
    doc["meshes"][0]["primitives"] = primitives
    names = [doc["materials"][p["material"]]["name"] for p in primitives]
    require(0 < len(names) <= 16 and len(names) == len(set(names)), "Unexpected material layout")
    views, pixels, uv, surfaces = {}, bytearray(), bytearray(), bytearray()

    def bind_normal(name):
        material = materials[name][0]
        return (
            not name.lower().startswith("fire")
            and "PokeFire" not in material.shader
            and material.textures[2].lower().endswith("nor")
        )

    # Native PC files can carry their own signed lighting tables. An explicit
    # reference is still checked strictly for custom models. Older readers
    # without the tables retain the signed DOT3 fallback per material.
    external = lighting_reference is not None
    references = states(lighting_reference, reader) if external else materials
    lit = {}
    for _, name, _, _, _ in parts:
        if not bind_normal(name) or name in lit:
            continue
        target = materials[name][0]
        src = (references.get("GJ_" + name) or references.get(name)) if external else references[name]
        require(src and src[0].textures == target.textures, "Unmatched lighting reference for " + name)
        channels = getattr(src[0], "reflection", ())
        if not channels or len(channels) != 3 or not all(channels):
            require(not external, "Missing signed lighting tables for " + name)
            continue
        for _, data in channels:
            require(len(data) == 256 and min(data) >= 0 and max(data) <= 0xFFFFFF, "Bad response table")
        lit[name] = b"".join(words(*data) for _, data in channels)
    require(not external or lit, "No normal-mapped materials in lighting reference")
    if lit:
        # Split meshes can share a material. The runtime indexes by surface,
        # including the initially hidden ones, so duplicate their table here.
        empty = bytes(3072)
        for _, name, _, _, _ in parts:
            pixels.extend(lit.get(name, empty))

    def register(name):
        if not name:
            return 0
        if name not in views:
            desc = []
            for bank in banks:
                w, h, fmt, raw = bank[name]
                if desc and bank[name] == banks[0][name]:
                    desc.extend(desc[:4])
                else:
                    desc.extend([w, h, fmt, len(pixels)])
                    pixels.extend(raw)
            views[name] = words(*desc)
        return list(views).index(name) + 1

    def add_view(raw):
        binary.extend(bytes(-len(binary) % 4))
        doc["bufferViews"].append({"buffer": 0, "byteOffset": len(binary), "byteLength": len(raw)})
        binary.extend(raw)
        return len(doc["bufferViews"]) - 1

    animated = {(t.material, (t.target - 21) // 3) for c in clips for t in c.tracks}
    cache = {}
    variant_count = 0
    for primitive, name, raw, _, hidden in parts:
        mat, reg = materials[name]
        uv.extend(raw)
        effect = name.lower().startswith("fire") or "PokeFire" in mat.shader
        flags = int(effect) | (2 if reg.get(0x101, 0) == 0x76760000 else 0)
        flags |= 4 if reg.get(0x107, 0x1F51) & 4096 else 0
        flags |= 8 if "iris" in name.lower() else 0
        flags |= 16 if reg.get(0x40, 0) else 0
        # Only named third-unit bind normals carry lighting vectors. Never
        # reinterpret a stencil texture, dummy, iris mask or fire as a vector.
        normal = bind_normal(name)
        if normal:
            require(all(b[mat.textures[2]][2] in (0, 1) for b in banks), "Expected RGB8 or RGBA8 normal map")
            flags |= 32
            if name in lit:
                flags |= 64
        flags |= 128 if hidden else 0
        surfaces.extend(words(len(raw) // 8, flags, reg.get(0x104, 0), reg.get(0x105, 0)))
        for i in range(3):
            mode, x, y, rot, s, t = mat.uv[6 * i : 6 * i + 6]
            require(not rot and not mode, "Unsupported UV rotation or mapping mode on " + name)
            u, v = mat.wrap[2 * i : 2 * i + 2]
            tex = mat.textures[i]
            active = i == 0 or effect or mat.cutout or (name, i) in animated or (normal and i == 2)
            # Static color stages can mix the second texture into a lit body.
            if i == 1 and name in lit and tex:
                active |= any(
                    ((stage[0] >> shift) & 15) == 4 for stage in mat.tev["stages"] for shift in (0, 4, 8, 16, 20, 24)
                )
            surfaces.extend(struct.pack("<II4f", register(tex) if active else 0, u | v << 2, x, y, s, t))
        tev = mat.tev
        surfaces.extend(words(tev["update"], tev["buffer"]))
        for stage in tev["stages"]:
            surfaces.extend(words(*stage))
        # Standard KHR variants give other glTF viewers a regular/shiny choice.
        primary = mat.textures[0]
        if not primary or effect or banks[0][primary] == banks[1][primary]:
            continue
        if primary not in cache:
            w, h, fmt, raw = banks[1][primary]
            image = rp.decode(memoryview(raw), fmt, w, h)
            png = io.BytesIO()
            Image.fromarray(image).save(png, format="PNG", compress_level=3)
            doc["images"].append(
                {"name": primary + "_Shiny", "bufferView": add_view(png.getvalue()), "mimeType": "image/png"}
            )
            cache[primary] = len(doc["textures"])
            doc["textures"].append({"source": len(doc["images"]) - 1})
        variant = copy.deepcopy(doc["materials"][primitive["material"]])
        variant["name"] += "_Shiny"
        variant["pbrMetallicRoughness"]["baseColorTexture"] = {"index": cache[primary]}
        primitive.setdefault("extensions", {})[VARIANT] = {
            "mappings": [{"material": len(doc["materials"]), "variants": [0]}]
        }
        doc["materials"].append(variant)
        variant_count += 1

    # Fixed-rate offsets are sampled on the same endpoints as the pose.
    tracks, samples, dynamic = bytearray(), bytearray(), set()

    def append_track(slot, key, pair):
        require(1 <= slot <= 18 and 1 <= len(pair) <= 301, "Invalid action range")
        tracks.extend(words(slot, key, len(pair), len(samples)))
        samples.extend(pair.tobytes())

    for clip in clips:
        require(clip.name in actions, "Material action has no pose " + clip.name)
        slot = int(clip.name.split("_", 1)[0])
        for track in clip.tracks:
            if track.target == 7 and lighting_reference is not None:
                # BMT1 supports UV offsets only. Keep constant emission.
                continue
            require(track.target in (21, 24, 27), "Unsupported track type")
            indices = [i for i, part in enumerate(parts) if part[1] == track.material]
            if not indices:
                continue
            unit = (track.target - 21) // 3
            start = materials[track.material][0].uv[unit * 6 + 4 : unit * 6 + 6]
            pair = np.empty((clip.samples, 2), dtype="<f4")
            for i, axis in enumerate(track.axes):
                pair[:, i] = start[i] if axis is None else axis
            require(np.isfinite(pair).all() and np.abs(pair).max() < 4096, "Bad UV offsets")
            if (pair == pair[0]).all():
                if np.allclose(pair[0], start, rtol=0, atol=1e-7):
                    continue
                pair = pair[:1]
            else:
                dynamic.add(track.material)
            for part in indices:
                append_track(slot, part * 3 + unit, pair)
    for i, (_, _, _, curves, hidden) in enumerate(parts):
        for slot, keys in sorted(curves.items()):
            if (keys == keys[0]).all():
                if bool(keys[0]) != hidden:
                    continue
                keys = keys[:1]
            pair = np.zeros((len(keys), 2), dtype="<f4")
            pair[:, 0] = keys
            append_track(slot, 3 * len(parts) + i, pair)
    require(len(surfaces) == len(names) * 216, "Bad surface stride")
    meta = surfaces + b"".join(views.values()) + tracks + samples
    offset = 32 + len(meta)
    total = offset + len(uv) + len(pixels)
    header = words(
        0x32544D42 if visibility else 0x31544D42,
        total,
        offset + len(uv),
        len(uv) // 8,
        len(names),
        len(views),
        len(tracks) // 16,
        offset,
    )
    packet = header + meta + uv + pixels
    require(
        total <= 8 * 1024 * 1024
        and len(views) <= 48
        and len(tracks) // 16 <= 18 * len(parts) * (4 if visibility else 3),
        "Material packet too large",
    )
    ext = {
        "version": 1,
        "bufferView": add_view(packet),
        "sha256": hashlib.sha256(packet).hexdigest(),
        "surfaces": names,
        "textures": list(views),
        "fps": 30,
        "originalCounts": sizes,
        "originalBytes": original,
    }
    if visibility:
        ext.update(version=2, originalPrimitives=original_parts)
    doc.setdefault("extensions", {})[EXT] = ext
    doc.setdefault("extensionsUsed", []).append(EXT)
    if variant_count:
        doc["extensions"][VARIANT] = {"variants": [{"name": "Shiny"}]}
        doc["extensionsUsed"].append(VARIANT)
    doc["buffers"][0]["byteLength"] = len(binary)
    binary.extend(bytes(-len(binary) % 4))
    if battle_config is not None:
        doc.setdefault("extras", {})["MTE_OR_battle"] = battle_record(battle_config, reader)
    else:
        doc.setdefault("extras", {}).setdefault("MTE_OR_battle", {"cm_per_unit": 1})
    data = json.dumps(doc, separators=(",", ":"), allow_nan=False).encode()
    data += b" " * (-len(data) % 4)
    result = (
        words(0x46546C67, 2, 28 + len(data) + len(binary), len(data), 0x4E4F534A)
        + data
        + words(len(binary), 0x004E4942)
        + binary
    )
    report = dict(
        bytes=total,
        materials=len(names),
        textures=len(views),
        tracks=len(tracks) // 16,
        clips=len(clips),
        dynamic=sorted(dynamic),
        variants=variant_count,
        sha256=ext["sha256"],
    )
    return result, report


if __name__ == "__main__":
    args = argparse.ArgumentParser(description=__doc__)
    args.add_argument("pack", type=Path)
    args.add_argument("output", type=Path)
    args.add_argument("--reader", required=True, type=Path)
    args.add_argument("--lighting-reference", type=Path, help="Matching PC or BCH with PokePack reflection tables")
    args.add_argument("--battle-config", type=Path, help="ORAS model group's eighth PC member (raw or LZ)")
    args.add_argument("--battle", type=Path, help="Original battle PB with mesh visibility curves")
    options = args.parse_args()

    def one(pattern):
        matches = list(options.pack.glob(pattern))
        require(len(matches) == 1, "Expected one " + pattern)
        return matches[0].read_bytes()

    result, stats = encode(
        one("MTE/*.glb"),
        one("ORAS/*.bch"),
        one("ORAS/Source/*-Model.pc.lz"),
        one("ORAS/Source/*-Regular.pt.lz"),
        one("ORAS/Source/*-Shiny.pt.lz"),
        load_reader(options.reader),
        options.lighting_reference.read_bytes() if options.lighting_reference else None,
        options.battle_config.read_bytes() if options.battle_config else None,
        options.battle.read_bytes() if options.battle else None,
    )
    with options.output.open("xb") as output:
        output.write(result)
    print(json.dumps(stats))
