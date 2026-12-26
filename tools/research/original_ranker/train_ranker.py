"""Private original tiny ranker R1, synthetic train/validation only.

No external packages, no input lineage shared with held-out generator families.
Training is offline float; the emitted model is integer-only for inference.
"""

from __future__ import annotations

import csv
import hashlib
import io
import json
import os
import random
import stat
import sys
from dataclasses import dataclass
from pathlib import Path

F, H, C = 12, 8, 18
EPOCHS = 180
SEED = 0x71A2C903
LR = 0.04
L2 = 0.00015
MAX_CORPUS = 1 << 20
MAX_ROWS = 192
MAX_FIELD = 64


@dataclass(frozen=True)
class Row:
    family: int
    member: int
    n: int
    x: tuple[int, ...]
    costs: tuple[int, ...]
    winner: int


def require(condition: bool, label: str) -> None:
    if not condition:
        raise ValueError(label)


def read_held(path: Path) -> bytes:
    probe = os.lstat(path)
    require(stat.S_ISREG(probe.st_mode), "ordinary corpus path")
    require(0 < probe.st_size <= MAX_CORPUS, "corpus path extent")
    flags = os.O_RDONLY | getattr(os, "O_NOFOLLOW", 0) | getattr(os, "O_BINARY", 0)
    flags |= getattr(os, "O_NONBLOCK", 0)
    fd = os.open(path, flags)
    try:
        before = os.fstat(fd)
        require(stat.S_ISREG(before.st_mode), "ordinary corpus file")
        require(0 < before.st_size <= MAX_CORPUS, "corpus extent")
        fields = ("st_dev", "st_ino", "st_size", "st_mtime_ns")
        require(
            all(getattr(probe, field) == getattr(before, field) for field in fields),
            "corpus path/open identity drift",
        )
        data = bytearray()
        while len(data) <= MAX_CORPUS:
            part = os.read(fd, min(65536, MAX_CORPUS + 1 - len(data)))
            if not part:
                break
            data.extend(part)
        after = os.fstat(fd)
        require(
            all(getattr(before, field) == getattr(after, field) for field in fields),
            "corpus identity/extent drift",
        )
        require(len(data) == before.st_size and len(data) <= MAX_CORPUS, "corpus exact read")
        return bytes(data)
    finally:
        os.close(fd)


def uint(token: str) -> int:
    require(
        0 < len(token) <= 10 and (len(token) == 1 or token[0] != "0") and all("0" <= digit <= "9" for digit in token),
        "canonical nonnegative integer",
    )
    return int(token)


