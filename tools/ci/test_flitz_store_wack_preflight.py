"""Directed pure WACK point-shape controls. No host, file, tool or package."""

import copy
import json
import unittest

from tools.ci import flitz_store_wack_preflight as m


def encode(value):
    return json.dumps(value, sort_keys=True, ensure_ascii=True, separators=(",", ":"), allow_nan=False).encode("ascii")


def synthetic(admin=False, *, missing=(), ancestor=None, session="NONZERO", interactive=True):
    rows = []
    for i, role in enumerate(m.ROLES):
        if ancestor is not None:
            rows.append(
                {
                    "role": role,
                    "state": "ABSENT_ANCESTOR",
                    "ancestorOrdinal": ancestor,
                    "bytes": 0,
                    "sha256": "NONE",
                    "pe": "NONE",
                }
            )
        elif role in missing:
            rows.append({"role": role, "state": "ABSENT_LEAF", "bytes": 0, "sha256": "NONE", "pe": "NONE"})
        else:
            rows.append(
                {
                    "role": role,
                    "state": "PRESENT_METADATA_ONLY",
                    "bytes": 100 + i,
                    "sha256": str(i + 1) * 64,
                    "pe": "PE32_PLUS_X64",
                }
            )
    present = sum(row["state"] == "PRESENT_METADATA_ONLY" for row in rows)
    phases = m.BASE_PHASES + (() if ancestor is not None else m.ROLE_PHASES) + ("POST",)
    return {
        "state": "OBSERVED_INERT_ONLY",
        "candidate": "STOCK_PRESENT_CANDIDATE" if present == 3 else "STOCK_INCOMPLETE",
        "roles": rows,
        "session": {
            "processSession": session,
            "userInteractive": interactive,
            "adminRole": admin,
            **dict.fromkeys(m.SESSION_UNKNOWN, m.UNKNOWN),
        },
        "load": [{"phase": p, "cpuPercent": 0, "freeKiB": m.MIN_FREE_KIB, "limit": m.MAX_CPU} for p in phases],
        "knownManagedDispose": 2 + present,
        **dict.fromkeys(m.UNKNOWN_FIELDS, m.UNKNOWN),
        **dict.fromkeys(m.NO_OPERATIONS, False),
    }


