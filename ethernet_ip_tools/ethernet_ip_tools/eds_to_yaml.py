"""Convert cyclic Class 1 Exclusive Owner connections to device YAML v1."""

import argparse
import logging
from pathlib import Path
import re
from tempfile import NamedTemporaryFile

import yaml

LOG = logging.getLogger(__name__)
# CIP atomic type code -> (YAML name, width in bits).
TYPES = {
    0xC1: ("BOOL", 1), 0xC2: ("SINT", 8), 0xC3: ("INT", 16),
    0xC4: ("DINT", 32), 0xC6: ("USINT", 8), 0xC7: ("UINT", 16),
    0xC8: ("UDINT", 32), 0xCA: ("REAL", 32), 0xCB: ("LREAL", 64),
    0xD1: ("BYTE", 8), 0xD2: ("WORD", 16), 0xD3: ("DWORD", 32),
}


def parse_eds(data):
    """Decode explicitly because eds_pie assumes ASCII for bytes."""
    from eds_pie.eds_pie import CIP_EDS

    logging.getLogger("eds_pie").setLevel(logging.WARNING)
    try:
        return CIP_EDS(data.decode("utf-8-sig")).to_json()
    except Exception as error:
        # eds_pie 1.2 raises plain Exception for lexical and syntax errors.
        raise ValueError(f"EDS parse failed: {error}") from error


def number(value, params):
    """Resolve a decimal/hex literal or a reference to a Param default."""
    token = str(value).strip()
    if re.fullmatch(r"Param\d+|\[Param\d+\]", token):
        key = token.strip("[]")
        param = params.get(key, [])
        if len(param) < 12 or param[11] == "":
            raise ValueError(f"{key}: missing default")
        token = str(param[11])
    return int(token, 16 if token.lower().startswith("0x") else 10)


def resolve_path(text, params):
    path = []
    for token in text.split():
        byte = number(token, params) if "Param" in token else int(token, 16)
        if not 0 <= byte <= 255:
            raise ValueError(f"Invalid path byte {token}")
        path.append(byte)
    if not path or len(path) > 510 or len(path) % 2:
        raise ValueError("Invalid connection path length")
    return path


def logical_segments(path):
    """Read padded 8/16/32-bit logical segments without scanning data bytes."""
    index = 0
    while index < len(path):
        tag = path[index]
        kind = tag & 0xFC
        fmt = tag & 3
        if kind not in (0x20, 0x24, 0x2C, 0x30) or fmt == 3:
            raise ValueError(f"Unsupported logical path segment 0x{tag:02x}")
        start = index + (1 if fmt == 0 else 2)
        index = start + (1 << fmt)
        if index > len(path):
            raise ValueError("Truncated logical path segment")
        yield kind, int.from_bytes(path[start:index], "little")


