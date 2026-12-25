"""Original bounded neutral self-phrase lane and raw-price oracle for tiny authored tests.
No supplier codec, device, historical input, model, production writer or archive kind.
"""

import bisect
import hashlib
import os
import stat
import struct
import sys
from pathlib import Path

LOW, HIGH = 1 << 23, 1 << 31
PROFILES = tuple((p, b, s) for p in (8, 10, 12) for b in (0, 2, 4, 6, 8) for s in (12, 10))
CUTOFFS = (1, 2, 4, 6, 10, 14, 20, 25, 30)
EFFORTS = (
    (1, 192),
    (2, 256),
    (4, 384),
    (8, 512),
    (16, 768),
    (32, 1536),
    (64, 3072),
    (128, 6144),
    (256, 12288),
    (1024, 65535),
)
MAGIC = b"FZSPH001"
FIXED = 76
PACKET_MAX = 8 * 1024 * 1024


def need(ok, reason):
    if not ok:
        raise ValueError(reason)


def vint(n):
    need(type(n) is int and 0 <= n <= 65536, "literal run extent")
    out = bytearray()
    while n >= 128:
        out.append((n & 127) | 128)
        n >>= 7
    out.append(n)
    return bytes(out)


def next_vint(data, pos):
    start = pos
    value = 0
    for shift in (0, 7, 14):
        need(pos < len(data), "literal run truncated")
        octet = data[pos]
        pos += 1
        value |= (octet & 127) << shift
        if not octet & 128:
            need(value <= 65536 and bytes(data[start:pos]) == vint(value), "canonical literal run")
            return value, pos
    raise ValueError("literal run extent")


def validate_tiny_graph(source, graph):
    need(type(source) is bytes and 0 < len(source) <= 64, "tiny independent oracle only")
    need(type(graph) is list and len(graph) == len(source), "one graph row per source position")
    for pos, entry in enumerate(graph):
        need(type(entry) is tuple and len(entry) == 2, "exact match row")
        distance, length = entry
        need(type(distance) is int and type(length) is int, "integer match row")
        if length == 0:
            need(distance == 0, "canonical unmatched row")
        else:
            need(1 <= distance <= pos and 4 <= length <= len(source) - pos, "prior same-window match extent")
            for k in range(length):
                need(source[pos + k] == source[pos - distance + k], "exact prior byte match")


def exhaustive(source, graph):
    """Deliberately enumerate all j and every shorter admitted prefix, not a range tree."""
    validate_tiny_graph(source, graph)
    n = len(source)
    best = [None] * (n + 1)
    best[n] = (len(vint(0)), ())
    for i in range(n - 1, -1, -1):
        chosen = (n - i + len(vint(n - i)), ())
        for j in range(i, n):
            distance, longest = graph[j]
            if not longest:
                continue
            for length in range(longest, 3, -1):
                suffix_cost, suffix = best[j + length]
                candidate_cost = j - i + len(vint(j - i)) + 4 + suffix_cost
                # Terminal choice wins equal price. Otherwise lexical j
                # ascending and length descending follows fixed enumeration.
                if candidate_cost < chosen[0]:
                    chosen = (candidate_cost, ((j, distance, length),) + suffix)
        best[i] = chosen
    return best[0]


def planes(values):
    need(all(type(v) is int and 0 <= v <= 65535 for v in values), "16-bit lane values")
    return bytes(v & 255 for v in values) + bytes(v >> 8 for v in values)


