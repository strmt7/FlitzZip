"""Pure authored controls for the qualification-only Semgrep security3 source."""

import base64
import csv
import hashlib
import io
import json
import stat
import tempfile
import unittest
import zipfile
from pathlib import Path
from unittest.mock import patch
from urllib.parse import urlunsplit

from tools import semgrep_security3_qualification as candidate


def digest(body):
    return hashlib.sha256(body).hexdigest()


def record_bytes(files, record):
    """Independent literal wheel RECORD serializer for the authored toy archive."""
    stream = io.StringIO()
    writer = csv.writer(stream, lineterminator="\n")
    for name in sorted(files):
        payload, _ = files[name]
        token = base64.urlsafe_b64encode(hashlib.sha256(payload).digest()).decode("ascii").rstrip("=")
        writer.writerow((name, "sha256=" + token, len(payload)))
    writer.writerow((record, "", ""))
    return stream.getvalue().encode("utf-8")


def archive_bytes(files, record, *, stored):
    """Independent fixture writer; record is always the last exact sorted row."""
    out = io.BytesIO()
    compression = zipfile.ZIP_STORED if stored else zipfile.ZIP_DEFLATED
    with zipfile.ZipFile(out, "w", compression=compression) as archive:
        for name in sorted(files) + [record]:
            body, mode = files[name] if name != record else (record_bytes(files, record), 0o100644)
            row = zipfile.ZipInfo(name, (2020, 1, 1, 0, 0, 0))
            row.create_system = 3
            row.external_attr = mode << 16
            row.compress_type = compression
            archive.writestr(row, body)
    return out.getvalue()


