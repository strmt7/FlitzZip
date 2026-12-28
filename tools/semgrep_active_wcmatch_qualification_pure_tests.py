"""Authored bounded synthetic controls only; no supplier wheel or scanner."""

import base64
import csv
import hashlib
import io
import unittest
import zipfile

import semgrep_active_wcmatch_qualification as q

OLD = "semgrep-1.185.0+flitzzip.security1.dist-info/"
NEW = "semgrep-1.185.0+flitzzip.security5.dist-info/"
TAGS = tuple(f"{kind}{minor}-none-manylinux_2_34_x86_64" for kind in ("cp", "py") for minor in range(310, 315))
ENGINE = "semgrep/bin/semgrep-core"
CODE = "semgrep/target_manager.py"
NOTICE = OLD + "licenses/LICENSE"
DATE = (2020, 1, 1, 0, 0, 0)


def independent_token(raw):
    return "sha256=" + base64.urlsafe_b64encode(hashlib.sha256(raw).digest()).decode("ascii").rstrip("=")


def independent_record(files, record_name):
    text = io.StringIO(newline="")
    writer = csv.writer(text, lineterminator="\n")
    for name in sorted(files):
        raw, _mode = files[name]
        writer.writerow((name, independent_token(raw), len(raw)))
    writer.writerow((record_name, "", ""))
    return text.getvalue().encode("ascii")


def authored_files(newline=b"\n"):
    headers = [
        b"Metadata-Version: 2.4",
        b"Name: semgrep",
        b"Version: 1.185.0+flitzzip.security1",
        b"Requires-Python: >=3.10",
        b"Requires-Dist: mcp==1.30.0",
        b"Requires-Dist: opentelemetry-api==1.45.2",
        b"Requires-Dist: wcmatch~=8.3",
        b"Requires-Dist: requests~=2.32",
        b"License-Expression: LGPL-2.1-or-later",
    ]
    metadata = newline.join(headers) + newline * 2 + b"Original synthetic description." + newline
    wheel = (
        newline.join(
            [b"Wheel-Version: 1.0", b"Generator: authored", b"Root-Is-Purelib: false"]
            + [b"Tag: " + name.encode("ascii") for name in TAGS]
        )
        + newline
    )
    payload = bytes(range(251)) * 550
    return {
        ENGINE: (b"nonexecuted synthetic engine\0" + payload, 0o100755),
        CODE: (b"# authored synthetic file, not Semgrep source\n" + payload, 0o100644),
        "semgrep/data/empty": (b"", 0o100644),
        NOTICE: (b"synthetic notice bytes, not a license grant\n", 0o100644),
        OLD + "entry_points.txt": (b"[console_scripts]\n", 0o100644),
        OLD + "METADATA": (metadata, 0o100644),
        OLD + "WHEEL": (wheel, 0o100644),
    }


def fixture(files=None, record_override=None, compression=zipfile.ZIP_STORED, comment=b""):
    if files is None:
        files = authored_files()
    complete = dict(files)
    record = OLD + "RECORD"
    complete[record] = (independent_record(files, record) if record_override is None else record_override, 0o100644)
    stream = io.BytesIO()
    with zipfile.ZipFile(stream, "w", compression=compression) as archive:
        archive.comment = comment
        for name, (payload, mode) in sorted(complete.items()):
            item = zipfile.ZipInfo(name, DATE)
            item.create_system = 3
            item.external_attr = mode << 16
            item.compress_type = compression
            archive.writestr(item, payload)
    return stream.getvalue()


def mutate(files, name, old, new):
    selected = dict(files)
    raw, mode = selected[name]
    if raw.count(old) != 1:
        raise AssertionError("fixture replacement not unique")
    selected[name] = (raw.replace(old, new), mode)
    return selected


def derive(raw):
    source, output = io.BytesIO(raw), io.BytesIO()
    receipt = q._derive(source, output)
    if source.getvalue() != raw:
        raise AssertionError("source changed")
    return output.getvalue(), receipt


