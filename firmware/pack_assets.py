"""Build-time, lossless assets. Only Python's standard library is needed."""
from pathlib import Path
from itertools import groupby
import re

ROOT = Path(__file__).resolve().parent


def table(name, values):
    size = max(values).bit_length()
    kind = "uint8_t" if size <= 8 else "uint16_t" if size <= 16 else "uint32_t"
    lines = [",".join(map(str, values[i:i+32])) for i in range(0, len(values), 32)]
    return "static constexpr " + kind + " " + name + "[]={\n" + ",\n".join(lines) + "\n};\n"


def encode(row):
    # 1..127 literal bytes, or 0x80 + repeat count, followed by one byte.
    pending, buf = bytearray(), bytearray()
    def flush():
        if pending:
            buf.append(len(pending))
            buf.extend(pending)
            pending.clear()
    for b, run in groupby(row):
        n = len(list(run))
        if n >= 3:
            flush()
            buf.extend([128 + n, b])
        else:
            pending.extend([b] * n)
    flush()
    return buf


def decode(data, pos, width):
    row = bytearray()
    while len(row) < width:
        tag = data[pos]
        pos += 1
        if tag > 128:
            row.extend([data[pos]] * (tag - 128))
            pos += 1
        else:
            row.extend(data[pos:pos+tag])
            pos += tag
    return row


def rows(name, data, width, compress=True):
    if len(data) % width:
        raise ValueError(name + ": incomplete block")
    offsets, pool, index = {}, bytearray(), []
    for start in range(0, len(data), width):
        row = data[start:start+width]
        if row not in offsets:
            offsets[row] = len(pool) if compress else len(pool) // width
            pool.extend(encode(row) if compress else row)
        index.append(offsets[row])
    for i, pos in enumerate(index):
        restored = decode(pool, pos, width) if compress else pool[pos*width:(pos+1)*width]
        if data[i*width:(i+1)*width] != restored:
            raise ValueError(f"{name} mismatch at {i}")
    return table(name+"Index", index) + table(name+"Pool", pool)


def build(dst):
    source = ROOT / "src"
    result = ["#pragma once\nnamespace Packed {\n"]
    for name, width, length in (("pages", 40, 124800), ("tiles", 40, 28800),
                                ("art", 48, 144000), ("pocket", 8, 10240),
                                ("pocket_mask", 8, 10240)):
        raw = (source / (name+".h")).read_text(encoding="utf8")
        array, rest = raw.split("{", 1)[1].split("};", 1)
        data = bytes(map(int, re.findall(r"\d+", array)))
        if len(data) != length:
            raise ValueError(name + ": unexpected bitmap dimensions")
        result.append(rows(name, data, width, width != 8))
        if name == "art":
            if "bar[]" not in rest:
                raise ValueError("Missing barcode table")
            result.append(rest)
    result.append("\n}\n")
    dst.parent.mkdir(parents=True, exist_ok=True)
    content = "".join(result).encode("utf8")
    if not dst.exists() or dst.read_bytes() != content:
        dst.write_bytes(content)