def toy_fixture(target, license_body, newline="\n", drift=False):
    """Authored inert wheel with independent expected byte representation, not a supplier wheel."""
    old, new = "semgrep-1.190.0", "semgrep-1.190.0+flitzzip.security3"
    platform = "manylinux_2_34_x86_64" if target == "linux" else "win_amd64"
    oi, ni = old + ".dist-info/", new + ".dist-info/"
    od, nd = old + ".data/purelib/semgrep/", new + ".data/purelib/semgrep/"
    engine = "semgrep-core" if target == "linux" else "semgrep-core.exe"
    source = {
        "target_manager.py": b"# authored target fixture\n",
        "rpc.py": b"# authored rpc fixture\n",
        "core_runner.py": b"# authored core fixture\n",
    }
    engine_body = b"INERT AUTHORED TEST BYTES, NOT A PROGRAM\x00\xff"
    engine_mode = 0o100755 if target == "linux" else 0o100644
    ml = [
        "Metadata-Version: 2.4",
        "Name: semgrep",
        "Version: 1.190.0",
        "Requires-Python: >=3.10",
        "License-Expression: LGPL-2.1-or-later",
    ]
    if target == "windows":
        ml.append("License-File: LICENSE")
    ml.extend(
        [
            "Classifier: Programming Language :: Python :: 3.10",
            "Classifier: Programming Language :: Python :: 3.11",
            "Requires-Dist: mcp==1.28.0" if drift else "Requires-Dist: mcp==1.29.0",
            "Requires-Dist: wcmatch~=8.3",
            "Requires-Dist: opentelemetry-api~=1.45.2",
            "",
            "Authored fixture body.",
            "",
        ]
    )
    metadata = newline.join(ml).encode("utf-8")
    wheel = newline.join(
        ["Wheel-Version: 1.0", "Root-Is-Purelib: false"]
        + [f"Tag: {a}{v}-none-{platform}" for a in ("cp", "py") for v in (310, 311, 312, 313, 314, 315)]
        + ["", ""]
    ).encode("utf-8")
    files = {od + name: (body, 0o100644) for name, body in source.items()}
    files[od + "bin/" + engine] = (engine_body, engine_mode)
    files[oi + "METADATA"] = (metadata, 0o100644)
    files[oi + "WHEEL"] = (wheel, 0o100644)
    if target == "windows":
        files[oi + "licenses/LICENSE"] = (license_body, 0o100644)
    original = archive_bytes(files, oi + "RECORD", stored=False)

    # Independent old/new field projection for the authored positive fixture.
    ml2 = [x for x in ml if x != "Classifier: Programming Language :: Python :: 3.10"]
    ml2 = [
        {
            "Version: 1.190.0": "Version: 1.190.0+flitzzip.security3",
            "Requires-Python: >=3.10": "Requires-Python: >=3.11.5",
            "Requires-Dist: mcp==1.29.0": "Requires-Dist: mcp==1.30.0",
            "Requires-Dist: wcmatch~=8.3": "Requires-Dist: wcmatch==13.0.2",
        }.get(x, x)
        for x in ml2
    ]
    if target == "linux":
        ml2.insert(ml2.index("License-Expression: LGPL-2.1-or-later") + 1, "License-File: LICENSE")
    metadata2 = newline.join(ml2).encode("utf-8")
    wheel2 = newline.join(
        ["Wheel-Version: 1.0", "Root-Is-Purelib: false"]
        + [f"Tag: {a}{v}-none-{platform}" for a in ("cp", "py") for v in (311, 312, 313, 314, 315)]
        + ["", ""]
    ).encode("utf-8")
    expected = {nd + name: (body, 0o100644) for name, body in source.items()}
    expected[nd + "bin/" + engine] = (engine_body, engine_mode)
    expected[ni + "METADATA"] = (metadata2, 0o100644)
    expected[ni + "WHEEL"] = (wheel2, 0o100644)
    expected[ni + "licenses/LICENSE"] = (license_body, 0o100644)
    exact = archive_bytes(expected, ni + "RECORD", stored=True)
    in_record = record_bytes(files, oi + "RECORD")
    out_record = record_bytes(expected, ni + "RECORD")
    pin = {
        "filename": (
            f"{old}-cp310.cp311.cp312.cp313.cp314.cp315.py310.py311.py312.py313.py314.py315-none-{platform}.whl"
        ),
        "derived_filename": f"{new}-cp311.cp312.cp313.cp314.cp315.py311.py312.py313.py314.py315-none-{platform}.whl",
        "bytes": len(original),
        "sha256": digest(original),
        "metadata_sha256": digest(metadata),
        "derived_bytes": len(exact),
        "derived_sha256": digest(exact),
        "derived_metadata_sha256": digest(metadata2),
        "derived_wheel_sha256": digest(wheel2),
        "derived_record_sha256": digest(out_record),
        "source_count": len(files) + 1,
        "member_count": len(expected) + 1,
        "source_record_bytes": len(in_record),
        "expanded_bytes": sum(len(body) for body, _ in files.values()) + len(in_record),
        "engine": {
            "name": engine,
            "bytes": len(engine_body),
            "sha256": digest(engine_body),
            "normalized_mode": engine_mode,
        },
    }
    data = {
        "wheels": {target: pin},
        "license": {"bytes": len(license_body)},
        "source_roles": {name: [len(body), digest(body), 0o100644] for name, body in source.items()},
    }
    return original, exact, data


def tiny_zip(rows):
    out = io.BytesIO()
    with zipfile.ZipFile(out, "w") as archive:
        for name, payload, mode in rows:
            info = zipfile.ZipInfo(name)
            info.create_system = 3
            info.external_attr = mode << 16
            archive.writestr(info, payload)
    return out.getvalue()