def load_bytes(data: bytes) -> tuple[list[Row], list[Row]]:
    require(0 < len(data) <= MAX_CORPUS, "bounded corpus")
    text = data.decode("ascii", errors="strict")
    require("\0" not in text, "corpus NUL")
    expected = ["family", "member", "split", "n"]
    expected += [f"f{i}" for i in range(F)] + [f"c{i}" for i in range(C)]
    expected += ["winner"]
    rows = [[], []]
    seen = set()
    csv.field_size_limit(MAX_FIELD)
    with io.StringIO(text, newline="") as stream:
        reader = csv.DictReader(stream, strict=True)
        require(reader.fieldnames == expected, "corpus fields")
        for raw in reader:
            require(len(seen) < MAX_ROWS, "too many corpus rows")
            require(set(raw) == set(expected), "corpus row fields")
            require(all(isinstance(raw[k], str) for k in expected), "missing field")
            family, member, split, n = (uint(raw[k]) for k in expected[:4])
            require(0 <= family < 8 and 0 <= member < 24, "no heldout in fit input")
            require(split == (0 if family < 6 else 1), "family-disjoint split")
            require(n == (512 << (member // 6)), "length schedule")
            require((family, member) not in seen, "duplicate sample")
            seen.add((family, member))
            x = tuple(uint(raw[f"f{i}"]) for i in range(F))
            costs = tuple(uint(raw[f"c{i}"]) for i in range(C))
            winner = uint(raw["winner"])
            require(all(0 <= v <= 256 for v in x), "features")
            require(all(0 < v <= n for v in costs), "candidate costs")
            expected_winner = min(range(C), key=lambda i: (costs[i], i)) if min(costs) < n else C
            require(winner == expected_winner, "oracle order")
            rows[split].append(Row(family, member, n, x, costs, winner))
    require(seen == {(a, b) for a in range(8) for b in range(24)}, "complete split")
    require((len(rows[0]), len(rows[1])) == (144, 48), "split count")
    return rows[0], rows[1]


def load(path: Path) -> tuple[list[Row], list[Row]]:
    return load_bytes(read_held(path))


def corpus_controls(path: Path) -> None:
    data = read_held(path)
    train_rows, validation_rows = load_bytes(data)
    require((len(train_rows), len(validation_rows)) == (144, 48), "valid control")
    lines = data.splitlines(keepends=True)
    require(len(lines) == 193, "control roster")
    fields = lines[1].rstrip(b"\n").split(b",")
    require(len(fields) == 4 + F + C + 1, "control fields")

    def changed(index, value):
        row = fields.copy()
        row[index] = value
        return lines[0] + b",".join(row) + b"\n" + b"".join(lines[2:])

    bad = [
        b"",
        b"0" * (MAX_CORPUS + 1),
        b"\xff" + data,
        b"\0" + data,
        data[1:],
        data.rsplit(b"\n", 2)[0] + b"\n",
        changed(0, b"8"),
        changed(1, b"00"),
        changed(2, b"1"),
        changed(4, b"9" * 65),
        changed(4, b"-1"),
        changed(4, b"257"),
        changed(4 + F, b"0"),
        lines[0] + lines[1] + lines[1] + b"".join(lines[2:]),
        data + lines[1],
    ]
    for candidate in bad:
        try:
            load_bytes(candidate)
        except (ValueError, UnicodeError, csv.Error):
            continue
        raise AssertionError("malformed corpus accepted")
    print(f"RANKER_CORPUS_CONTROLS valid=1 rejected={len(bad)} heldout_fit=NO")


def clip(x: float) -> float:
    return max(-8.0, min(8.0, x))


def forward(row, w1, b1, w2, b2):
    x = [v / 256.0 for v in row.x]
    h = [max(0.0, b1[j] + sum(w1[j][i] * x[i] for i in range(F))) for j in range(H)]
    y = [b2[j] + sum(w2[j][i] * h[i] for i in range(H)) for j in range(C)]
    return x, h, y


def quantize(w1, b1, w2, b2):
    def weight(v):
        return max(-32767, min(32767, round(v * 256)))

    def bias(v):
        return max(-200_000_000, min(200_000_000, round(v * 65_536)))

    return (
        [[weight(v) for v in row] for row in w1],
        [bias(v) for v in b1],
        [[weight(v) for v in row] for row in w2],
        [bias(v) for v in b2],
    )


def integer_scores(x, model):
    a, ab, b, bb = model
    hidden = []
    for j in range(H):
        raw = ab[j] + sum(a[j][i] * x[i] for i in range(F))
        hidden.append(0 if raw <= 0 else min((raw + 128) // 256, 2048))
    return [bb[j] + sum(b[j][i] * hidden[i] for i in range(H)) for j in range(C)]


def metrics(rows, model):
    rank_sum = 0
    ranked = 0
    squared = 0
    for row in rows:
        scores = integer_scores(row.x, model)
        if row.winner != C:
            order = sorted(range(C), key=lambda i: (scores[i], i))
            rank_sum += order.index(row.winner) + 1
            ranked += 1
        for i in range(C):
            # Integer metric on exact normalized target scale.
            target = (row.costs[i] * 65_536 + row.n // 2) // row.n
            z = scores[i] - target
            squared += z * z
    require(ranked > 0, "validation has no compressed case")
    return (rank_sum, squared), ranked


def train(train_rows, val_rows):
    rng = random.Random(SEED)
    w1 = [[rng.uniform(-0.15, 0.15) for _ in range(F)] for _ in range(H)]
    b1 = [0.35] * H
    w2 = [[rng.uniform(-0.08, 0.08) for _ in range(H)] for _ in range(C)]
    b2 = [sum(r.costs[i] / r.n for r in train_rows) / len(train_rows) for i in range(C)]
    baseline = [[0] * F for _ in range(H)], [0] * H, [[0] * H for _ in range(C)], [0] * C
    baseline_key, ranked = metrics(val_rows, baseline)
    best = None
    best_key = None
    order = list(range(len(train_rows)))
    for epoch in range(1, EPOCHS + 1):
        rng.shuffle(order)
        for index in order:
            row = train_rows[index]
            x, h, pred = forward(row, w1, b1, w2, b2)
            grad = [(2.0 / C) * (pred[j] - row.costs[j] / row.n) for j in range(C)]
            hidden_grad = [sum(grad[j] * w2[j][k] for j in range(C)) if h[k] > 0 else 0.0 for k in range(H)]
            for j in range(C):
                b2[j] = clip(b2[j] - LR * grad[j])
                for k in range(H):
                    w2[j][k] = clip(w2[j][k] - LR * (grad[j] * h[k] + L2 * w2[j][k]))
            for k in range(H):
                b1[k] = clip(b1[k] - LR * hidden_grad[k])
                for i in range(F):
                    w1[k][i] = clip(w1[k][i] - LR * (hidden_grad[k] * x[i] + L2 * w1[k][i]))
        model = quantize(w1, b1, w2, b2)
        key, same_ranked = metrics(val_rows, model)
        require(same_ranked == ranked, "validation cohort drift")
        if best_key is None or key < best_key:
            best_key = key
            best = (epoch, model)
    require(best is not None, "no trained model")
    return best, best_key, baseline_key, ranked


def main():
    require(len(sys.argv) == 3, "usage corpus model-out or --check-corpus corpus")
    if sys.argv[1] == "--check-corpus":
        corpus_controls(Path(sys.argv[2]))
        return
    source = Path(sys.argv[1])
    target = Path(sys.argv[2])
    require(not target.exists(), "model target already exists")
    train_rows, val_rows = load(source)
    (epoch, model), best_key, baseline_key, ranked = train(train_rows, val_rows)
    a, ab, b, bb = model
    weights = [v for row in a for v in row] + ab + [v for row in b for v in row] + bb
    require(len(weights) == 266, "model scalar count")
    body = ("FLITZ_RANKER_R1 12 8 18\n" + " ".join(map(str, weights)) + "\n").encode("ascii")
    with target.open("xb") as stream:
        stream.write(body)
    print(
        json.dumps(
            {
                "synthetic_only": True,
                "train": len(train_rows),
                "validation": len(val_rows),
                "test_seen": 0,
                "seed": SEED,
                "epochs": EPOCHS,
                "selected_epoch": epoch,
                "parameter_count": len(weights),
                "integer_model_sha256": hashlib.sha256(body).hexdigest(),
                "integer_model_text_bytes": len(body),
                "validation_ranked": ranked,
                "validation_baseline_rank_sum": baseline_key[0],
                "validation_model_rank_sum": best_key[0],
                "validation_baseline_squared_q16": baseline_key[1],
                "validation_model_squared_q16": best_key[1],
            },
            sort_keys=True,
        )
    )


if __name__ == "__main__":
    main()