class WackPointTests(unittest.TestCase):
    def no_authority(self, result):
        self.assertEqual(result["state"], "HOLD")
        self.assertEqual(result["wackEligible"], m.UNKNOWN)
        self.assertEqual(result["storeCertification"], m.UNKNOWN)
        for field in (
            "cleanImageDependencyClosure",
            "cleanImageAcceptance",
            "wackPackageReport",
            "wackIndividualTests",
        ):
            self.assertEqual(result[field], m.UNKNOWN)
        self.assertIs(result["cleanImageTestAuthorized"], False)
        for key in (
            "packageReady",
            "invocationAuthorized",
            "toolInvoked",
            "packageExecution",
            "installation",
            "settingsChanged",
            "signing",
            "submission",
            "releaseAuthorized",
            "uploadAuthorized",
            "newSkipAuthorized",
        ):
            self.assertIs(result[key], False)
        self.assertIs(result["existingSourcePreflightRetained"], True)

    def valid(self, value):
        result = m.classify_point(encode(value))
        self.assertIs(result["observationValidated"], True)
        self.no_authority(result)
        return result

    def rejected(self, value):
        result = m.classify_point(encode(value))
        self.assertEqual(result, m.invalid())
        self.no_authority(result)

    def test_present_nonadmin_is_explicit_hold(self):
        r = self.valid(synthetic())
        self.assertEqual(r["stockStatus"], "COMPLETE_METADATA_ONLY")
        self.assertEqual(r["adminStatus"], "NOT_ADMIN_ROLE")
        self.assertEqual(r["reason"], "NOT_ADMIN_ROLE")
        self.assertEqual(r["presentRoles"], list(m.ROLES))
        self.assertEqual(r["presentBytes"], 303)
        self.assertEqual(r["blockers"], ["NOT_ADMIN_ROLE", *m.UNRESOLVED])

    def test_present_admin_is_not_elevation_or_eligible(self):
        r = self.valid(synthetic(True))
        self.assertEqual(r["adminStatus"], "ADMIN_ROLE_PRESENT")
        self.assertEqual(r["reason"], "ACTIVE_WTS_SESSION_UNASSESSED")
        self.assertEqual(r["blockers"], list(m.UNRESOLVED))

    def test_missing_leaf_and_fixed_ancestor(self):
        for value in (synthetic(missing=(m.ROLES[1],)), synthetic(missing=m.ROLES), synthetic(ancestor=2)):
            with self.subTest(value=value["candidate"]):
                r = self.valid(value)
                self.assertEqual(r["stockStatus"], "INCOMPLETE")
                self.assertEqual(r["reason"], "STOCK_INCOMPLETE")
                self.assertIn("NOT_ADMIN_ROLE", r["blockers"])
        for ordinal in range(5):
            self.assertEqual(self.valid(synthetic(ancestor=ordinal))["missingRoles"], list(m.ROLES))

    def test_session_and_interactive_independent(self):
        r = self.valid(synthetic(False, session="ZERO", interactive=False))
        self.assertEqual(r["blockers"][:3], ["SESSION_ZERO", "NOT_INTERACTIVE", "NOT_ADMIN_ROLE"])

    def test_pe_geometry_not_loader_or_trust(self):
        for kind in m.PE_KINDS:
            value = synthetic(True)
            value["roles"][0]["pe"] = kind
            r = self.valid(value)
            self.assertEqual("STOCK_PE_GEOMETRY_UNASSESSED" in r["blockers"], kind == "PE_OTHER_UNASSESSED")
        value = synthetic()
        value["roles"][0]["pe"] = "LOADER_TRUSTED"
        self.rejected(value)

    def test_roster_and_candidate_cannot_be_forged(self):
        for mutate in (
            lambda v: v["roles"].reverse(),
            lambda v: v["roles"].__setitem__(1, copy.deepcopy(v["roles"][0])),
            lambda v: v["roles"][0].__setitem__("role", "OTHER"),
            lambda v: v["roles"].pop(),
            lambda v: v.__setitem__("candidate", "STOCK_INCOMPLETE"),
            lambda v: v.__setitem__("knownManagedDispose", 4),
            lambda v: v.__setitem__("knownManagedDispose", True),
        ):
            v = synthetic()
            mutate(v)
            self.rejected(v)
        v = synthetic(ancestor=1)
        v["roles"][1]["ancestorOrdinal"] = 2
        self.rejected(v)
        v = synthetic(ancestor=1)
        v["roles"][1] = synthetic()["roles"][1]
        self.rejected(v)
        v = synthetic(ancestor=5)
        self.rejected(v)

    def test_role_extent_hash_and_absence_controls(self):
        for key, values in (
            ("bytes", (True, 0, -1, m.MAX_ROLE_BYTES + 1)),
            ("sha256", ("0" * 64, "A" * 64, "x" * 64, "1" * 63, True)),
            ("state", ("RUN", True)),
        ):
            for value in values:
                v = synthetic()
                v["roles"][0][key] = value
                self.rejected(v)
        v = synthetic(missing=(m.ROLES[0],))
        v["roles"][0]["bytes"] = 1
        self.rejected(v)
        v = synthetic()
        for row in v["roles"]:
            row["bytes"] = m.MAX_ROLE_BYTES
        self.assertEqual(self.valid(v)["presentBytes"], m.MAX_TOTAL_BYTES)

    def test_resource_and_phase_controls(self):
        for key, values in (
            ("cpuPercent", (True, -1, m.MAX_CPU + 1)),
            ("freeKiB", (True, m.MIN_FREE_KIB - 1, 1 << 63)),
            ("limit", (True, m.MAX_CPU - 1, m.MAX_CPU + 1)),
            ("phase", ("OTHER", True)),
        ):
            for value in values:
                v = synthetic()
                v["load"][0][key] = value
                self.rejected(v)
        v = synthetic()
        v["load"].reverse()
        self.rejected(v)
        v = synthetic(ancestor=0)
        v["load"].insert(4, {"phase": "PRE_ROLE_0", "cpuPercent": 0, "freeKiB": m.MIN_FREE_KIB, "limit": m.MAX_CPU})
        self.rejected(v)

    def test_no_fake_authority_or_activity(self):
        for field in m.UNKNOWN_FIELDS:
            v = synthetic()
            v[field] = "VERIFIED"
            self.rejected(v)
        for field in m.SESSION_UNKNOWN:
            v = synthetic()
            v["session"][field] = "VERIFIED"
            self.rejected(v)
        for field in m.NO_OPERATIONS:
            for value in (True, 0, "false"):
                v = synthetic()
                v[field] = value
                self.rejected(v)
        for field in ("adminRole", "userInteractive"):
            v = synthetic()
            v["session"][field] = 1
            self.rejected(v)

    def test_raw_json_closed_depth_duplicate_and_extent(self):
        good = encode(synthetic())
        values = (
            None,
            "{}",
            b"",
            b"{}",
            b"[]" * m.MAX_JSON,
            b"[" * (m.MAX_DEPTH + 1) + b"0" + b"]" * (m.MAX_DEPTH + 1),
            b'{"a":1,"a":2}',
            b'{"x":{"x":1,"x":2}}',
            b'{"a":NaN}',
            b"\xff",
            good[:-1] + b',"candidate":"STOCK_PRESENT_CANDIDATE"}',
        )
        for raw in values:
            with self.subTest(raw=type(raw).__name__):
                self.assertEqual(m.classify_point(raw), m.invalid())
        v = synthetic()
        v["roles"][0]["path"] = "private"
        self.rejected(v)
        v = synthetic()
        v["other"] = "private"
        self.rejected(v)


if __name__ == "__main__":
    unittest.main()