def raw_lanes(source, plan):
    need(type(source) is bytes and 0 < len(source) <= 65536, "independent window extent")
    need(type(plan) is tuple and len(plan) <= len(source) // 4, "match count")
    ctrl = bytearray()
    lit = bytearray()
    dist = []
    lengths = []
    pos = 0
    for start, distance, length in plan:
        need(type(start) is int and type(distance) is int and type(length) is int, "integer token")
        need(
            pos <= start and 1 <= distance <= min(start, 65535) and 4 <= length <= min(len(source) - start, 65535),
            "canonical source match",
        )
        need(all(source[start + k] == source[start - distance + k] for k in range(length)), "verified phrase bytes")
        ctrl.extend(vint(start - pos))
        lit.extend(source[pos:start])
        dist.append(distance - 1)
        lengths.append(length - 4)
        pos = start + length
    ctrl.extend(vint(len(source) - pos))
    lit.extend(source[pos:])
    result = (bytes(ctrl), planes(dist), planes(lengths), bytes(lit))
    need(sum(map(len, result)) <= len(source) + 3 * len(plan) + 3, "complete raw lane bound")
    return result


def decode_raw_lanes(n, matches, lanes):
    need(
        type(n) is int and 0 < n <= 65536 and type(matches) is int and 0 <= matches <= n // 4,
        "bounded declared window and matches",
    )
    need(type(lanes) is tuple and len(lanes) == 4 and all(type(x) is bytes for x in lanes), "closed four lanes")
    ctrl, dist, lengths, lit = lanes
    need(
        len(ctrl) <= 3 * (matches + 1) and len(dist) == len(lengths) == 2 * matches and len(lit) <= n - 4 * matches,
        "bounded raw lane lengths",
    )
    need(sum(map(len, lanes)) <= n + 3 * matches + 3, "complete raw lane bound")
    out = bytearray()
    cp = lp = 0
    for m in range(matches + 1):
        run, cp = next_vint(ctrl, cp)
        need(run <= n - len(out) and run <= len(lit) - lp, "literal coverage")
        out.extend(lit[lp : lp + run])
        lp += run
        if m == matches:
            break
        distance = 1 + dist[m] + 256 * dist[m + matches]
        length = 4 + lengths[m] + 256 * lengths[m + matches]
        need(
            1 <= distance <= min(len(out), 65535) and 4 <= length <= min(n - len(out), 65535),
            "prior same-window phrase bounds",
        )
        # No unowned bytes and no cross-window references. Re-reading the
        # evolving prior output is the canonical overlap rule.
        for _ in range(length):
            out.append(out[-distance])
    need(len(out) == n and cp == len(ctrl) and lp == len(lit), "complete exact lane termination")
    return bytes(out)


# Exact independent rANS cold reader from the previously qualified original natural oracle.
class Cursor:
    def __init__(self, value):
        self.body = memoryview(value)
        self.at = 0

    def take(self, count):
        need(type(count) is int and 0 <= count <= len(self.body) - self.at, "extent")
        a = self.at
        self.at += count
        return self.body[a : self.at]

    def word(self, n=4):
        return int.from_bytes(self.take(n), "little")

    def finish(self):
        need(self.at == len(self.body), "trailing extent")


def entropy(data, logical, expected):
    need(0 < len(data) < logical <= 65536 and 0 <= expected < len(PROFILES), "entropy extent")
    c = Cursor(data)
    precision, bits, shift, rows = (c.word(1), c.word(1), c.word(1), c.word(1) + 1)
    need((precision, bits, shift) == PROFILES[expected], "exact profile")
    need(rows <= 1 << bits and (1 << bits) + 257 * rows <= 66048, "model work bound")
    mass = 1 << precision
    models = {}
    last_context = -1
    for _ in range(rows):
        context, alphabet = c.word(1), c.word(1) + 1
        need(last_context < context < 1 << bits, "context order")
        last_context = context
        symbols, cumulative = [], [0]
        for _ in range(alphabet):
            symbol = c.word(1)
            freq = mass if alphabet == 1 else c.word(2)
            need((not symbols or symbol > symbols[-1]) and 0 < freq <= mass - cumulative[-1], "frequency")
            symbols.append(symbol)
            cumulative.append(cumulative[-1] + freq)
        need(cumulative[-1] == mass, "mass")
        models[context] = (symbols, cumulative)
    need(0 in models, "initial context")
    segments = (logical + (1 << shift) - 1) >> shift
    ends = [c.word() for _ in range(segments + 1)]
    streams = Cursor(c.take(len(c.body) - c.at))
    c.finish()
    need(ends[0] == 0 and ends[-1] == len(streams.body), "offset endpoints")
    out = bytearray()
    for i in range(segments):
        count = min(1 << shift, logical - len(out))
        n = ends[i + 1] - ends[i]
        need(4 <= n <= 2 * count + 4, "segment extent")
        seg = Cursor(streams.take(n))
        state, previous = seg.word(), 0
        need(LOW <= state < HIGH, "initial state")
        for _ in range(count):
            ctx = previous >> (8 - bits)
            need(ctx in models, "absent context")
            symbols, cum = models[ctx]
            slot = state & (mass - 1)
            index = bisect.bisect_right(cum, slot) - 1
            need(0 <= index < len(symbols), "symbol interval")
            state = (cum[index + 1] - cum[index]) * (state >> precision) + slot - cum[index]
            for _ in range(2):
                if state >= LOW:
                    break
                state = 256 * state + seg.word(1)
            need(LOW <= state < HIGH, "renormalization state")
            previous = symbols[index]
            out.append(previous)
        need(state == LOW, "terminal state")
        seg.finish()
    streams.finish()
    need(len(out) == logical, "decoded extent")
    return bytes(out)


def discover_oracle(source, effort):
    """Independent prior-prefix scan, no sorted key table or C++ graph producer."""
    need(type(source) is bytes and 0 < len(source) <= 1024 and effort in EFFORTS, "authored discovery boundary")
    max_candidates, work_cap = effort
    result = []
    for pos in range(len(source)):
        limit = len(source) - pos
        best_distance = best_length = candidates = compared = 0
        if limit >= 4:
            for candidate in range(pos - 1, -1, -1):
                if best_length >= limit or candidates >= max_candidates or compared >= work_cap:
                    break
                if source[candidate : candidate + 4] != source[pos : pos + 4]:
                    continue
                candidates += 1
                if best_length >= 4:
                    compared += 1
                    if source[candidate + best_length] != source[pos + best_length]:
                        continue
                length = 4
                widths = (8, 4, 1) if max_candidates == 1 else (4, 1)
                mismatch = False
                for width in widths:
                    while limit - length >= width and work_cap - compared >= width:
                        compared += width
                        differences = [
                            i for i in range(width) if source[pos + length + i] != source[candidate + length + i]
                        ]
                        if differences:
                            length += differences[0]
                            mismatch = True
                            break
                        length += width
                    if mismatch:
                        break
                if length > best_length:
                    best_length = length
                    best_distance = pos - candidate
        result.append((best_distance, best_length, candidates, compared))
    return result


def crc32c(value):
    state = 0xFFFFFFFF
    for byte in value:
        state ^= byte
        for _ in range(8):
            state = (state >> 1) ^ (0x82F63B78 if state & 1 else 0)
    return state ^ 0xFFFFFFFF


def frame(wire, source, expected_plan, cutoff):
    """Independent complete private self-phrase body and cold byte oracle."""
    need(type(wire) is bytes and FIXED <= len(wire) < len(source) <= 65536, "strict complete body extent")
    need(wire[:8] == MAGIC and crc32c(wire[:-4]) == int.from_bytes(wire[-4:], "little"), "private marker and CRC32C")
    n, count, source_crc, reserved = struct.unpack_from("<IIII", wire, 8)
    need(n == len(source) and count == len(expected_plan) and count <= n // 4 and reserved == 0, "fixed header")
    need(source_crc == crc32c(source) and cutoff in CUTOFFS, "source CRC/profile cutoff")
    descriptors = []
    cursor = 72
    for role in range(4):
        logical, stored, mode, profile, zero = struct.unpack_from("<IIBHB", wire, 24 + 12 * role)
        need(zero == 0 and logical <= 65536 and stored <= len(wire) - 4 - cursor, "descriptor extent")
        need(
            (mode == 0 and stored == logical and profile == 65535)
            or (mode == 1 and 0 < stored < logical and profile < cutoff),
            "canonical lane descriptor",
        )
        descriptors.append((logical, mode, profile, wire[cursor : cursor + stored]))
        cursor += stored
    need(cursor == len(wire) - 4, "exact lane body coverage")
    sizes = [r[0] for r in descriptors]
    need(
        count + 1 <= sizes[0] <= 3 * (count + 1)
        and sizes[1] == sizes[2] == 2 * count
        and sizes[3] <= n - 4 * count
        and sum(sizes) <= n + 3 * count + 3,
        "bounded raw lane lengths",
    )
    rows = tuple(body if mode == 0 else entropy(body, logical, profile) for logical, mode, profile, body in descriptors)
    need(tuple(map(len, rows)) == tuple(sizes), "exact raw lane reconstruction")
    need(rows == raw_lanes(source, expected_plan), "exact independent canonical lane bytes")
    need(decode_raw_lanes(n, count, rows) == source, "complete independent cold source")
    return sum(sizes), sum(mode == 1 for _, mode, _, _ in descriptors)


def number(text, maximum):
    need(text.isascii() and len(text) <= 10 and text.isdigit(), "canonical integer")
    value = int(text)
    need(str(value) == text and value <= maximum, "bounded canonical integer")
    return value


def tuples(text, width, maximum):
    if text == "-":
        return ()
    result = tuple(tuple(number(x, maximum) for x in part.split(":")) for part in text.split(","))
    need(all(len(row) == width for row in result), "exact row tuple geometry")
    return result


def unhex(text):
    if text == "-":
        return b""
    need(
        len(text) <= 2 * 65536 and len(text) % 2 == 0 and all(c in "0123456789abcdef" for c in text),
        "canonical bounded hex",
    )
    return bytes.fromhex(text)


def periodic(n, period):
    return bytes(65 + i % period for i in range(n))


def held_packet(path):
    need(path.is_absolute() and path.resolve(strict=True) == path, "exact held receipt path")
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)
    with os.fdopen(fd, "rb") as stream:
        first = os.fstat(stream.fileno())
        need(
            stat.S_ISREG(first.st_mode) and first.st_nlink == 1 and 0 < first.st_size <= PACKET_MAX,
            "bounded exact receipt extent",
        )
        data = stream.read(first.st_size + 1)
        last = os.fstat(stream.fileno())

    def stamp(f):
        return (f.st_dev, f.st_ino, f.st_size, f.st_mtime_ns, f.st_ctime_ns, f.st_mode)

    need(stamp(first) == stamp(last) == stamp(path.lstat()) and len(data) == first.st_size, "stable receipt")
    return data


def receipt(data):
    need(type(data) is bytes and 0 < len(data) <= PACKET_MAX and data.endswith(b"\n"), "complete packet extent")
    lines = data.decode("ascii").splitlines()
    need(len(lines) == 8190 + 10 + 4 + 1, "fixed complete authored packet roster")
    it = iter(lines)
    examined = compared = restored = 0
    for n in range(1, 13):
        for mask in range(1 << n):
            fields = next(it).split(" ")
            need(len(fields) == 12 and fields[0] == "T", "tiny graph receipt")
            need(number(fields[1], 12) == n and number(fields[2], 4095) == mask, "exact tiny ordering")
            this_candidates, this_compared, price = (number(fields[i], 1000000) for i in (3, 4, 5))
            graph = tuples(fields[6], 4, 65535)
            plan = tuples(fields[7], 3, 65535)
            source = bytes(66 if (mask >> i) & 1 else 65 for i in range(n))
            expected = discover_oracle(source, EFFORTS[-1])
            need(
                tuple(expected) == graph
                and sum(row[2] for row in expected) == this_candidates
                and sum(row[3] for row in expected) == this_compared,
                "every match and charge",
            )
            best_price, best_plan = exhaustive(source, [(row[0], row[1]) for row in expected])
            need(price == best_price and plan == best_plan, "exhaustive exact minimum raw four-lane price")
            lanes = tuple(unhex(text) for text in fields[8:])
            need(lanes == raw_lanes(source, plan) and sum(map(len, lanes)) == price, "exact raw lanes")
            need(decode_raw_lanes(n, len(plan), lanes) == source, "independent tiny lane restore")
            examined += this_candidates
            compared += this_compared
            restored += n
    budget_source = periodic(1024, 1)
    for i, effort in enumerate(EFFORTS):
        fields = next(it).split(" ")
        need(len(fields) == 8 and fields[0] == "G" and number(fields[1], 9) == i, "effort roster")
        nums = [number(text, 1000000000) for text in fields[2:]]
        graph = discover_oracle(budget_source, effort)
        need(
            nums == [sum(row[2] for row in graph), sum(row[3] for row in graph), *graph[1]],
            "exact fixed effort work witness",
        )
    expected = (
        ("raw", periodic(256, 1), ((1, 1, 255),), 1),
        ("max", periodic(65536, 1), ((1, 1, 65535),), 1),
        ("period", periodic(4096, 3), ((3, 3, 4093),), 1),
        ("entropy", periodic(4096, 1), tuple((i, 1, 15) for i in range(1, 4096, 16)), 30),
    )
    complete = encoded = 0
    for label, source, plan, cutoff in expected:
        fields = next(it).split(" ")
        need(len(fields) == 9 and fields[0] == "F" and fields[1] == label, "fixed complete frame roster")
        n, count, price, attempt, size, mode_count = (number(text, 65536) for text in fields[2:8])
        wire = unhex(fields[8])
        need(
            n == len(source) and count == len(plan) and attempt == cutoff and size == len(wire),
            "exact frame metadata",
        )
        neutral_price, neutral_encoded = frame(wire, source, plan, cutoff)
        need(
            price == neutral_price and mode_count == neutral_encoded and (label != "entropy" or mode_count > 0),
            "complete frame independent cold price and encoded role",
        )
        complete += len(wire)
        encoded += mode_count
        restored += n
    need(
        next(it) == "FLITZ_PRIVATE_SELF_PHRASE_TINY_R1 patterns=8190 effort_graphs=10 boundaries=6 "
        "frames=4 tie=2 refusals=35 exact=YES writer=NO native_gpu=NO",
        "complete authored test marker",
    )
    need(next(it, None) is None, "exact packet termination")
    print(
        f"FLITZ_PRIVATE_SELF_PHRASE_NEUTRAL_R1 tiny=8190 graph_candidates={examined} graph_comparisons={compared} "
        f"effort_graphs=10 full_frames=4 complete_body_bytes={complete} entropy_lanes={encoded} "
        f"restored_bytes={restored} "
        f"packet_bytes={len(data)} sha256={hashlib.sha256(data).hexdigest()} exact=YES writer=NO native_gpu=NO"
    )


def pure():
    for n in (0, 127, 128, 16383, 16384, 65536):
        encoded = vint(n)
        need(next_vint(encoded, 0) == (n, len(encoded)), "literal run exact pure")
    refusals = 0
    for raw in (b"\x80\x00", b"\x81", b"\x80\x80\x80", b"\x81\x80\x04"):
        try:
            next_vint(raw, 0)
        except ValueError:
            refusals += 1
        else:
            raise AssertionError("missing canonical varint refusal")
    source = periodic(65536, 1)
    plan = ((65532, 65532, 4),)
    lanes = raw_lanes(source, plan)
    need(lanes[1] == b"\xfb\xff" and decode_raw_lanes(65536, 1, lanes) == source, "maximum realizable distance")
    need(refusals == 4, "fixed independent pure controls")
    print("FLITZ_PRIVATE_SELF_PHRASE_NEUTRAL_PURE_R1 varints=6 refusals=4 maximum_distance=65532 exact=YES")


def main():
    need(len(sys.argv) in (2, 3), "fixed neutral mode")
    if len(sys.argv) == 2:
        need(sys.argv[1] == "pure", "fixed pure mode")
        pure()
    else:
        need(sys.argv[1] == "packet", "fixed retained packet mode")
        receipt(held_packet(Path(sys.argv[2])))


if __name__ == "__main__":
    main()
