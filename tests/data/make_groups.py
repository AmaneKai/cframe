"""Make groups.parquet: four row groups with rising values and their statistics.

Standard library only, so no packages are needed:  python3 tests/data/make_groups.py
"""
import pathlib
import struct


def varint(v):
    out = bytearray()
    while True:
        b, v = v & 0x7F, v >> 7
        out.append(b | (0x80 if v else 0))
        if not v:
            return bytes(out)


def zigzag(v):
    return varint((v << 1) ^ (v >> 63))


def struct_(*fields):                     # Thrift compact: (id, type, bytes)
    out, last = bytearray(), 0
    for fid, typ, val in fields:
        out += bytes([((fid - last) << 4) | typ]) + val
        last = fid
    return bytes(out) + b"\0"


def i32(i, v): return (i, 5, zigzag(v))
def i64(i, v): return (i, 6, zigzag(v))
def binary(i, v): return (i, 8, varint(len(v)) + v)
def inner(i, body): return (i, 12, body)
def lst(i, typ, items): return (i, 9, bytes([(len(items) << 4) | typ]) + b"".join(items))


INT32, BYTE_ARRAY, ROWS, GROUPS = 1, 6, 25, 4
data = bytearray(b"PAR1")


def chunk(name, typ, values, stats):
    page = bytes(values)
    header = struct_(i32(1, 0), i32(2, len(page)), i32(3, len(page)),
                     inner(5, struct_(i32(1, ROWS), i32(2, 0), i32(3, 3), i32(4, 3))))
    offset = len(data)
    data.extend(header + page)
    size = len(data) - offset
    fields = [i32(1, typ), lst(2, 5, [zigzag(0)]), lst(3, 8, [varint(len(name)) + name]), i32(4, 0),
              i64(5, ROWS), i64(6, size), i64(7, size), i64(9, offset)]
    if stats:
        low, high = stats
        fields.append(inner(12, struct_(binary(5, struct.pack("<i", high)), binary(6, struct.pack("<i", low)))))
    return struct_(i64(2, offset), inner(3, struct_(*fields)))


groups = []
for g in range(GROUPS):
    numbers = range(g * ROWS, (g + 1) * ROWS)
    n = chunk(b"n", INT32, b"".join(struct.pack("<i", v) for v in numbers), (numbers[0], numbers[-1]))
    words = [b"row%d" % v for v in numbers]
    s = chunk(b"s", BYTE_ARRAY, b"".join(struct.pack("<I", len(w)) + w for w in words), None)
    groups.append(struct_(lst(1, 12, [n, s]), i64(2, 0), i64(3, ROWS)))

schema = [struct_(binary(4, b"schema"), i32(5, 2)),
          struct_(i32(1, INT32), i32(3, 0), binary(4, b"n")),
          struct_(i32(1, BYTE_ARRAY), i32(3, 0), binary(4, b"s"), i32(6, 0))]
footer = struct_(i32(1, 1), lst(2, 12, schema), i64(3, ROWS * GROUPS), lst(4, 12, groups))
data.extend(footer + struct.pack("<I", len(footer)) + b"PAR1")
pathlib.Path(__file__).with_name("groups.parquet").write_bytes(data)