def build_assembly(key, entry, params, size, instance):
    """Resolve a fixed layout while preserving gaps in the member bit stream."""
    if len(entry) < 3:
        raise ValueError(f"{key}: incomplete Assembly definition")
    if entry[1]:
        segments = logical_segments(resolve_path(entry[1], params))
        for kind, value in segments:
            if kind in (0x24, 0x2C) and value != instance:
                raise ValueError(f"{key}: path conflicts with instance {instance}")
    if entry[2] != "":
        declared = number(entry[2], params)
        if size is not None and size != declared:
            raise ValueError(f"{key}: inconsistent Assembly size")
        size = declared

    fields = []
    names = set()
    cursor = 0
    for index in range(6, len(entry), 2):
        bits = entry[index]
        ref = entry[index + 1] if index + 1 < len(entry) else ""
        location = f"{key} member {(index - 6) // 2 + 1} ({ref})"
        param = params.get(ref, [])
        spec = TYPES.get(param[4]) if len(param) > 6 else None
        if bits != "":
            width = number(bits, params)
        elif spec and spec[0] == "BOOL":
            width = 1
        elif len(param) > 5 and param[5] != "":
            width = number(param[5], params) * 8
        elif spec:
            width = spec[1]
        else:
            raise ValueError(f"{location}: unknown width")
        if width <= 0:
            raise ValueError(f"{location}: invalid bit length")
        offset, bit = divmod(cursor, 8)
        cursor += width
        if not spec or not param[6]:
            if ref:
                LOG.warning("%s: reserving %d bits without a mapped field", location, width)
            continue

        data_type, expected = spec
        name = param[6]
        if name in names:
            raise ValueError(f"{location}: duplicate name {name}")
        names.add(name)
        field = {"name": name, "type": data_type, "offset": offset}
        if data_type == "BOOL":
            if width not in (1, 8):
                raise ValueError(f"{location}: invalid BOOL width")
            field["bit"] = bit
        elif bit or width != expected or param[5] not in ("", expected // 8):
            raise ValueError(f"{location}: invalid alignment or width for {data_type}")
        for metadata_key, value in zip(("unit", "description"), param[7:9]):
            if value and value.strip():
                field[metadata_key] = value
        fields.append(field)

    if size is None:
        size = (cursor + 7) // 8
    if size <= 0 or cursor > size * 8:
        raise ValueError(f"{key}: missing or insufficient Assembly size")
    return {"size": size, "fields": fields}


def resolve_connection(entry, eds, assemblies):
    params = eds.get("Params", {})
    path = resolve_path(entry[14], params)
    segments = list(logical_segments(path))
    points = [value for kind, value in segments if kind == 0x2C]
    if len(points) != 2 or (0x20, 4) not in segments:
        raise ValueError("Expected two Assembly connection points")
    connection = {"name": entry[12], "path": path}
    # Connection Manager groups each direction as RPI, size, format.
    for direction, instance, base, shift in (
        ("output", points[0], 3, 8), ("input", points[1], 6, 12)
    ):
        format_code = (entry[1] >> shift) & 7
        if format_code not in (0, 4):
            raise ValueError(f"{direction}: unsupported real-time format {format_code}")
        header = format_code == 4
        size = number(entry[base], params) if entry[base] != "" else None
        ref = entry[base + 1]
        if ref:
            definition = eds.get("Assembly", {}).get(ref)
            if not definition:
                raise ValueError(f"{direction}: missing {ref}")
            layout = build_assembly(ref, definition, params, size, instance)
        elif size:
            layout = {"size": size, "fields": []}
        else:
            raise ValueError(f"{direction}: missing Assembly size")
        if not 1 <= layout["size"] <= 65535 - 2 - (4 if header else 0):
            raise ValueError(f"{direction}: unsupported Large Forward Open size")
        if instance in assemblies and assemblies[instance] != layout:
            raise ValueError(f"Conflicting definitions for Assembly {instance}")
        assemblies[instance] = layout
        connection[direction] = {"assembly": instance, "run_idle_header": header}
    return connection


def convert(eds):
    connections = {}
    assemblies = {}
    for key, entry in eds.get("Connection Manager", {}).items():
        if not re.fullmatch(r"Connection\d+", key):
            continue
        try:
            transport, flags = entry[:2]
            # Require cyclic Class 1 Exclusive Owner and fixed point-to-point I/O.
            if transport & 0x04010002 != 0x04010002 or flags & 0x00440005 != 0x00440005:
                LOG.warning("%s: skipping unsupported transport or I/O mode", key)
                continue
            connections[key] = resolve_connection(entry, eds, assemblies)
        except (IndexError, TypeError, ValueError, AttributeError) as error:
            raise ValueError(f"{key}: {error}") from error
    if not connections:
        raise ValueError("No supported Class 1 Exclusive Owner connection")
    device = eds.get("Device", {})
    result = {"version": 1}
    info = {key: device[src] for key, src in (
        ("vendor_name", "VendName"), ("product_name", "ProdName")
    ) if device.get(src)}
    if info:
        result["device"] = info
    result["connections"] = connections
    result["assemblies"] = assemblies
    return result


def write_yaml(path, document):
    out = NamedTemporaryFile(mode="w", encoding="utf-8", dir=path.parent, delete=False)
    temporary = Path(out.name)
    try:
        with out:
            yaml.safe_dump(document, out, allow_unicode=True, sort_keys=False)
        temporary.replace(path)
    finally:
        temporary.unlink(missing_ok=True)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("eds", type=Path)
    parser.add_argument("yaml", type=Path)
    args = parser.parse_args(argv)
    logging.basicConfig(level=logging.WARNING, format="%(levelname)s: %(message)s")
    try:
        if args.eds.resolve() == args.yaml.resolve():
            raise ValueError("Input and output paths must differ")
        write_yaml(args.yaml, convert(parse_eds(args.eds.read_bytes())))
    except (OSError, ValueError, yaml.YAMLError, ImportError) as error:
        parser.exit(1, f"{args.eds}: {error}\n")


if __name__ == "__main__":
    main()