class ActiveMinimalDerivativeControls(unittest.TestCase):
    def assert_refused(self, raw):
        output = io.BytesIO()
        with self.assertRaises((q.Hold, zipfile.BadZipFile)):
            q._derive(io.BytesIO(raw), output)
        self.assertEqual(output.getvalue(), b"")

    def test_exact_metadata_engine_and_all_unchanged_member_parity(self):
        files = authored_files()
        source = fixture(files)
        selected, receipt = derive(source)
        repeat, receipt_repeat = derive(source)
        self.assertEqual(selected, repeat)
        self.assertEqual(receipt, receipt_repeat)
        self.assertEqual(
            receipt["candidate_filename"], "semgrep-1.185.0+flitzzip.security5-cp314-none-manylinux_2_34_x86_64.whl"
        )
        self.assertEqual(receipt["candidate_bytes"], len(selected))
        self.assertEqual(receipt["members"], 8)
        self.assertEqual(receipt["unchanged_members"], 5)
        self.assertEqual(receipt["edited_metadata_members"], 3)
        self.assertEqual(receipt["engine_bytes"], len(files[ENGINE][0]))
        self.assertEqual(receipt["engine_record_digest"], independent_token(files[ENGINE][0]))
        self.assertEqual(receipt["engine_mode"], 0o100755)
        with zipfile.ZipFile(io.BytesIO(selected)) as archive:
            roster = {row.filename: row for row in archive.infolist()}
            mapped_files = {}
            for name, (payload, mode) in files.items():
                target = name.replace(OLD, NEW, 1) if name.startswith(OLD) else name
                if name == OLD + "METADATA":
                    payload = (
                        payload.replace(b"Version: 1.185.0+flitzzip.security1", b"Version: 1.185.0+flitzzip.security5")
                        .replace(b"Requires-Python: >=3.10", b"Requires-Python: ==3.14.8")
                        .replace(b"Requires-Dist: wcmatch~=8.3", b"Requires-Dist: wcmatch==13.0.2")
                    )
                elif name == OLD + "WHEEL":
                    payload = (
                        b"Wheel-Version: 1.0\nGenerator: authored\nRoot-Is-Purelib: false\n"
                        b"Tag: cp314-none-manylinux_2_34_x86_64\n"
                    )
                self.assertEqual(archive.read(target), payload)
                self.assertEqual(roster[target].external_attr >> 16, mode)
                mapped_files[target] = (payload, mode)
            self.assertEqual(set(roster), set(mapped_files) | {NEW + "RECORD"})
            self.assertEqual(archive.read(NEW + "RECORD"), independent_record(mapped_files, NEW + "RECORD"))
            self.assertGreater(len(archive.read(ENGINE)), 2 * q.BLOCK)

    def test_crlf_metadata_preserved_without_rewriting_description(self):
        raw = fixture(authored_files(b"\r\n"))
        selected, _receipt = derive(raw)
        with zipfile.ZipFile(io.BytesIO(selected)) as archive:
            metadata = archive.read(NEW + "METADATA")
            wheel = archive.read(NEW + "WHEEL")
            self.assertIn(b"Requires-Python: ==3.14.8\r\n", metadata)
            self.assertTrue(metadata.endswith(b"\r\n\r\nOriginal synthetic description.\r\n"))
            self.assertIn(b"Root-Is-Purelib: false\r\nTag: cp314-none-manylinux_2_34_x86_64\r\n", wheel)
            self.assertNotIn(b"\n", wheel.replace(b"\r\n", b""))

    def test_production_exact_active_hash_gate_refuses_synthetic(self):
        raw = fixture()
        output = io.BytesIO()
        with self.assertRaisesRegex(q.Hold, "exact active derived wheel identity"):
            q.derive_exact_active(io.BytesIO(raw), output, len(raw), b"")
        self.assertEqual(output.getvalue(), b"")
        with self.assertRaisesRegex(q.Hold, "exact pinned extent"):
            q.derive_exact_active(io.BytesIO(raw), output, len(raw) + 1, b"")

    def test_fresh_distinct_output_gate(self):
        raw = fixture()
        source = io.BytesIO(raw)
        with self.assertRaises(q.Hold):
            q._derive(source, source)
        output = io.BytesIO(b"untouched")
        with self.assertRaises(q.Hold):
            q._derive(source, output)
        self.assertEqual(output.getvalue(), b"untouched")

    def test_wrong_version_and_requires_python(self):
        files = authored_files()
        for old, new in [
            (b"Version: 1.185.0+flitzzip.security1", b"Version: 1.185.0"),
            (b"Requires-Python: >=3.10", b"Requires-Python: >=3.11"),
        ]:
            with self.subTest(field=old[:10]):
                self.assert_refused(fixture(mutate(files, OLD + "METADATA", old, new)))

    def test_missing_duplicate_or_second_wcmatch_requirement(self):
        files = authored_files()
        old = b"Requires-Dist: wcmatch~=8.3"
        for new in [
            b"Requires-Dist: wcmatch==8.5.2",
            old + b"\n" + old,
            old + b"\nRequires-Dist: WCMATCH>=8.5.2",
            old + b"\nRequires-Dist: wcmatch==13.0.2",
        ]:
            self.assert_refused(fixture(mutate(files, OLD + "METADATA", old, new)))

    def test_wheel_tag_missing_duplicate_unknown_or_layout(self):
        files = authored_files()
        tag = b"Tag: cp310-none-manylinux_2_34_x86_64"
        for old, new in [
            (tag + b"\n", b""),
            (tag, tag + b"\n" + tag),
            (tag, b"Tag: cp310-none-win_amd64"),
            (b"Root-Is-Purelib: false", b"Root-Is-Purelib: invalid"),
        ]:
            self.assert_refused(fixture(mutate(files, OLD + "WHEEL", old, new)))

    def test_wrong_metadata_name_and_repeated_python_header(self):
        files = authored_files()
        self.assert_refused(fixture(mutate(files, OLD + "METADATA", b"Name: semgrep", b"Name: foreign")))
        self.assert_refused(
            fixture(
                mutate(
                    files,
                    OLD + "METADATA",
                    b"Requires-Python: >=3.10",
                    b"Requires-Python: >=3.10\nRequires-Python: >=3.10",
                )
            )
        )

    def test_required_engine_and_notice(self):
        for name in [ENGINE, NOTICE]:
            files = authored_files()
            del files[name]
            self.assert_refused(fixture(files))

        # Notice diagnostics never authorize a missing retained notice, even
        # when exact declaration metadata or notice-like package names exist.
        cases = []
        base = authored_files()
        del base[NOTICE]
        cases.append((base, (0, 0, "lgpl21", "absent")))
        scattered = dict(base)
        for name in (
            OLD + "licenses/license",
            "semgrep/LICENSE.txt",
            "semdep/NOTICE",
            "other/COPYING",
        ):
            scattered[name] = (b"inert synthetic notice-like text", 0o100644)
        scattered = mutate(
            scattered,
            OLD + "METADATA",
            b"License-Expression: LGPL-2.1-or-later",
            b"License-Expression: LGPL-2.1-or-later\nLicense-File: LICENSE",
        )
        cases.append((scattered, (30, 4, "lgpl21", "license")))
        legacy = mutate(base, OLD + "METADATA", b"License-Expression:", b"License:")
        cases.append((legacy, (0, 0, "legacy-lgpl21", "absent")))
        unknown = mutate(
            base,
            OLD + "METADATA",
            b"License-Expression: LGPL-2.1-or-later",
            b"License-Expression: LGPL-2.1-or-later\nLicense-Expression: Other\nLicense-File: OTHER",
        )
        cases.append((unknown, (0, 0, "other", "other")))
        malformed = dict(base)
        malformed[OLD + "METADATA"] = (b"\0", 0o100644)
        cases.append((malformed, (0, 0, "unassessed", "unassessed")))
        for files, expected in cases:
            source, output = io.BytesIO(fixture(files)), io.BytesIO()
            with self.subTest(expected=expected), self.assertRaises(q.NoticeHold) as caught:
                q._derive(source, output)
            notice = caught.exception
            self.assertEqual(notice.args, ("retained notice role",))
            self.assertEqual(notice.lane, "input")
            self.assertEqual((notice.mask, notice.count, notice.expression, notice.license_file), expected)
            self.assertEqual(output.getvalue(), b"")

    def test_member_alias_traversal_and_foreign_dist_info(self):
        for name in [
            "semgrep/../foreign",
            "SEMgrep/data/else",
            "semgrep/bin",
            "foreign.DIST-INFO/METADATA",
            "semgrep-foreign.data/scripts/foreign",
            "semgrep/data/empty.",
            "semgrep\\data\\foreign",
        ]:
            files = authored_files()
            files[name] = (b"bounded synthetic invalid role", 0o100644)
            self.assert_refused(fixture(files))

    def test_nonordinary_member_permissions(self):
        for mode in [0o100777, 0o120777, 0o040755, 0o100600]:
            files = authored_files()
            files[CODE] = (files[CODE][0], mode)
            self.assert_refused(fixture(files))

        # Direct finite diagnostic controls without exposing a member name.
        for info, lane in ((q.ACTIVE_INFO, "input"), (q.NEW_INFO, "output")):
            for field in range(14):
                self.assertTrue(q.member_field(True, info, 0, field))
                for ordinal in (0, q.MEMBER_CAP - 1):
                    with self.assertRaises(q.MemberHold) as caught:
                        q.member_field(False, info, ordinal, field)
                    error = caught.exception
                    self.assertEqual(
                        (type(error), error.lane, error.ordinal, error.field, error.args),
                        (q.MemberHold, lane, ordinal, field, ("exact normalized member",)),
                    )
        for info, ordinal, field in (
            (OLD, -1, 0),
            (OLD, q.MEMBER_CAP, 0),
            (OLD, 0, 14),
            ("foreign", 0, 0),
            (OLD, True, 0),
            (OLD, 0, False),
        ):
            with self.assertRaises(q.Hold) as caught:
                q.member_field(False, info, ordinal, field)
            self.assertIs(type(caught.exception), q.Hold)
        files = authored_files()
        files[CODE] = (files[CODE][0], 0o100777)
        raw = fixture(files)
        ordinal = sorted((*files, OLD + "RECORD")).index(CODE)
        output = io.BytesIO()
        with self.assertRaises(q.MemberHold) as caught:
            q._derive(io.BytesIO(raw), output)
        self.assertEqual(
            (caught.exception.lane, caught.exception.ordinal, caught.exception.field), ("input", ordinal, 4)
        )
        self.assertEqual(output.getvalue(), b"")
        # Mutate only a synthetic selected ZipInfo in memory, not supplier data.
        good, _ = derive(fixture())
        with zipfile.ZipFile(io.BytesIO(good), "r") as archive:
            selected = archive.getinfo(CODE)
            ordinal = archive.infolist().index(selected)
            selected.external_attr = 0o100777 << 16
            with self.assertRaises(q.MemberHold) as caught:
                q.roster(io.BytesIO(good), archive, q.NEW_INFO)
            self.assertEqual(
                (caught.exception.lane, caught.exception.ordinal, caught.exception.field), ("output", ordinal, 4)
            )

    def test_exact_publisher_notice_repair_requires_version_and_full_license(self):
        notice = self.publisher_notice
        self.assertTrue(q.publisher_notice_identity(notice))
        notice_path = NEW + "licenses/LICENSE"
        for newline in (b"\n", b"\r\n"):
            files = authored_files(newline)
            for name in tuple(files):
                if name.startswith(OLD + "licenses/"):
                    del files[name]
            meta = OLD + "METADATA"
            original = files[meta][0]
            self.assertNotIn(b"License-File:", original)
            out = io.BytesIO()
            receipt = q._derive(io.BytesIO(fixture(files)), out, notice)
            self.assertEqual(receipt["added_notice_members"], 1)
            self.assertEqual(receipt["publisher_notice_bytes"], len(notice))
            self.assertEqual(receipt["publisher_notice_sha256"], q.PUBLISHER_NOTICE_SHA256)
            self.assertEqual(receipt["unchanged_members"] + 4, receipt["members"])
            with zipfile.ZipFile(io.BytesIO(out.getvalue())) as archive:
                self.assertEqual(archive.read(notice_path), notice)
                self.assertEqual(archive.getinfo(notice_path).external_attr >> 16, 0o100644)
                selected = archive.read(NEW + "METADATA")
                self.assertIn(b"License-File: LICENSE" + newline, selected)
                self.assertIn(b"Metadata-Version: 2.4" + newline, selected)
                record_name = NEW + "RECORD"
                rows = {
                    entry.filename: (archive.read(entry), entry.external_attr >> 16)
                    for entry in archive.infolist()
                    if entry.filename != record_name
                }
                self.assertEqual(archive.read(record_name), independent_record(rows, record_name))
                self.assertEqual(set(rows), {q.mapped(name) for name in files} | {notice_path})
                for name, value in files.items():
                    if name not in (meta, OLD + "WHEEL"):
                        self.assertEqual(rows[q.mapped(name)], value)
            for old, new in (
                (b"Metadata-Version: 2.4", b"Metadata-Version: 2.3"),
                (
                    b"License-Expression: LGPL-2.1-or-later",
                    b"License-Expression: LGPL-2.1-or-later" + newline + b"License-File: LICENSE",
                ),
                (
                    b"License-Expression: LGPL-2.1-or-later",
                    b"License-Expression: LGPL-2.1-or-later" + newline + b"License: LGPL",
                ),
            ):
                damaged = dict(files)
                damaged[meta] = (original.replace(old, new), files[meta][1])
                target = io.BytesIO()
                with self.assertRaises(q.Hold):
                    q._derive(io.BytesIO(fixture(damaged)), target, notice)
                self.assertEqual(target.getvalue(), b"")
            target = io.BytesIO()
            with self.assertRaises(q.Hold):
                q._derive(io.BytesIO(fixture(files)), target, notice[:-1])
            self.assertEqual(target.getvalue(), b"")
            for bad_path in (
                OLD + "licenses/LICENSE",
                OLD + "licenses/NOTICE",
                OLD + "licenses",
                OLD + "Licenses/license",
                OLD + "licenses/LICENSE/child",
            ):
                damaged = dict(files)
                damaged[bad_path] = (b"untrusted notice", 0o100644)
                target = io.BytesIO()
                with self.assertRaises(q.Hold):
                    q._derive(io.BytesIO(fixture(damaged)), target, notice)
                self.assertEqual(target.getvalue(), b"")

    def test_exact_publisher_spread_namespace_and_inverse_member_map(self):
        source_files = authored_files()
        old_data = "semgrep-1.185.0.data/purelib/semgrep/"
        new_data = "semgrep-1.185.0+flitzzip.security5.data/purelib/semgrep/"
        old_semdep = "semgrep-1.185.0.data/purelib/semdep/"
        new_semdep = "semgrep-1.185.0+flitzzip.security5.data/purelib/semdep/"
        files = {
            old_data + name[len("semgrep/") :] if name.startswith("semgrep/") else name: value
            for name, value in source_files.items()
        }
        files.update({old_semdep + "__init__.py": (b"", 0o100644), old_semdep + "parser.py": (b"synthetic", 0o100644)})
        selected, receipt = derive(fixture(files))
        repeat, same = derive(fixture(files))
        self.assertEqual((selected, receipt), (repeat, same))
        self.assertEqual(
            (receipt["members"], receipt["unchanged_members"], receipt["edited_metadata_members"]), (10, 7, 3)
        )
        self.assertEqual(receipt["engine_bytes"], len(source_files[ENGINE][0]))
        self.assertEqual(receipt["engine_record_digest"], independent_token(source_files[ENGINE][0]))
        self.assertEqual(receipt["engine_mode"], 0o100755)
        direct, _ = derive(fixture(source_files))
        with zipfile.ZipFile(io.BytesIO(selected)) as archive, zipfile.ZipFile(io.BytesIO(direct)) as reference:
            expected = {}
            names = archive.namelist()
            self.assertEqual(names, sorted(names))
            for name, (payload, mode) in files.items():
                if name.startswith(OLD):
                    target = name.replace(OLD, NEW, 1)
                elif name.startswith(old_semdep):
                    target = new_semdep + name[len(old_semdep) :]
                else:
                    target = new_data + name[len(old_data) :]
                self.assertEqual((q.mapped(name), q.inverse_mapped(target)), (target, name))
                if name in (OLD + "METADATA", OLD + "WHEEL"):
                    payload = reference.read(target)
                self.assertEqual(archive.read(target), payload)
                self.assertEqual(archive.getinfo(target).external_attr >> 16, mode)
                expected[target] = (payload, mode)
            self.assertEqual(set(names), set(expected) | {NEW + "RECORD"})
            self.assertEqual(archive.read(NEW + "RECORD"), independent_record(expected, NEW + "RECORD"))
            self.assertEqual(q.inverse_mapped(NEW + "RECORD"), OLD + "RECORD")
            self.assertNotIn(ENGINE, names)
            self.assertIn(new_data + "bin/semgrep-core", names)
            self.assertIn(new_semdep + "__init__.py", names)
            self.assertIn(new_semdep + "parser.py", names)
            self.assertNotIn(old_semdep + "__init__.py", names)

    def test_spread_foreign_schemes_alias_mix_and_wrong_root_refused(self):
        old_data = "semgrep-1.185.0.data/purelib/semgrep/"
        files = {
            old_data + name[len("semgrep/") :] if name.startswith("semgrep/") else name: value
            for name, value in authored_files().items()
        }
        for name in (
            ENGINE,
            "SEMgrep/data/foreign",
            "semdep/foreign",
            "SEMDEP/foreign",
            "semgrep-1.185.1.data/purelib/semgrep/foreign",
            "semgrep-1.185.1.data/purelib/semdep/foreign",
            "semgrep-1.185.0.data/platlib/semgrep/foreign",
            "semgrep-1.185.0.data/platlib/semdep/foreign",
            "semgrep-1.185.0.data/purelib/SEMDEP/foreign",
            "semgrep-1.185.0.data/scripts/foreign",
            "semgrep-1.185.0.data/purelib/other/foreign",
            "SEMGREP-1.185.0.data/purelib/semgrep/foreign",
            "semgrep-1.185.0+flitzzip.security5.data/purelib/semgrep/foreign",
            "semgrep-1.185.0+flitzzip.security5.data/purelib/semdep/foreign",
            old_data + "../foreign",
            q.ACTIVE_SEMDEP + "../foreign",
        ):
            with self.subTest(case=name.split("/")[0]):
                self.assert_refused(fixture(files | {name: (b"synthetic", 0o100644)}))
        wrong = mutate(files, OLD + "WHEEL", b"Root-Is-Purelib: false", b"Root-Is-Purelib: true")
        self.assert_refused(fixture(wrong))
        missing = dict(files)
        del missing[old_data + "bin/semgrep-core"]
        self.assert_refused(fixture(missing))
        self.assert_refused(fixture(authored_files() | {q.ACTIVE_SEMDEP + "x.py": (b"synthetic", 0o100644)}))
        self.assert_refused(fixture(authored_files() | {"SEMDEP/x.py": (b"synthetic", 0o100644)}))

    def test_finite_field_zero_path_classes(self):
        for info, lane, spread, foreign in (
            (q.ACTIVE_INFO, "input", q.ACTIVE_DATA, q.NEW_DATA),
            (q.NEW_INFO, "output", q.NEW_DATA, q.ACTIVE_DATA),
        ):
            self.assertTrue(q.member_name(spread + "a.py", info, 0))
            semdep = q.data_prefixes(info)[1]
            self.assertTrue(q.member_name(semdep + "a.py", info, 0))
            for name, path_class in (
                (spread + "../bad", "data-shape"),
                (semdep + "../bad", "data-shape"),
                (semdep.removesuffix("/"), "data-scheme-purelib-semdep"),
                (spread.split("/", 1)[0].upper() + "/purelib/semdep/bad", "data-scheme-purelib-semdep"),
                (spread.split("/", 1)[0] + "/purelib/semgrep", "data-scheme-purelib-semgrep"),
                (spread.split("/", 1)[0].upper() + "/purelib/semgrep/bad", "data-scheme-purelib-semgrep"),
                (spread.split("/", 1)[0] + "/purelib/foreign/bad", "data-scheme-purelib-other"),
                (spread.split("/", 1)[0] + "/purelib/SEMDEP/bad", "data-scheme-purelib-other"),
                (spread.split("/", 1)[0] + "/purelib", "data-scheme-purelib-other"),
                (spread.split("/", 1)[0] + "/platlib/bad", "data-scheme-platlib"),
                (spread.split("/", 1)[0] + "/headers/bad", "data-scheme-headers"),
                (spread.split("/", 1)[0] + "/scripts/bad", "data-scheme-scripts"),
                (spread.split("/", 1)[0] + "/data/bad", "data-scheme-data"),
                (spread.split("/", 1)[0] + "/foreign/bad", "data-scheme-other"),
                (spread.split("/", 1)[0] + "/PURELIB/bad", "data-scheme-other"),
                (spread.split("/", 1)[0], "data-scheme-other"),
                (foreign + "bad", "data-root"),
                ("semgrep/../bad", "direct-shape"),
                ("semdep/../bad", "direct-shape"),
                ("SEMDEP/bad", "direct-shape"),
                ("foreign.dist-info/METADATA", "info-shape"),
                ("bad", "path-shape"),
            ):
                with self.assertRaises(q.MemberHold) as caught:
                    q.member_name(name, info, 5)
                e = caught.exception
                self.assertEqual(
                    (e.lane, e.ordinal, e.field, e.path_class, e.args),
                    (lane, 5, 0, path_class, ("exact normalized member",)),
                )
        with self.assertRaises(q.Hold) as caught:
            q.member_field(False, q.ACTIVE_INFO, 5, 1, "data-root")
        self.assertIs(type(caught.exception), q.Hold)

    def test_nonstored_or_archive_comment_refused(self):
        self.assert_refused(fixture(compression=zipfile.ZIP_DEFLATED))
        self.assert_refused(fixture(comment=b"unadmitted comment"))

    def test_complete_record_digest_extent_self_and_order(self):
        files = authored_files()
        record = independent_record(files, OLD + "RECORD")
        rows = record.splitlines(keepends=True)
        for bad in [
            b"".join(rows[1:]),
            record.replace(independent_token(files[ENGINE][0]).encode("ascii"), b"sha256=" + b"A" * 43),
            record.replace((OLD + "RECORD,,").encode("ascii"), (OLD + "RECORD,sha256=bad,0").encode("ascii")),
            record.replace(
                (independent_token(files[ENGINE][0]) + "," + str(len(files[ENGINE][0]))).encode("ascii"),
                (independent_token(files[ENGINE][0]) + ",1").encode("ascii"),
            ),
            b"".join(rows[:2][::-1] + rows[2:]),
            record + rows[0],
        ]:
            self.assert_refused(fixture(files, record_override=bad))

    def test_physical_prefix_suffix_and_local_header_disagree(self):
        raw = fixture()
        self.assert_refused(b"unadmitted prefix" + raw)
        self.assert_refused(raw + b"unadmitted suffix")
        altered = bytearray(raw)
        altered[30] ^= 1  # First local member name; unchanged central directory and RECORD.
        self.assert_refused(bytes(altered))

    def test_predicted_extent_and_structural_bound(self):
        raw = fixture()
        out, receipt = derive(raw)
        self.assertEqual(q.file_extent(io.BytesIO(out)), receipt["candidate_bytes"])
        broken = bytearray(raw)
        # EOCD central-length field; refuse before ZipFile opens the directory.
        broken[-10:-6] = (q.CENTRAL_CAP + 1).to_bytes(4, "little")
        self.assert_refused(bytes(broken))
        self.assertEqual(q.stream_pin(io.BytesIO(raw), len(raw)), hashlib.sha256(raw).hexdigest())


if __name__ == "__main__":
    from pathlib import Path

    ActiveMinimalDerivativeControls.publisher_notice = (
        Path(__file__).resolve().parents[1] / ".github/requirements/semgrep-security3-upstream-LICENSE.txt"
    ).read_bytes()
    unittest.main()
