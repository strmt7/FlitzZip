"""Finite invented controls only; no compiler, checkout, profile, or mapped-product claim."""

import struct
import unittest
from pathlib import Path
from unittest import mock

import flitz_disabled_native_direct_qualification as q


def elf(exe=False, sections=True):
    nms = (
        [b"", b".shstrtab", b"__llvm_covmap", b"__llvm_prf_cnts"]
        if sections
        else [b"", b".shstrtab", b".unrelated", b"__llvm_prf_cnts"]
    )
    if exe:
        nms.append(b".note.gnu.build-id")
    strs = b"\0".join(nms) + b"\0"
    shnum = len(nms)
    phoff = 64 if exe else 0
    phnum = 1 if exe else 0
    shoff = 128 if exe else 64
    st = shoff + shnum * 64
    cov = st + len(strs)
    cnt = cov + 8
    note = cnt + 8
    size = note + (36 if exe else 0)
    body = bytearray(size)
    struct.pack_into(
        "<16sHHIQQQIHHHHHH",
        body,
        0,
        b"\x7fELF\x02\x01\x01" + b"\0" * 9,
        3 if exe else 1,
        62,
        1,
        0x401000 if exe else 0,
        phoff,
        shoff,
        0,
        64,
        56 if exe else 0,
        phnum,
        64,
        shnum,
        1,
    )
    if exe:
        struct.pack_into("<IIQQQQQQ", body, phoff, 1, 5, 0, 0x401000, 0, size, size, 4096)
    offsets = (st, cov, cnt, note)
    sizes = (len(strs), 8, 8, 36)
    types = (3, 1, 1, 7)
    for i, name in enumerate(nms[1:], 1):
        struct.pack_into(
            "<IIQQQQIIQQ",
            body,
            shoff + i * 64,
            strs.index(name),
            types[i - 1],
            0,
            0,
            offsets[i - 1],
            sizes[i - 1],
            0,
            0,
            1,
            0,
        )
    body[st:cov] = strs
    body[cov:cnt] = b"invented"
    body[cnt:note] = b"counts!!"
    if exe:
        body[note:] = struct.pack("<III", 4, 20, 3) + b"GNU\0" + b"\x42" * 20
    return bytes(body)


def summary(n, covered):
    return {
        k: {
            "count": n,
            "covered": covered,
            "percent": 100 * covered / n if n else 0,
            **({"notcovered": n - covered} if k in ("branches", "regions", "mcdc") else {}),
        }
        for k in q.METRICS
    }


def doc(a=0, b=0):
    return {
        "type": "llvm.coverage.json.export",
        "version": "3.1.0",
        "data": [
            {
                "files": [
                    {"filename": "/invented/a.cpp", "summary": summary(3, a)},
                    {"filename": "/invented/b.hpp", "summary": summary(2, b)},
                ],
                "totals": summary(5, a + b),
            }
        ],
    }


ALIASES = {"/invented/a.cpp": "a.cpp", "/invented/b.hpp": "b.hpp"}


def prof(id="42" * 20):
    return (
        "Instrumentation level: Front-end\n"
        + "".join(k + ": 3\n" for k in q.PROFILE_LABELS)
        + "Binary IDs: \n"
        + id
        + "\n"
    ).encode()


def fresh_wire():
    rows = []
    selected = 0
    for i, n in enumerate(q.FRESH_SIZES):
        z = n + 64
        mode = attempts = phrases = 0
        offers = 1
        prices = [z, 0, 0, 0, 0, 0]
        if i == 11:
            mode = 1
            attempts = 6
            offers = 3
            phrases = 10
            z = 1000
            prices[1] = z
        selected += z
        rows.append(
            f"BLOCK_CODEC_FRESH ordinal={i} logical={n} written={z} mode={mode} attempts={attempts} "
            f"offers={offers} phrases={phrases} graph=0/0/0 rank=0/0 prices="
            + "".join(f"{v}," for v in prices)
            + " sha="
            + "a" * 64
        )
    for mode, n, b in q.PRIOR_GEOMETRY:
        rows.append(f"BLOCK_CODEC_PRIOR mode={mode} logical={n} body={b} wire_sha=" + "b" * 64)
    rows.append(
        f"BLOCK_CODEC_V1_DIRECTED_PASS fresh=12 logical=283327 raw=284095 selected={selected} "
        "raw_selected=11 compressed=1 attempts=2 offers=1 prior=6 full=19 slices=37 refusals=12 checks=99 "
        "named_encode=21141308 named_decode=10131260 modes=11,1,0,0,0,0, repeat=YES cold=YES"
    )
    return ("\n".join(rows) + "\n").encode()