class QualificationPureTests(unittest.TestCase):
    def test_exact_manifest_candidate_pool(self):
        data = candidate.recipe()
        self.assertEqual(len(candidate.target_pool(data, "linux")), 66)
        self.assertEqual(len(candidate.target_pool(data, "windows")), 67)
        self.assertNotIn("ruamel-yaml-clib", candidate.target_pool(data, "linux"))
        self.assertNotIn("pywin32", candidate.target_pool(data, "linux"))
        self.assertEqual(candidate.target_pool(data, "windows")["pywin32"]["version"], "312")

    def test_candidate_pin_and_roster_drift(self):
        for target in ("linux", "windows"):
            with self.subTest(target=target):
                data = candidate.recipe()
                data["target_candidates"][target]["cffi"]["sha256"] = "0" * 64
                with self.assertRaises(ValueError):
                    candidate.target_pool(data, target)
                data = candidate.recipe()
                data["target_candidates"]["shared"].pop("wcmatch")
                with self.assertRaises(ValueError):
                    candidate.target_pool(data, target)

    def test_independent_exact_wheel_projection(self):
        notice = candidate.license_bytes(candidate.recipe())
        for target in ("linux", "windows"):
            for newline in ("\n", "\r\n"):
                with self.subTest(target=target, newline=repr(newline)):
                    original, exact, toy = toy_fixture(target, notice, newline)
                    output = io.BytesIO()
                    actual = candidate.derive(original, notice, target, toy, output)
                    self.assertEqual(output.getvalue(), exact)
                    self.assertEqual(actual["derived_sha256"], digest(exact))
                    self.assertEqual(actual["new_license"], target == "linux")

    def test_exact_metadata_and_source_refusal(self):
        notice = candidate.license_bytes(candidate.recipe())
        original, _, toy = toy_fixture("linux", notice, drift=True)
        with self.assertRaises(ValueError):
            candidate.derive(original, notice, "linux", toy, io.BytesIO())
        original, _, toy = toy_fixture("linux", notice)
        with self.assertRaises(ValueError):
            candidate.derive(original[:-1] + bytes([original[-1] ^ 1]), notice, "linux", toy, io.BytesIO())
        with self.assertRaises(ValueError):
            candidate.derive(original, notice[:-1] + b"x", "linux", toy, io.BytesIO())

    def test_names_and_file_prefixes_refused(self):
        for rows in (
            [("../escape", b"x", 0o100644)],
            [("a//b", b"x", 0o100644)],
            [("nul.txt", b"x", 0o100644)],
            [("a", b"x", 0o100644), ("a/B", b"y", 0o100644)],
            [("A", b"x", 0o100644), ("a", b"y", 0o100644)],
            [("alias", b"x", stat.S_IFLNK | 0o777)],
            [("trailing.", b"x", 0o100644)],
            [("trailing ", b"x", 0o100644)],
            [("trailing./", b"", stat.S_IFDIR | 0o755)],
            [("trailing /", b"", stat.S_IFDIR | 0o755)],
            [("trailing./child", b"x", 0o100644)],
            [("trailing /child", b"x", 0o100644)],
        ):
            with (
                self.subTest(rows=rows),
                zipfile.ZipFile(io.BytesIO(tiny_zip(rows))) as archive,
                self.assertRaises(ValueError),
            ):
                candidate.semantic_inventory(archive)
        raw = tiny_zip([("aliasXname", b"x", 0o100644)])
        self.assertEqual(raw.count(b"aliasXname"), 2)
        with (
            zipfile.ZipFile(io.BytesIO(raw.replace(b"aliasXname", b"alias\x00name"))) as archive,
            self.assertRaises(ValueError),
        ):
            candidate.semantic_inventory(archive)

    def test_directory_roles_separate_from_record(self):
        raw = tiny_zip([("dir/", b"", stat.S_IFDIR | 0o755), ("dir/a", b"x", 0o100644)])
        with zipfile.ZipFile(io.BytesIO(raw)) as archive:
            files, dirs = candidate.semantic_inventory(archive)
            self.assertEqual(set(files), {"dir/a"})
            self.assertEqual(dirs, {"dir"})

    def test_record_coverage_and_digest(self):
        file_name = "demo-1.dist-info/METADATA"
        record_name = "demo-1.dist-info/RECORD"
        files = {file_name: (b"Name: demo\nVersion: 1\n", 0o100644)}
        raw = archive_bytes(files, record_name, stored=True)
        with zipfile.ZipFile(io.BytesIO(raw)) as archive:
            members, _ = candidate.semantic_inventory(archive)
            result = candidate.whole_record(archive, members, record_name)
            self.assertEqual(result[file_name][1], digest(files[file_name][0]))
        bad = tiny_zip([(file_name, b"x", 0o100644), (record_name, (record_name + ",,\n").encode(), 0o100644)])
        with zipfile.ZipFile(io.BytesIO(bad)) as archive:
            members, _ = candidate.semantic_inventory(archive)
            with self.assertRaises(ValueError):
                candidate.whole_record(archive, members, record_name)

    def test_route_admission_without_network(self):
        valid = {"https": "http://proxy.example.invalid:8080", "all": "socks5h://proxy.example.invalid:9000"}
        self.assertEqual(candidate.validated_proxy_routes(valid), valid)
        proxy_user = "user"
        proxy_password = "pass"
        proxy_host = "proxy.example.invalid"
        credentialed_proxy = urlunsplit(("http", f"{proxy_user}:{proxy_password}@{proxy_host}", "", "", ""))
        for bad in (
            {"default": "http://proxy.example.invalid"},
            {"proxy": "http://proxy.example.invalid"},
            {"https": credentialed_proxy},
            {"https": "socks5h://proxy.example.invalid"},
        ):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                candidate.validated_proxy_routes(bad)
        with self.assertRaises(ValueError):
            candidate.NoRedirect().redirect_request(None, None, 302, "redirect", {}, "https://example.invalid/")

    def test_aggregate_pre_read_bound_precedes_record_body(self):
        raw = tiny_zip([("demo-1.dist-info/METADATA", b"tiny", 0o100644)])
        with (
            patch.object(candidate, "read_fixed", return_value=raw),
            patch.object(candidate, "whole_record", side_effect=AssertionError("unexpected member read")),
        ):
            for remaining_bytes, remaining_roles in ((3, 5), (10, 0), (-1, 5), (10, -1)):
                with (
                    self.subTest(remaining_bytes=remaining_bytes, remaining_roles=remaining_roles),
                    self.assertRaisesRegex(ValueError, "candidate aggregate pre-read bounds"),
                ):
                    candidate.wheel_receipt(
                        None, "demo", {"bytes": len(raw), "sha256": digest(raw)}, remaining_bytes, remaining_roles
                    )

    def test_windows_live_scope_refused_before_any_host_or_publisher_access(self):
        with (
            patch.object(candidate.os, "uname", side_effect=AssertionError("unexpected host query")),
            patch.object(candidate, "recipe", side_effect=AssertionError("unexpected publisher manifest")),
        ):
            with self.assertRaisesRegex(ValueError, "only Linux live target authorized"):
                candidate.actual_target("windows", None)
            with self.assertRaisesRegex(ValueError, "only Linux live target authorized"):
                candidate.build("windows", None)

    def test_manifest_exact_refusal(self):
        with patch.object(candidate, "MANIFEST_PIN", (1, "0" * 64)), self.assertRaises(ValueError):
            candidate.recipe()

    def test_owner_manual_dispatch_metadata(self):
        head = "12ab" * 10
        env = {
            "GITHUB_ACTIONS": "true",
            "RUNNER_ENVIRONMENT": "github-hosted",
            "RUNNER_OS": "Linux",
            "RUNNER_ARCH": "X64",
            "GITHUB_REPOSITORY": "strmt7/FlitzZip",
            "GITHUB_EVENT_NAME": "workflow_dispatch",
            "GITHUB_REF": "refs/heads/main",
            "GITHUB_RUN_ATTEMPT": "1",
            "GITHUB_ACTOR": "strmt7",
            "GITHUB_TRIGGERING_ACTOR": "strmt7",
            "GITHUB_SHA": head,
            "GITHUB_WORKFLOW_SHA": head,
            "GITHUB_WORKFLOW_REF": (
                "strmt7/FlitzZip/.github/workflows/semgrep-security3-qualification.yml@refs/heads/main"
            ),
            "FLITZ_EXPECTED_MAIN": head,
            "ImageOS": "ubuntu26",
            "ImageVersion": "20261214.36.1",
        }
        payload = {
            "inputs": {"expected_main": head},
            "ref": "main",
            "repository": {"full_name": "strmt7/FlitzZip", "private": False},
            "sender": {"login": "strmt7"},
        }
        for ref in ("main", "refs/heads/main"):
            self.assertEqual(candidate.hosted_dispatch_metadata(env, {**payload, "ref": ref}), (head, "20261214.36.1"))
        for key in env:
            with self.subTest(missing=key), self.assertRaises(ValueError):
                candidate.hosted_dispatch_metadata({k: v for k, v in env.items() if k != key}, payload)
        for key, value in (
            ("GITHUB_EVENT_NAME", "push"),
            ("GITHUB_REF", "refs/heads/review"),
            ("GITHUB_ACTOR", "other"),
            ("GITHUB_TRIGGERING_ACTOR", "other"),
            ("GITHUB_RUN_ATTEMPT", "2"),
            ("GITHUB_SHA", head.upper()),
            ("GITHUB_WORKFLOW_SHA", "0" * 40),
            ("FLITZ_EXPECTED_MAIN", "1" * 40),
            ("ImageOS", "ubuntu24"),
            ("ImageVersion", "20261214.36.2"),
        ):
            with self.subTest(changed=key), self.assertRaises(ValueError):
                candidate.hosted_dispatch_metadata({**env, key: value}, payload)
        for changes in (
            {"inputs": {}},
            {"inputs": {"expected_main": head, "extra": ""}},
            {"inputs": {"expected_main": "1" * 40}},
            {"inputs": {"expected_main": True}},
            {"ref": "refs/tags/main"},
            {"repository": {"full_name": "strmt7/FlitzZip", "private": True}},
            {"repository": {"full_name": "other/FlitzZip", "private": False}},
            {"sender": {"login": "other"}},
            {"sender": []},
        ):
            with self.subTest(changed=tuple(changes)), self.assertRaises(ValueError):
                candidate.hosted_dispatch_metadata(env, {**payload, **changes})

    def test_prior_actual_selected_lock_reconstruction(self):
        data = candidate.recipe()
        pool = candidate.target_pool(data, "linux")
        root = data["wheels"]["linux"]
        candidates = {"semgrep": {"version": data["version"], "sha256": root["derived_sha256"]}, **pool}
        lock = candidate.lock_for_candidates(candidates)
        self.assertEqual(len(lock), 6815)
        self.assertEqual(digest(lock), candidate.PRIOR_LOCK)
        self.assertEqual(len(lock.splitlines()), 67)
        self.assertIn(b"wcmatch==13.0.2 --hash=sha256:", lock)
        self.assertIn(b"bracex==3.4 --hash=sha256:", lock)
        with self.assertRaises(ValueError):
            candidate.lock_for_candidates({k: v for k, v in candidates.items() if k != "wcmatch"})

    def test_install_member_mapping_and_startup_refusals(self):
        self.assertEqual(
            candidate.install_member_path("semgrep", candidate.NEW + ".data/purelib/semgrep/core.py"),
            "semgrep/core.py",
        )
        self.assertEqual(candidate.install_member_path("other", "pkg/x.py"), "pkg/x.py")
        self.assertEqual(
            candidate.install_member_path("opentelemetry-instrumentation", candidate.OTEL_NESTED),
            candidate.OTEL_NESTED,
        )
        for owner, name in (
            ("other", candidate.NEW + ".data/purelib/x"),
            ("semgrep", candidate.NEW + ".data/scripts/x"),
            ("semgrep", candidate.NEW + ".data/purelib"),
            ("other", "startup.pth"),
            ("other", "pkg/SITECUSTOMIZE.py"),
            ("other", "usercustomize"),
            ("other", "pkg/__pycache__/x.pyc"),
            ("other", "pkg.dist-info/REQUESTED"),
            ("other", "pkg.dist-info/INSTALLER"),
            ("other", "pkg.dist-info/direct_url.json"),
            ("other", candidate.OTEL_NESTED),
        ):
            with self.subTest(owner=owner, name=name), self.assertRaises(ValueError):
                candidate.install_member_path(owner, name)

    def test_install_generated_script_uses_literal_template_only(self):
        source = (
            b"class PipScriptMaker:\n"
            b'    script_template = textwrap.dedent("from %(module)s import %(import_name)s\\n%(func)s()\\n")\n'
        )
        template = candidate.publisher_script_template({"pip/_internal/operations/install/wheel.py": source})
        self.assertEqual(
            candidate.generated_script("/owned/venv/bin/python", template, "pkg.cli", "run.main"),
            b"#!/owned/venv/bin/python\nfrom pkg.cli import run\nrun.main()\n",
        )
        for raw in (
            b"class PipScriptMaker:\n    script_template = build()\n",
            b"class PipScriptMaker:\n    script_template = textwrap.dedent(other)\n",
            b"class PipScriptMaker:\n    script_template = textwrap.dedent('x', 'y')\n",
        ):
            with self.subTest(raw=raw), self.assertRaises(ValueError):
                candidate.publisher_script_template({"pip/_internal/operations/install/wheel.py": raw})
        for exe in ("/bad path/bin/python", "/" + "x" * 130):
            with self.subTest(exe=exe), self.assertRaises(ValueError):
                candidate.generated_script(exe, template, "pkg.cli", "run")

    def test_install_closure_diagnostic_only_public_expected_role(self):
        role = candidate.known_role("lib/python3.14/site-packages/wcmatch/__init__.py", "wcmatch", "wheel-payload")
        self.assertEqual(role["role"], "lib/python3.14/site-packages/wcmatch/__init__.py")
        self.assertEqual(role["role_sha256"], digest(role["role"].encode()))
        for value in ("/private/root/file", "lib/../unknown", "a//b", "non-ascii-\u03b1.py", "space name"):
            with self.subTest(value=value):
                hidden = candidate.known_role(value, "wcmatch", "wheel-payload")
                self.assertNotIn("role", hidden)
                self.assertEqual(hidden["role_sha256"], digest(value.encode()))
        with self.assertRaises(ValueError):
            candidate.known_role("x", "owner/secret", "wheel-payload")
        self.assertEqual(candidate.name_digest({"b", "a"}), candidate.name_digest({"a", "b"}))
        with self.assertRaises(candidate.InstallClosureHold) as caught:
            candidate.closure_need(False, "payload-hash", expected_extent=1, **role)
        self.assertEqual(caught.exception.predicate, "payload-hash")
        self.assertEqual(caught.exception.details, role | {"expected_extent": 1})
        self.assertEqual(str(caught.exception), "installed closure refused")

    def test_regenerated_record_execute_class_is_not_wheel_input_mode(self):
        original_record = (
            5706,
            "0dd3095beb3db6c822414e542b27747e222e40c8b30b47bb6105bc9ae0fa2272",
            0o100777,
        )
        self.assertFalse(candidate.expected_install_execute_class(original_record, True))
        self.assertTrue(candidate.expected_install_execute_class(original_record, False))
        self.assertFalse(candidate.expected_install_execute_class((1, "0" * 64, 0o100644), False))
        self.assertTrue(candidate.expected_install_execute_class((1, "0" * 64, 0o100755), False))
        with self.assertRaises(ValueError):
            candidate.expected_install_execute_class(original_record, 1)

    def test_pip_check_diagnostic_closed_retired_capture(self):
        actor = Path("/owned/qualification.py")
        out = b"No broken requirements found.\npackage requires hidden, which is not installed.\n"
        err = (
            b'Traceback (most recent call last):\n  File "/private/unknown.py", line 7, in secret\n'
            b'  File "/owned/qualification.py", line 55, in verify\n'
            b"ValueError: candidate package module present during metadata-only check\n"
        )
        receipt = {
            "label": "pip-check",
            "rc": 1,
            "directExit": "OBSERVED",
            "streams": "BOTH_EOF",
            "descendants": "GROUP_ABSENT",
            "stdout": [len(out), digest(out)],
            "stderr": [len(err), digest(err)],
        }
        row = candidate.pip_check_failure("child-capture", receipt, out, err, actor)
        self.assertEqual(row["known_predicates"], ["candidate-module"])
        self.assertEqual(row["actor_frames"], [[55, "verify"]])
        self.assertEqual(row["unknown_frames"], 1)
        self.assertEqual(row["missing_lines"], 1)
        self.assertTrue(row["no_broken_marker"])
        self.assertNotIn("private", json.dumps(row))
        self.assertNotIn("hidden", json.dumps(row))
        new_frames = (
            "metadata_source_pins",
            "metadata_package_set",
            "metadata_site_admission",
            "publisher_metadata_check",
        )
        new_predicates = {
            "exact publisher metadata source pin shape": "publisher-source-pin-shape",
            "exact publisher metadata source size": "publisher-source-size",
            "exact publisher metadata source digest": "publisher-source-digest",
            "bounded installed metadata expected roster": "metadata-expected-roster",
            "exact installed metadata name and version": "metadata-name-version",
            "exact installed metadata directory": "metadata-directory",
            "exact installed metadata dir-info role": "metadata-dist-info",
            "installed metadata requirements and tags": "metadata-requirements-tags",
            "complete installed metadata exact package roster": "metadata-package-roster",
            "exact owned metadata site": "metadata-site",
            "no legacy editable or egg metadata forwarding": "metadata-legacy-forwarding",
            "exact immediate installed dist-info count": "metadata-dist-info-count",
            "candidate site absent from every import path": "metadata-import-path",
            "exact selected installed metadata candidates": "metadata-expected-count",
            "exact publisher API origin": "publisher-api-origin",
            "exact stock CP314 publisher importlib metadata backend": "publisher-metadata-backend",
            "exact actual selected metadata count": "metadata-actual-count",
            "same exact installed metadata and actual tag scope": "metadata-tag-scope",
            "only actual selected metadata check results": "metadata-result-roster",
            "publisher metadata input path and source closure": "metadata-post-closure",
        }
        for label, code in new_predicates.items():
            captured = (
                "".join(f'  File "{actor}", line {55 + i}, in {name}\n' for i, name in enumerate(new_frames))
                + "ValueError: "
                + label
                + "\n"
            ).encode("ascii")
            observed = candidate.pip_check_failure(
                "child-capture", receipt | {"stderr": [len(captured), digest(captured)]}, out, captured, actor
            )
            self.assertEqual(observed["known_predicates"], [code])
            self.assertEqual(observed["actor_frames"], [[55 + i, name] for i, name in enumerate(new_frames)])
            self.assertEqual(observed["unknown_frames"], 0)
        for changes in ({"streams": "unknown"}, {"descendants": "unknown"}, {"stderr": [0, digest(b"")]}):
            with self.assertRaises(ValueError):
                candidate.pip_check_failure("child-capture", receipt | changes, out, err, actor)

    def test_explicit_metadata_package_roster_source_only(self):
        self.assertEqual(len(candidate.PIP_METADATA_SOURCES), 9)
        for pin in candidate.PIP_METADATA_SOURCES.values():
            self.assertIs(type(pin), tuple)
            self.assertGreater(pin[0], 0)
            self.assertRegex(pin[1], r"^[a-f0-9]{64}$")
        self.assertEqual(
            candidate.PIP_METADATA_SOURCES["pip/_internal/metadata/importlib/_dists.py"],
            (8979, "6ebef758295fc6787b64eee5b5b5b88f391cb7a135e9d6f3f9681ddafaef8e12"),
        )

        class FixtureDistribution:
            def __init__(self, site, name, version):
                self.canonical_name = name
                self.raw_version = self.version = version
                self.location = self.installed_location = str(site)
                self.info_location = str(site / (name + "-" + version + ".dist-info"))
                Path(self.info_location).mkdir()

            def iter_dependencies(self):
                return ("authored-fixture",)

            def read_text(self, name):
                self.assert_name = name
                return "Tag: py3-none-any"

        with tempfile.TemporaryDirectory() as path:
            site = Path(path).resolve()
            first = FixtureDistribution(site, "a", "1")
            second = FixtureDistribution(site, "b", "2")
            expected = {"a": "1", "b": "2"}
            candidate.metadata_site_admission(site, 2)
            for legacy in ("other.egg-link", "other.egg-info", "other.egg", "OTHER.EGG-LINK"):
                path = site / legacy
                path.write_bytes(b"authored fixture only\n")
                with self.assertRaises(ValueError):
                    candidate.metadata_site_admission(site, 2)
                path.unlink()
            with self.assertRaises(ValueError):
                candidate.metadata_site_admission(site, 3)

            def details(version, deps):
                return version, tuple(deps)

            self.assertEqual(
                candidate.metadata_package_set([first, second], expected, site, details),
                {"a": ("1", ("authored-fixture",)), "b": ("2", ("authored-fixture",))},
            )
            for rows in ([first], [first, first], [first, second, first]):
                with self.assertRaises(ValueError):
                    candidate.metadata_package_set(rows, expected, site, details)
            second.raw_version = "3"
            with self.assertRaises(ValueError):
                candidate.metadata_package_set([first, second], expected, site, details)
            second.raw_version = "2"
            second.location = "/not/owned"
            with self.assertRaises(ValueError):
                candidate.metadata_package_set([first, second], expected, site, details)


if __name__ == "__main__":
    unittest.main()