FAST = (
    b"FLITZ_FAST_NOMATCH_V1_PASS fixtures=16 checks=99 raw=1000 exact_selected=900 no_match=2 matched=1 "
    b"small=13 late=1 full=32 slices=62 refused=7 wire_work=IDENTICAL corpus=NO device=NO timing=NO\n"
)


class FakeRecord:
    def __init__(self, line_counts, summaries):
        self.raw_records = [{}]
        self.lines = line_counts
        self.summaries = summaries
        self.branches = {(3, 0, 0): 0, (3, 0, 1): 0}
        self.functions = {"f": 3}
        self.calls = {"f": 0}

    def geometry(self):
        return (set(self.lines), set(self.branches), self.functions, self.summaries.get("FNF"))


class Controls(unittest.TestCase):
    def test_01_object(self):
        self.assertEqual(
            q.elf_identity(elf(), False),
            {
                "elf_kind": 1,
                "machine": 62,
                "coverage_sections": {"__llvm_covmap": 8, "__llvm_prf_cnts": 8},
                "gnu_build_id": None,
            },
        )

    def test_02_executable(self):
        self.assertEqual(q.elf_identity(elf(True), True)["gnu_build_id"], "42" * 20)

    def test_03_elf_refusals(self):
        for raw, exe in [
            (elf(), True),
            (elf(True), False),
            (elf(sections=False), False),
            (elf()[:-1], False),
            (elf(True)[:-1], True),
        ]:
            with self.subTest(exe=exe), self.assertRaises(ValueError):
                q.elf_identity(raw, exe)
        body = bytearray(elf(True))  # entry is in memory but no longer backed by the file extent
        struct.pack_into("<Q", body, 24, 0x401000 + len(body))
        struct.pack_into("<Q", body, 64 + 40, len(body) + 1)
        with self.assertRaises(ValueError):
            q.elf_identity(bytes(body), True)
        for off, val in ((18, 63), (58, 63), (60, 0)):
            body = bytearray(elf())
            struct.pack_into("<H", body, off, val)
            with self.assertRaises(ValueError):
                q.elf_identity(bytes(body), False)

    def test_04_profile_id(self):
        self.assertEqual(q.profile_id(prof()), "42" * 20)
        for raw in (
            prof("0" * 40),
            prof() + b"x\n",
            prof().replace(b"Front-end", b"IR"),
            prof().replace(b"Total count: 3", b"Total count: 03"),
        ):
            with self.assertRaises(ValueError):
                q.profile_id(raw)

        # Two exact target identities cannot silently inherit another target's profile.
        names = {"profdata": "/invented/profdata"}
        root, env = Path("/invented/root"), {"PATH": "/invented"}
        td1, td2 = Path("/invented/target1"), Path("/invented/target2")
        p1, p2 = td1 / "a.profraw", td2 / "b.profraw"
        with mock.patch.object(
            q,
            "run",
            side_effect=[(prof(), b"", "receipt1"), (prof("43" * 20), b"", "receipt2"), (prof(), b"", "wrong")],
        ) as runner:
            self.assertEqual(q.observe_profile_identity(names, root, env, td1, p1, "raw1", "42" * 20), "receipt1")
            self.assertEqual(q.observe_profile_identity(names, root, env, td2, p2, "raw2", "43" * 20), "receipt2")
            with self.assertRaises(ValueError):
                q.observe_profile_identity(names, root, env, td2, p2, "wrong", "43" * 20)
        self.assertEqual(
            runner.call_args_list[0].args,
            ([names["profdata"], "show", "--binary-ids", str(p1)], root, env, td1, "raw1", 120, 65536),
        )
        self.assertEqual(
            runner.call_args_list[1].args,
            ([names["profdata"], "show", "--binary-ids", str(p2)], root, env, td2, "raw2", 120, 65536),
        )

    def test_05_summary_pair(self):
        a = q.native_summary(doc(), ALIASES, True)
        b = q.native_summary(doc(2, 1), ALIASES, False)
        x, y = q.pair_native(a, b)
        self.assertEqual(x["a.cpp"]["lines"], [3, 0])
        self.assertEqual(y["b.hpp"]["lines"], [2, 1])

        # Empty and measured summaries are dispatched to the explicit target/executable.
        names = {"cov": "/invented/cov"}
        root, env = Path("/invented"), {"PATH": "/invented"}
        td1, td2 = root / "target1", root / "target2"
        exe1, exe2 = td1 / "test", td2 / "test"
        decoder = mock.Mock()
        decoder.decode.side_effect = [doc(), doc(2, 1), doc()]
        wrong_aliases = {"/invented/foreign.cpp": "foreign.cpp", "/invented/b.hpp": "b.hpp"}
        with mock.patch.object(
            q, "run", side_effect=[(b"first", b"", "receipt1"), (b"second", b"", "receipt2"), (b"wrong", b"", "wrong")]
        ) as runner:
            self.assertEqual(
                q.observe_native_summary(
                    names, root, env, td1, exe1, ALIASES, decoder, "empty-native", ["-empty-profile"]
                ),
                (a, "receipt1"),
            )
            self.assertEqual(
                q.observe_native_summary(
                    names,
                    root,
                    env,
                    td2,
                    exe2,
                    ALIASES,
                    decoder,
                    "measured-native",
                    ["-instr-profile=second", "-check-binary-ids"],
                ),
                (b, "receipt2"),
            )
            with self.assertRaises(ValueError):
                q.observe_native_summary(
                    names, root, env, td2, exe2, wrong_aliases, decoder, "empty-native", ["-empty-profile"]
                )
        for call, executable, target_dir, profile in zip(
            runner.call_args_list[:2],
            (exe1, exe2),
            (td1, td2),
            ("-empty-profile", "-instr-profile=second"),
            strict=True,
        ):
            self.assertEqual(call.args[0][-1], str(executable))
            self.assertIn(profile, call.args[0])
            self.assertEqual(call.args[1:4], (root, env, target_dir))

    def test_06_summary_wrong_metrics(self):
        for change in (
            lambda d: d["data"][0]["totals"]["lines"].update(count=6),
            lambda d: d["data"][0]["files"][0]["summary"]["regions"].update(notcovered=2),
            lambda d: d["data"][0]["files"][0]["summary"]["lines"].update(count=True),
            lambda d: d["data"][0]["files"][0]["summary"]["lines"].update(percent=float("nan")),
        ):
            d = doc()
            change(d)
            with self.assertRaises(ValueError):
                q.native_summary(d, ALIASES, True)

    def test_07_summary_roster(self):
        for name in ("/other/a.cpp", "/invented/b.hpp"):
            d = doc()
            d["data"][0]["files"][0]["filename"] = name
            with self.assertRaises(ValueError):
                q.native_summary(d, ALIASES, True)
        d = doc()
        d["data"][0]["files"].reverse()
        with self.assertRaises(ValueError):
            q.native_summary(d, ALIASES, True)

    def test_08_pair_denominator_and_zero(self):
        with self.assertRaises(ValueError):
            q.native_summary(doc(1, 0), ALIASES, True)
        a = q.native_summary(doc(), ALIASES, True)
        b = q.native_summary(doc(1, 0), ALIASES, False)
        b[0]["a.cpp"]["lines"][0] += 1
        with self.assertRaises(ValueError):
            q.pair_native(a, b)

    def test_09_lcov_real_detail_separate(self):
        a = FakeRecord({3: 0, 4: 0}, {"LF": 3, "LH": 0, "BRF": 8, "BRH": 0, "FNF": 1})
        b = FakeRecord({3: 1, 4: 0}, {"LF": 3, "LH": 2, "BRF": 8, "BRH": 4, "FNF": 1})
        b.branches = {(3, 0, 0): 1, (3, 0, 1): 0}
        b.calls = {"f": 1}
        base = {"lines": [3, 0], "branches": [8, 0]}
        measured = {"lines": [3, 2], "branches": [8, 4]}
        self.assertEqual(q.pair_lcov(a, b, base, measured), ({3, 4}, {3}))
        b.raw_records.append({})
        with self.assertRaises(ValueError):
            q.pair_lcov(a, b, base, measured)
        b.raw_records.pop()
        b.branches = {(4, 0, 0): 1, (4, 0, 1): 0}
        with self.assertRaises(ValueError):
            q.pair_lcov(a, b, base, measured)
        b.branches = {(3, 0, 0): 1, (3, 0, 1): 0}
        b.functions = {"f": 4}
        with self.assertRaises(ValueError):
            q.pair_lcov(a, b, base, measured)
        b.functions = {"f": 3}
        b.calls = {"other": 1}
        with self.assertRaises(ValueError):
            q.pair_lcov(a, b, base, measured)

        # Different source rosters and executables cannot reuse the previous target's LCOV.
        names = {"cov": "/invented/cov"}
        root, env = Path("/invented"), {"PATH": "/invented"}
        td1, td2 = root / "target1", root / "target2"
        exe1, exe2 = td1 / "test", td2 / "test"
        inventory = {"a.cpp": {"path": "a.cpp"}, "b.hpp": {"path": "b.hpp"}}
        validator = mock.Mock()
        validator.parse_lcov.side_effect = [({"a.cpp": a}, 1), ({"b.hpp": b}, 1), ({"a.cpp": a}, 1)]
        raw1, raw2 = b"SF:/invented/a.cpp\nend_of_record\n", b"SF:/invented/b.hpp\nend_of_record\n"
        with mock.patch.object(
            q, "run", side_effect=[(raw1, b"", "receipt1"), (raw2, b"", "receipt2"), (raw2, b"", "wrong")]
        ) as runner:
            self.assertEqual(
                q.observe_lcov(
                    names, root, env, td1, exe1, ["a.cpp"], inventory, validator, "empty-lcov", ["-empty-profile"]
                ),
                (b"SF:a.cpp\nend_of_record\n", {"a.cpp": a}, "receipt1"),
            )
            self.assertEqual(
                q.observe_lcov(
                    names,
                    root,
                    env,
                    td2,
                    exe2,
                    ["b.hpp"],
                    inventory,
                    validator,
                    "measured-lcov",
                    ["-instr-profile=second", "-check-binary-ids"],
                ),
                (b"SF:b.hpp\nend_of_record\n", {"b.hpp": b}, "receipt2"),
            )
            with self.assertRaises(ValueError):
                q.observe_lcov(
                    names, root, env, td2, exe2, ["b.hpp"], inventory, validator, "empty-lcov", ["-empty-profile"]
                )
        for call, executable, target_dir, source in zip(
            runner.call_args_list[:2], (exe1, exe2), (td1, td2), ("a.cpp", "b.hpp"), strict=True
        ):
            self.assertEqual(call.args[0][-3:], [str(executable), "-sources", str(root / source)])
            self.assertEqual(call.args[1:4], (root, env, target_dir))
        for call, source, empty_source in zip(
            validator.parse_lcov.call_args_list[:2], ("a.cpp", "b.hpp"), (True, False), strict=True
        ):
            self.assertEqual(
                call.args[1],
                {"compiled_sources": [source], "source_files": [inventory[source]], "compiler": {"id": "clang"}},
            )
            self.assertIs(call.args[2], empty_source)

    def test_10_raw_markers(self):
        for name, data in q.RAW_MARKERS.items():
            args = ["--neutral"] if name == "clean-raw-v3-cross" else []
            self.assertEqual(q.case_marker(name, args, data, b"")["finite_marker"], name)
            with self.assertRaises(ValueError):
                q.case_marker(name, args, data + b"extra\n", b"")
            with self.assertRaises(ValueError):
                q.case_marker(name, args, data, b"err")
            with self.assertRaises(ValueError):
                q.case_marker(name, ["--wrong"], data, b"")

    def test_11_common_fresh(self):
        self.assertEqual(q.case_marker("common-v1-correctness", [], fresh_wire(), b"")["records"], 19)

    def test_12_common_refusals(self):
        wire = fresh_wire()
        for bad in (
            wire.replace(b"ordinal=0 logical=1", b"ordinal=1 logical=1", 1),
            wire.replace(b"attempts=6 offers=3", b"attempts=2 offers=3", 1),
            wire.replace(b"raw_selected=11", b"raw_selected=10", 1),
            wire.replace(b"prices=65585,1000,", b"prices=65585,1001,", 1),
            wire.replace(b"mode=5 logical=16384 body=194", b"mode=5 logical=16384 body=195", 1),
        ):
            self.assertNotEqual(bad, wire)
            with self.assertRaises(ValueError):
                q.case_marker("common-v1-correctness", [], bad, b"")

    def test_13_fast_nomatch(self):
        self.assertEqual(q.case_marker("common-v1-fast-nomatch", [], FAST, b"")["fixtures"], 16)
        for bad in (
            FAST.replace(b"small=13", b"small=12"),
            FAST.replace(b"exact_selected=900", b"exact_selected=1001"),
            FAST.replace(b"late=1", b"late=2"),
        ):
            with self.assertRaises(ValueError):
                q.case_marker("common-v1-fast-nomatch", [], bad, b"")

    def test_14_unbound_preio(self):
        parent, changed = q.EXPECTED_PARENT, q.EXPECTED_CHANGED
        # The same control runs against either the private unbound source or
        # a tracked, reviewed bound owner. Both globals must be restored.
        if parent is None or changed is None:
            self.assertIsNone(parent)
            self.assertIsNone(changed)
        else:
            self.assertRegex(parent, r"^[0-9a-f]{40}$")
            self.assertEqual(changed, q.EXPECTED_CHANGED_PATHS)
        with (
            mock.patch.object(q, "EXPECTED_PARENT", None),
            mock.patch.object(q, "EXPECTED_CHANGED", None),
            mock.patch.object(q, "event_identity") as event,
        ):
            with self.assertRaises(ValueError):
                q.main()
            event.assert_not_called()
        self.assertIs(q.EXPECTED_PARENT, parent)
        self.assertIs(q.EXPECTED_CHANGED, changed)

    def test_15_event_exact_initial_push(self):
        env = {
            "GITHUB_ACTIONS": "true",
            "RUNNER_ENVIRONMENT": "github-hosted",
            "GITHUB_REPOSITORY": "strmt7/FlitzZip",
            "GITHUB_REPOSITORY_ID": "1269047288",
            "GITHUB_REPOSITORY_OWNER_ID": "28989754",
            "GITHUB_REF": "refs/heads/main",
            "GITHUB_JOB": "qualify",
            "GITHUB_EVENT_NAME": "push",
            "GITHUB_SHA": "a" * 40,
            "GITHUB_WORKFLOW_SHA": "a" * 40,
            "GITHUB_RUN_ID": "123",
            "GITHUB_RUN_ATTEMPT": "1",
        }
        self.assertEqual(
            q.event_identity(env), ("a" * 40, {"event": "push", "id": "123", "attempt": 1, "job": "qualify"})
        )
        env["FLITZ_QUALIFICATION_EXPECTED_COMMIT"] = "a" * 40
        with self.assertRaises(ValueError):
            q.event_identity(env)

    def test_16_manual_exact_commit_only(self):
        env = {
            "GITHUB_ACTIONS": "true",
            "RUNNER_ENVIRONMENT": "github-hosted",
            "GITHUB_REPOSITORY": "strmt7/FlitzZip",
            "GITHUB_REPOSITORY_ID": "1269047288",
            "GITHUB_REPOSITORY_OWNER_ID": "28989754",
            "GITHUB_REF": "refs/heads/main",
            "GITHUB_JOB": "qualify",
            "GITHUB_EVENT_NAME": "workflow_dispatch",
            "GITHUB_SHA": "a" * 40,
            "GITHUB_WORKFLOW_SHA": "a" * 40,
            "GITHUB_RUN_ID": "123",
            "GITHUB_RUN_ATTEMPT": "1",
            "FLITZ_QUALIFICATION_EXPECTED_COMMIT": "a" * 40,
        }
        self.assertEqual(q.event_identity(env)[1]["event"], "workflow_dispatch")
        for val in ("b" * 40, "main", "", "a" * 39):
            env["FLITZ_QUALIFICATION_EXPECTED_COMMIT"] = val
            with self.assertRaises(ValueError):
                q.event_identity(env)

    def test_17_event_foreign_or_untyped_refused(self):
        env = {
            "GITHUB_ACTIONS": "true",
            "RUNNER_ENVIRONMENT": "github-hosted",
            "GITHUB_REPOSITORY": "strmt7/FlitzZip",
            "GITHUB_REPOSITORY_ID": "1269047288",
            "GITHUB_REPOSITORY_OWNER_ID": "28989754",
            "GITHUB_REF": "refs/heads/main",
            "GITHUB_JOB": "qualify",
            "GITHUB_EVENT_NAME": "push",
            "GITHUB_SHA": "a" * 40,
            "GITHUB_WORKFLOW_SHA": "a" * 40,
            "GITHUB_RUN_ID": "123",
            "GITHUB_RUN_ATTEMPT": "1",
        }
        for key, value in (
            ("GITHUB_REPOSITORY", "another/FlitzZip"),
            ("GITHUB_REF", "refs/heads/other"),
            ("RUNNER_ENVIRONMENT", "self-hosted"),
            ("GITHUB_JOB", "other"),
            ("GITHUB_EVENT_NAME", "pull_request"),
            ("GITHUB_RUN_ID", "001"),
            ("GITHUB_RUN_ATTEMPT", "0"),
            ("GITHUB_RUN_ATTEMPT", "2"),
            ("GITHUB_REPOSITORY_ID", "1"),
            ("GITHUB_REPOSITORY_OWNER_ID", "2"),
            ("GITHUB_WORKFLOW_SHA", "b" * 40),
        ):
            bad = {**env, key: value}
            with self.assertRaises(ValueError):
                q.event_identity(bad)

    def test_18_current_tree_index_body_exact_and_mismatch_before_read(self):
        self.assertEqual(
            q.QUALIFICATION_PATHS,
            [
                ".github/workflows/flitz-zip-native-direct-qualification.yml",
                "tools/ci/flitz_disabled_native_direct_qualification.py",
                "tools/ci/flitz_python_static_roles.json",
                "tools/ci/test_disabled_direct_qualification.py",
            ],
        )
        self.assertEqual(
            q.CONTEXT_ONLY_PATHS,
            [".github/scanner-local-exact-reviews.json", ".github/workflows/security-code-scanning.yml"],
        )
        self.assertEqual(
            q.QUALIFICATION_AUTHORITY_PATHS,
            [
                ".github/scanner-local-exact-reviews.json",
                ".github/workflows/flitz-zip-native-direct-qualification.yml",
                ".github/workflows/security-code-scanning.yml",
                "tools/ci/flitz_disabled_native_direct_qualification.py",
                "tools/ci/flitz_python_static_roles.json",
                "tools/ci/test_disabled_direct_qualification.py",
            ],
        )
        self.assertEqual(
            q.EXPECTED_CHANGED_PATHS,
            [
                ".github/scanner-local-exact-reviews.json",
                ".github/workflows/flitz-zip-native-direct-qualification.yml",
                ".github/workflows/security-code-scanning.yml",
                "tools/ci/flitz_disabled_native_direct_qualification.py",
                "tools/ci/test_disabled_direct_qualification.py",
            ],
        )
        bodies = {path: ("invented " + path).encode() for path in q.QUALIFICATION_AUTHORITY_PATHS}
        strong = {path: q.pin4(bodies[path])[:2] for path in q.QUALIFICATION_PATHS[1:]}
        strong_raw = q.wire(strong)[:-1].decode("ascii")
        workflow_line = ("      FLITZ_QUALIFICATION_STRONG_PINS: '" + strong_raw + "'\n").encode("ascii")
        bodies[q.QUALIFICATION_PATHS[0]] = workflow_line
        pins = {path: q.pin4(body) for path, body in bodies.items()}
        index = b"".join(
            ("100644 " + pins[path][2] + " 0\t" + path).encode() + b"\0" for path in q.QUALIFICATION_AUTHORITY_PATHS
        )
        tree = b"".join(
            ("100644 blob " + pins[path][2] + "\t" + path).encode() + b"\0" for path in q.QUALIFICATION_AUTHORITY_PATHS
        )

        def gitout(*args):
            if args == ("ls-files", "--stage", "-z", "--", *q.QUALIFICATION_AUTHORITY_PATHS):
                return index
            if args == ("ls-tree", "-z", "HEAD", "--", *q.QUALIFICATION_AUTHORITY_PATHS):
                return tree
            raise AssertionError(args)

        root = Path("/invented")
        with mock.patch.object(
            q, "held_bytes", side_effect=lambda path, cap: bodies[path.relative_to(root).as_posix()]
        ) as read:
            self.assertEqual(
                q.current_qualification_sources(gitout, root, strong_raw),
                {
                    "body": {path: pins[path] for path in q.QUALIFICATION_PATHS},
                    "context_native": {path: {"mode": "100644", "git": pins[path][2]} for path in q.CONTEXT_ONLY_PATHS},
                },
            )
            self.assertEqual(read.call_count, 4)
            self.assertEqual(
                [call.args[0].relative_to(root).as_posix() for call in read.call_args_list], q.QUALIFICATION_PATHS
            )
        for bad in (
            tree.replace(pins[q.QUALIFICATION_PATHS[0]][2].encode(), b"0" * 40),
            tree.replace(b"100644 blob", b"100755 blob", 1),
            tree.replace(pins[q.CONTEXT_ONLY_PATHS[0]][2].encode(), b"0" * 40),
        ):
            with mock.patch.object(q, "held_bytes") as read:
                with self.assertRaises(ValueError):
                    q.current_qualification_sources(
                        lambda *args, bad=bad: bad if args[0] == "ls-tree" else gitout(*args), root, strong_raw
                    )
                read.assert_not_called()
        for bad in (
            "{}",
            strong_raw + " ",
            strong_raw.replace(strong[q.QUALIFICATION_PATHS[1]][1], "g" * 64),
            q.wire({**strong, "foreign.py": [1, "0" * 64]})[:-1].decode("ascii"),
            q.wire({**strong, q.QUALIFICATION_PATHS[1]: [True, "0" * 64]})[:-1].decode("ascii"),
            strong_raw[:-1] + ',"' + q.QUALIFICATION_PATHS[1] + '":[1,"' + "0" * 64 + '"]}',
        ):
            with mock.patch.object(q, "held_bytes") as read:
                with self.assertRaises(ValueError):
                    q.current_qualification_sources(gitout, root, bad)
                read.assert_not_called()
        changed = {**strong, q.QUALIFICATION_PATHS[1]: [strong[q.QUALIFICATION_PATHS[1]][0], "0" * 64]}
        changed_raw = q.wire(changed)[:-1].decode("ascii")
        with mock.patch.object(
            q, "held_bytes", side_effect=lambda path, cap: bodies[path.relative_to(root).as_posix()]
        ) as read:
            # Canonical but different ambient authority cannot replace the
            # exact workflow literal; only workflow body can be observed first.
            with self.assertRaises(ValueError):
                q.current_qualification_sources(gitout, root, changed_raw)
            self.assertEqual(read.call_count, 1)
        victim = q.QUALIFICATION_PATHS[1]
        wrong_body = b"X" + bodies[victim][1:]
        native_only = q.pin4(wrong_body)
        native_only[2] = pins[victim][2]
        real_pin = q.pin4

        def changed_body(path, cap):
            return wrong_body if path == root / victim else bodies[path.relative_to(root).as_posix()]

        # Model native-address equality despite changed strong bytes without
        # constructing or claiming an actual Git collision.
        with (
            mock.patch.object(q, "held_bytes", side_effect=changed_body) as read,
            mock.patch.object(
                q, "pin4", side_effect=lambda body: native_only if body == wrong_body else real_pin(body)
            ),
        ):
            with self.assertRaises(ValueError):
                q.current_qualification_sources(gitout, root, strong_raw)
            self.assertEqual(read.call_count, 2)
