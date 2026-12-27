"""Synthetic-only tests for the shared Store audit policy and aggregate."""

import json
import unittest
from dataclasses import replace
from hashlib import sha256
from pathlib import Path

import flitz_private_store_evidence as shadow
import flitz_store_audit_contract as contract
import flitz_store_audit_policy as audit
from test_flitz_store_audit_security import positive_security_body


def hashed(text: str) -> str:
    return sha256(text.encode("ascii")).hexdigest()


def context(product=shadow.Product.ZIP, phase=shadow.Phase.PRIVATE_TEST, arch="X64", mode=shadow.Mode.SYNTHETIC):
    width = 64 if product is shadow.Product.RAM else 40
    suffix = product.value.lower() + "-" + phase.value.lower().replace("_", "-") + "-" + arch.lower()
    old = shadow.Context(
        product,
        phase,
        mode,
        "1" * width,
        "2" * width,
        hashed("shadow-actor"),
        hashed("shadow-plan"),
        "synthetic-" + suffix,
    )
    return contract.AuditContext(
        old,
        audit.POLICY_SHA256,
        hashed("payload-" + suffix),
        "UNPRODUCED" if phase is shadow.Phase.PREPACK else hashed("artifact-" + suffix),
        arch,
        "WIN11_" + arch,
    )


def graphics_absent():
    return {
        "applicability": "PROVEN_ABSENT",
        "sourceFeatureCensus": "PASS",
        "runtimeFeatureCensus": "PASS",
        "declaredMinFeature": "NONE",
        "hardwareFeature": "NONE",
        "warpFeature": "NONE",
        "launchProbe": "NOT_APPLICABLE",
        "provider": "CPU_ONLY",
        "providerExplicit": "NOT_APPLICABLE",
        "requirementsMessage": "NOT_APPLICABLE",
        "cpuFallbackParity": "NOT_APPLICABLE",
        "oldFeatureScenario": "NOT_APPLICABLE",
        "oldFeatureProvider": "NONE",
        "oldFeatureOutput": "NOT_APPLICABLE",
        "oldFeatureMessage": "NOT_APPLICABLE",
        "oldFeatureRetirement": "NOT_APPLICABLE",
    }


def graphics_applicable():
    return {
        "applicability": "APPLIES",
        "sourceFeatureCensus": "PASS",
        "runtimeFeatureCensus": "PASS",
        "declaredMinFeature": "11_0",
        "hardwareFeature": "12_1",
        "warpFeature": "11_0",
        "launchProbe": "PASS",
        "provider": "HARDWARE_D3D",
        "providerExplicit": "PASS",
        "requirementsMessage": "NOT_APPLICABLE",
        "cpuFallbackParity": "NOT_APPLICABLE",
        "oldFeatureScenario": "GRACEFUL_REFUSAL",
        "oldFeatureProvider": "NONE",
        "oldFeatureOutput": "NOT_APPLICABLE",
        "oldFeatureMessage": "PASS",
        "oldFeatureRetirement": "PASS",
    }


def content_obj(ctx, role, method, assessment="APPLIES"):
    checks = role.checks if assessment == "APPLIES" else role.absence if assessment == "PROVEN_ABSENT" else ()
    obj = {
        "schema": audit.CONTENT_SCHEMA,
        "context": contract.context_dict(ctx),
        "role": role.role,
        "method_sha256": method,
        "origin": "authored-synthetic-control",
        "applicability": assessment,
        "checks": dict.fromkeys(checks, "PASS"),
    }
    if role.role == "HARDWARE_OS_SCOPE":
        obj["schema"] = audit.GRAPHICS_SCHEMA
        obj["graphics"] = graphics_absent()
    return obj


def evidence_pair(role, method, raw):
    return (
        contract.EvidencePin(role, method, len(raw), sha256(raw).hexdigest()),
        contract.EvidenceBody(role, raw),
    )


def method_plan(ctx, active):
    methods = tuple(audit.MethodPin(row.role, hashed("fixture-method-" + row.method)) for row in active)
    # Construct expected bytes separately from production validation.
    raw = (
        json.dumps(
            {
                "context": contract.context_dict(ctx),
                "methods": [{"method_sha256": p.method_sha256, "role": p.role} for p in methods],
                "schema": "flitz.store-audit-method-plan/1",
            },
            sort_keys=True,
            ensure_ascii=True,
            separators=(",", ":"),
            allow_nan=False,
        ).encode("ascii")
        + b"\n"
    )
    return methods, sha256(raw).hexdigest()


def old_receipts(ctx):
    pins, bodies = [], []
    for role in shadow.required_roles(ctx.shadow.product, ctx.shadow.phase):
        raw = shadow.canonical(shadow.synthetic_object(ctx.shadow, role, shadow.Outcome.OBSERVED))
        pins.append(shadow.ReceiptPin(role, len(raw), sha256(raw).hexdigest()))
        bodies.append(shadow.ReceiptBody(role, raw))
    return tuple(pins), tuple(bodies)


class AuditTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        # The test runner supplies a held exact local source/policy roster.
        # The production evaluator never opens a file. Bounded fixed sibling.
        with Path(__file__).with_name("flitz_store_audit_matrix.json").open("rb") as stream:
            cls.policy_raw = stream.read(audit.POLICY_BYTES + 1)
        cls.rows = audit.read_policy(cls.policy_raw)
        cls.by_role = {row.role: row for row in cls.rows}

    def fixture(self, ctx):
        active = tuple(row for row in self.rows if audit.role_scope(ctx, row) is audit.Scope.CURRENT)
        methods, plan = method_plan(ctx, active)
        pins, bodies = [], []
        for row, method in zip(active, methods, strict=True):
            if row.producer == "SECURITY":
                raw = positive_security_body(ctx, row.role, method.method_sha256)
            else:
                raw = contract.canonical(content_obj(ctx, row, method.method_sha256))
            pin, body = evidence_pair(row.role, method.method_sha256, raw)
            pins.append(pin)
            bodies.append(body)
        old_pins, old_bodies = old_receipts(ctx)
        return methods, plan, tuple(pins), tuple(bodies), old_pins, old_bodies

    def resolve(self, ctx, data):
        result = audit.resolve_audit(ctx, self.policy_raw, *data)
        self.assertFalse(
            any(
                (
                    result.package_ready,
                    result.package_created,
                    result.install_authorized,
                    result.rights_assessed,
                    result.signing_authorized,
                    result.submission_authorized,
                    result.store_certified,
                )
            )
        )
        self.assertEqual(result.server_status, "SERVER_ONLY_UNOBSERVED")
        self.assertEqual(len(result.rows), 47)
        self.assertEqual(result.context_sha256, contract.context_sha256(ctx))
        server = tuple(r for r in result.rows if r.scope is audit.Scope.SERVER_ONLY)
        self.assertEqual(len(server), 6)
        for row in server:
            self.assertIs(row.status, contract.Status.UNASSESSED)
            self.assertEqual(row.reason, "SERVER_ONLY_UNOBSERVED")
            self.assertIsNone(row.evidence_sha256)
            self.assertFalse(row.blocking)
        return result

    @staticmethod
    def row(result, role):
        return next(r for r in result.rows if r.role == role)

    @staticmethod
    def replace_body(data, role, raw, method=None):
        methods, plan, pins, bodies, sp, sb = data
        j = next(i for i, pin in enumerate(pins) if pin.role == role)
        pin, body = evidence_pair(role, method or pins[j].method_sha256, raw)
        k = next(i for i, entry in enumerate(bodies) if entry.role == role)
        return methods, plan, pins[:j] + (pin,) + pins[j + 1 :], bodies[:k] + (body,) + bodies[k + 1 :], sp, sb

    def current_content(self, data, role):
        return json.loads(next(entry.raw for entry in data[3] if entry.role == role))

    def test_exact_matrix_geometry_and_scope(self):
        enum_values = (
            (contract.Status, ("PASS", "FAIL", "HOLD", "NOT_APPLICABLE", "UNASSESSED")),
            (audit.Classification, ("REQUIRED", "CONDITIONAL", "MANUAL", "ADVISORY", "SERVER_ONLY")),
            (audit.Scope, ("CURRENT", "FUTURE_PHASE", "OTHER_PRODUCT", "SERVER_ONLY")),
        )
        for kind, values in enum_values:
            for member, value in zip(kind, values, strict=True):
                self.assertIs(type(member), kind)
                self.assertIsInstance(member, str)
                self.assertIs(kind(value), member)
                self.assertEqual(member, value)
                self.assertEqual(hash(member), hash(value))
                self.assertEqual(contract.canonical(member), contract.canonical(value))
                display = f"{kind.__name__}.{member.name}"
                self.assertEqual(str(member), display)
                self.assertEqual(format(member, ">24"), format(display, ">24"))
        obj = json.loads(self.policy_raw)
        self.assertEqual(len(obj["sources"]), 27)
        self.assertEqual(sha256(self.policy_raw).hexdigest(), audit.POLICY_SHA256)
        self.assertEqual(audit.POLICY_SHA256, "d0c5c203358a78bf5bfe4c8d2cf560c51752991c76e11ca68c907785f66c2098")
        self.assertEqual(len(self.rows), 47)
        self.assertEqual(
            tuple(sum(row.classification is kind for row in self.rows) for kind in audit.Classification),
            (30, 5, 4, 2, 6),
        )
        self.assertEqual(tuple(row.role for row in self.rows if row.producer == "SECURITY"), audit.SECURITY_ROLES)
        self.assertIn("NO_PACKAGE_SERVICE_DRIVER_REGISTRATION", self.by_role["MANIFEST_SCHEMA"].checks)
        lifecycle = self.by_role["CLEAN_DEPLOYMENT_LIFECYCLE"]
        self.assertIn("EXTERNAL_USER_DATA_BYTE_PARITY", lifecycle.checks)
        self.assertIn("REINSTALL_WITHOUT_OLD_PACKAGE_CACHE", lifecycle.checks)
        self.assertIn("FREE_RECOVERY_WITHOUT_ENTITLEMENT", lifecycle.checks)
        for product in shadow.Product:
            for phase, counts in zip(shadow.Phase, ((15, 1, 15), (23, 5, 23), (39, 10, 37)), strict=True):
                ctx = context(product, phase)
                active = tuple(r for r in self.rows if audit.role_scope(ctx, r) is audit.Scope.CURRENT)
                self.assertEqual(
                    (
                        len(active),
                        sum(r.producer == "SECURITY" for r in active),
                        sum(r.classification is not audit.Classification.ADVISORY for r in active),
                    ),
                    counts,
                )

    def test_positive_all_eighteen_views_and_body_order(self):
        for product in shadow.Product:
            for phase in shadow.Phase:
                for arch in ("X64", "ARM64"):
                    with self.subTest(product=product, phase=phase, arch=arch):
                        ctx = context(product, phase, arch)
                        data = self.fixture(ctx)
                        a = self.resolve(ctx, data)
                        b = self.resolve(
                            ctx,
                            (
                                *data[:2],
                                tuple(reversed(data[2])),
                                tuple(reversed(data[3])),
                                tuple(reversed(data[4])),
                                tuple(reversed(data[5])),
                            ),
                        )
                        self.assertEqual(a, b)
                        self.assertEqual(a.state, "SYNTHETIC_HOLD")
                        self.assertFalse(a.local_required_model_complete)
                        self.assertEqual(tuple(r.role for r in a.rows if r.blocking), ("SEC_SOURCE_COVERAGE",))
                        self.assertEqual(a.shadow_state, "SYNTHETIC_EVIDENCE_MODEL_ONLY")
                        self.assertEqual(a.method_plan_sha256, data[1])
                        self.assertFalse(a.shadow_blockers)
                        for row in a.rows:
                            if row.scope is audit.Scope.CURRENT:
                                if row.role == "SEC_SOURCE_COVERAGE":
                                    self.assertIs(row.status, contract.Status.HOLD)
                                    self.assertTrue(row.blocking)
                                else:
                                    self.assertIn(row.status, (contract.Status.PASS, contract.Status.NOT_APPLICABLE))
                                    self.assertFalse(row.blocking)
                                pin = next(p for p in data[2] if p.role == row.role)
                                self.assertEqual(
                                    (row.method_sha256, row.evidence_sha256), (pin.method_sha256, pin.sha256)
                                )
                            elif row.scope is audit.Scope.OTHER_PRODUCT:
                                self.assertIs(row.status, contract.Status.NOT_APPLICABLE)
                            elif row.scope is audit.Scope.FUTURE_PHASE:
                                self.assertIs(row.status, contract.Status.UNASSESSED)

    def test_missing_every_current_role_not_pass(self):
        for product in shadow.Product:
            for phase in shadow.Phase:
                ctx = context(product, phase)
                m, plan, pins, bodies, sp, sb = self.fixture(ctx)
                for j, pin in enumerate(pins):
                    with self.subTest(product=product, phase=phase, role=pin.role):
                        for remove_pin in (False, True):
                            selected = pins[:j] + pins[j + 1 :] if remove_pin else pins
                            result = self.resolve(ctx, (m, plan, selected, bodies[:j] + bodies[j + 1 :], sp, sb))
                            row = self.row(result, pin.role)
                            self.assertIs(row.status, contract.Status.HOLD)
                            self.assertEqual(row.reason, "MISSING_EXACT_RECEIPT")
                            self.assertIsNone(row.evidence_sha256)
                            if row.classification is audit.Classification.ADVISORY:
                                self.assertFalse(row.blocking)
                                self.assertFalse(result.local_required_model_complete)
                                self.assertEqual(
                                    tuple(r.role for r in result.rows if r.blocking), ("SEC_SOURCE_COVERAGE",)
                                )
                            else:
                                self.assertTrue(row.blocking)
                                self.assertFalse(result.local_required_model_complete)
                                self.assertEqual(result.state, "SYNTHETIC_HOLD")

    def test_old_shadow_is_required_and_not_replaced(self):
        for product in shadow.Product:
            for phase in shadow.Phase:
                ctx = context(product, phase)
                data = self.fixture(ctx)
                result = self.resolve(ctx, (*data[:4], data[4][1:], data[5][1:]))
                self.assertEqual(result.state, "SYNTHETIC_HOLD")
                self.assertFalse(result.local_required_model_complete)
                self.assertEqual(result.shadow_blockers, ((data[4][0].role, "MISSING_EXACT_RECEIPT"),))
                self.assertEqual(tuple(row.role for row in result.rows if row.blocking), ("SEC_SOURCE_COVERAGE",))

    def test_real_views_hold_and_reject_synthetic_body(self):
        for product in shadow.Product:
            for phase in shadow.Phase:
                for arch in ("X64", "ARM64"):
                    ctx = context(product, phase, arch, shadow.Mode.REAL)
                    empty = ((), None, (), (), (), ())
                    result = self.resolve(ctx, empty)
                    self.assertEqual(result.state, "REAL_REVIEW_REQUIRED")
                    self.assertFalse(result.local_required_model_complete)
                    self.assertEqual(result.shadow_state, "REAL_REVIEW_REQUIRED")
                    for row in result.rows:
                        if row.scope is audit.Scope.CURRENT:
                            self.assertIs(row.status, contract.Status.HOLD)
                            self.assertEqual(row.reason, "REAL_SCOPE_UNASSESSED")
                    synthetic = replace(ctx, shadow=replace(ctx.shadow, mode=shadow.Mode.SYNTHETIC))
                    m, plan, pins, bodies, sp, sb = self.fixture(synthetic)
                    for data in (
                        (m, plan, (), (), (), ()),
                        ((), None, pins, bodies, (), ()),
                        ((), None, (), (), sp, sb),
                    ):
                        with self.assertRaises(contract.Refusal):
                            self.resolve(ctx, data)

    def test_conditional_requires_exact_applicability_proof(self):
        ctx = context()
        data = self.fixture(ctx)
        for role in ("ACCOUNT_SERVICE_FEATURE", "ADS_NOTIFICATIONS_FEATURE", "BUNDLE_CONSISTENCY"):
            with self.subTest(role=role):
                target = self.by_role[role]
                method = next(p.method_sha256 for p in data[2] if p.role == role)
                absence = content_obj(ctx, target, method, "PROVEN_ABSENT")
                result = self.resolve(ctx, self.replace_body(data, role, contract.canonical(absence)))
                self.assertFalse(result.local_required_model_complete)
                self.assertEqual(tuple(r.role for r in result.rows if r.blocking), ("SEC_SOURCE_COVERAGE",))
                self.assertIs(self.row(result, role).status, contract.Status.NOT_APPLICABLE)
                absence["checks"][target.absence[0]] = "FAIL"
                result = self.resolve(ctx, self.replace_body(data, role, contract.canonical(absence)))
                self.assertIs(self.row(result, role).status, contract.Status.HOLD)
                self.assertEqual(self.row(result, role).reason, "ABSENCE_NOT_PROVEN")
                self.assertFalse(result.local_required_model_complete)
                del absence["checks"][target.absence[0]]
                with self.assertRaises(contract.Refusal):
                    self.resolve(ctx, self.replace_body(data, role, contract.canonical(absence)))
                unknown = content_obj(ctx, target, method, "UNASSESSED")
                result = self.resolve(ctx, self.replace_body(data, role, contract.canonical(unknown)))
                self.assertEqual(self.row(result, role).reason, "APPLICABILITY_UNASSESSED")

    def test_content_check_status_precedence_and_no_false_na(self):
        ctx = context()
        data = self.fixture(ctx)
        for role in ("MANIFEST_SCHEMA", "LISTING_HUMAN_REVIEW", "OPTIONAL_ACCESSIBILITY_TOOL"):
            target = self.by_role[role]
            for state in ("FAIL", "HOLD", "UNASSESSED"):
                obj = self.current_content(data, role)
                obj["checks"][target.checks[0]] = state
                result = self.resolve(ctx, self.replace_body(data, role, contract.canonical(obj)))
                row = self.row(result, role)
                self.assertIs(row.status, contract.Status(state))
                self.assertEqual(row.blocking, role != "OPTIONAL_ACCESSIBILITY_TOOL" or state == "FAIL")
                if state == "FAIL":
                    self.assertEqual(result.state, "SYNTHETIC_FAIL")
                    self.assertFalse(result.local_required_model_complete)
                obj["checks"][target.checks[0]] = "NOT_APPLICABLE"
                with self.assertRaises(contract.Refusal):
                    self.resolve(ctx, self.replace_body(data, role, contract.canonical(obj)))
            obj = self.current_content(data, role)
            obj["applicability"] = "PROVEN_ABSENT"
            obj["checks"] = {}
            with self.assertRaises(contract.Refusal):
                self.resolve(ctx, self.replace_body(data, role, contract.canonical(obj)))

        # Hardware remains one required row, with a closed typed synthetic
        # Direct3D subrelation. A generic older PASS cannot prove it.
        role = "HARDWARE_OS_SCOPE"
        legacy = self.current_content(data, role)
        legacy["schema"] = audit.CONTENT_SCHEMA
        del legacy["graphics"]
        result = self.resolve(ctx, self.replace_body(data, role, contract.canonical(legacy)))
        self.assertIs(self.row(result, role).status, contract.Status.HOLD)
        self.assertEqual(self.row(result, role).reason, "GRAPHICS_LEGACY_FACTS_ABSENT")

        for value, expected in (
            (graphics_absent(), "PASS"),
            (graphics_absent() | {"runtimeFeatureCensus": "HOLD"}, "HOLD"),
            (graphics_absent() | {"hardwareFeature": "9_1"}, "FAIL"),
            (graphics_absent() | {"sourceFeatureCensus": "NOT_APPLICABLE"}, "FAIL"),
            (graphics_absent() | {"applicability": "UNASSESSED"}, "HOLD"),
            (graphics_applicable(), "PASS"),
            (graphics_applicable() | {"hardwareFeature": "10_1"}, "FAIL"),
            (graphics_applicable() | {"hardwareFeature": "UNASSESSED"}, "HOLD"),
            (graphics_applicable() | {"providerExplicit": "HOLD"}, "HOLD"),
            (graphics_applicable() | {"provider": "WARP_D3D"}, "PASS"),
            (graphics_applicable() | {"provider": "WARP_D3D", "warpFeature": "NONE"}, "FAIL"),
            (graphics_applicable() | {"provider": "WARP_D3D", "hardwareFeature": "NONE"}, "FAIL"),
            (
                graphics_applicable()
                | {"provider": "WARP_D3D", "hardwareFeature": "NONE", "requirementsMessage": "PASS"},
                "PASS",
            ),
            (
                graphics_applicable()
                | {"provider": "CPU_ONLY", "requirementsMessage": "PASS", "cpuFallbackParity": "PASS"},
                "PASS",
            ),
            (graphics_applicable() | {"provider": "CPU_ONLY", "requirementsMessage": "PASS"}, "FAIL"),
            (graphics_applicable() | {"provider": "GRACEFUL_REFUSAL", "requirementsMessage": "PASS"}, "PASS"),
            (graphics_applicable() | {"oldFeatureRetirement": "UNASSESSED"}, "HOLD"),
            (graphics_applicable() | {"oldFeatureProvider": "WARP_D3D"}, "FAIL"),
            (
                graphics_applicable()
                | {
                    "oldFeatureScenario": "RENDERED_D3D",
                    "oldFeatureProvider": "HARDWARE_D3D",
                    "oldFeatureOutput": "PASS",
                },
                "FAIL",
            ),
            (
                graphics_applicable()
                | {
                    "declaredMinFeature": "9_1",
                    "oldFeatureScenario": "RENDERED_D3D",
                    "oldFeatureProvider": "WARP_D3D",
                    "oldFeatureOutput": "PASS",
                    "oldFeatureMessage": "NOT_APPLICABLE",
                },
                "PASS",
            ),
            (
                graphics_applicable()
                | {"oldFeatureScenario": "CPU_FALLBACK", "oldFeatureProvider": "CPU_ONLY", "oldFeatureOutput": "PASS"},
                "PASS",
            ),
            (
                graphics_applicable()
                | {"oldFeatureScenario": "CPU_FALLBACK", "oldFeatureProvider": "CPU_ONLY", "oldFeatureOutput": "HOLD"},
                "HOLD",
            ),
            (graphics_applicable() | {"oldFeatureMessage": "FAIL"}, "FAIL"),
        ):
            with self.subTest(graphics=value["applicability"], expected=expected):
                obj = self.current_content(data, role)
                obj["graphics"] = value
                result = self.resolve(ctx, self.replace_body(data, role, contract.canonical(obj)))
                self.assertIs(self.row(result, role).status, contract.Status(expected))
        obj = self.current_content(data, role)
        obj["graphics"] = graphics_applicable() | {"untrusted": "PASS"}
        with self.assertRaises(contract.Refusal):
            self.resolve(ctx, self.replace_body(data, role, contract.canonical(obj)))
        obj = self.current_content(data, "MANIFEST_SCHEMA")
        obj["graphics"] = graphics_absent()
        obj["schema"] = audit.GRAPHICS_SCHEMA
        with self.assertRaises(contract.Refusal):
            self.resolve(ctx, self.replace_body(data, "MANIFEST_SCHEMA", contract.canonical(obj)))
        obj = self.current_content(data, role)
        obj["graphics"] = graphics_applicable() | {"oldFeatureRetirement": "HOLD"}
        obj["checks"][self.by_role[role].checks[0]] = "FAIL"
        result = self.resolve(ctx, self.replace_body(data, role, contract.canonical(obj)))
        self.assertIs(self.row(result, role).status, contract.Status.FAIL)

    def test_content_context_field_repin_refusals(self):
        ctx = context()
        data = self.fixture(ctx)
        role = "MANIFEST_SCHEMA"
        for field in contract.context_dict(ctx):
            obj = self.current_content(data, role)
            obj["context"][field] = "foreign"
            with self.subTest(field=field), self.assertRaises(contract.Refusal):
                self.resolve(ctx, self.replace_body(data, role, contract.canonical(obj)))
        for field in ("schema", "method_sha256", "origin", "role"):
            obj = self.current_content(data, role)
            obj[field] = "foreign"
            with self.subTest(field=field), self.assertRaises(contract.Refusal):
                self.resolve(ctx, self.replace_body(data, role, contract.canonical(obj)))

    def test_receipt_grammar_refuses_even_coherently_repinned(self):
        ctx = context()
        data = self.fixture(ctx)
        role = "MANIFEST_SCHEMA"
        raw = next(entry.raw for entry in data[3] if entry.role == role)
        directed = (
            raw[:-1],
            raw + b"\n",
            raw.replace(b'"role":', b'"role": ', 1),
            raw.replace(b'"schema":', b'"schema":"x","schema":', 1),
            raw.replace(b'"PASS"', b"1", 1),
            raw.replace(b'"PASS"', b"true", 1),
            raw.replace(b'"PASS"', b"[]", 1),
            raw.replace(b'"PASS"', b'{"a":{"b":{}}}', 1),
            raw.replace(b'"PASS"', b'"P\\u0041SS"', 1),
            raw.replace(b'"PASS"', b"null", 1),
            raw[:-2] + b',"extra":"x"}\n',
        )
        self.assertEqual(len(set(directed)), len(directed))
        for candidate in directed:
            with self.assertRaises(contract.Refusal):
                self.resolve(ctx, self.replace_body(data, role, candidate))

    def test_method_plan_and_body_authority(self):
        ctx = context()
        data = self.fixture(ctx)
        m, plan, p, b, sp, sb = data
        for methods, expected in (
            (m[:-1], plan),
            (tuple(reversed(m)), plan),
            ((m[0],) + m[:-1], plan),
            ((replace(m[0], method_sha256=hashed("foreign")),) + m[1:], plan),
            (m, hashed("foreign")),
            (m, None),
        ):
            with self.assertRaises(contract.Refusal):
                self.resolve(ctx, (methods, expected, p, b, sp, sb))
        role = p[0].role
        raw = b[0].raw
        with self.assertRaises(contract.Refusal):
            self.resolve(ctx, self.replace_body(data, role, raw, hashed("foreign-method")))
        for pins, bodies in (
            ((p[0],) + p, b),
            (p, (b[0],) + b),
            (p[1:], b),
            ((replace(p[0], bytes=True),) + p[1:], b),
            ((replace(p[0], bytes=p[0].bytes + 1),) + p[1:], b),
            ((replace(p[0], sha256=hashed("wrong")),) + p[1:], b),
            (p, (replace(b[0], raw=b[0].raw + b"x"),) + b[1:]),
        ):
            with self.assertRaises(contract.Refusal):
                self.resolve(ctx, (m, plan, pins, bodies, sp, sb))

    def test_future_foreign_and_server_receipts_are_forbidden(self):
        ctx = context(phase=shadow.Phase.PREPACK)
        data = self.fixture(ctx)
        for role in (
            "STORE_SERVER_CERTIFICATION",
            "STORE_REAL_ENTITLEMENT",
            "ZIP_ARCHIVE_BEHAVIOR",
            "RAM_MEMORY_BEHAVIOR",
        ):
            selected = self.by_role[role]
            if selected.producer == "EXTERNAL":
                raw = b"{}\n"
            else:
                raw = contract.canonical(content_obj(ctx, selected, hashed("foreign")))
            pin, body = evidence_pair(role, hashed("foreign"), raw)
            with self.assertRaises(contract.Refusal):
                self.resolve(ctx, (*data[:2], data[2] + (pin,), data[3] + (body,), *data[4:]))

    def test_policy_context_mutation_refusal(self):
        ctx = context()
        data = self.fixture(ctx)
        for candidate in (
            self.policy_raw[:-1],
            self.policy_raw + b"\n",
            self.policy_raw.replace(b"PRIVATE_TEST", b"PRIVATE_TESX", 1),
        ):
            with self.assertRaises(contract.Refusal):
                audit.resolve_audit(ctx, candidate, *data)
        for candidate in (
            replace(ctx, policy_sha256=hashed("wrong")),
            replace(ctx, payload_sha256=hashed("wrong")),
            replace(ctx, artifact_sha256="UNPRODUCED"),
            replace(ctx, arch="X86"),
            replace(ctx, os_profile="WIN11_ARM64"),
            replace(ctx, shadow=replace(ctx.shadow, commit="1" * 64)),
        ):
            with self.assertRaises(contract.Refusal):
                self.resolve(candidate, data)

    def test_security_delegate_binding_and_no_content_substitute(self):
        ctx = context()
        data = self.fixture(ctx)
        role = "SEC_SOURCE_COVERAGE"
        pin = next(p for p in data[2] if p.role == role)
        bad = contract.canonical(content_obj(ctx, self.by_role[role], pin.method_sha256))
        with self.assertRaises(contract.Refusal):
            self.resolve(ctx, self.replace_body(data, role, bad))
        decision = contract.EvidenceDecision(
            role, contract.Status.PASS, "FIXTURE", contract.context_sha256(ctx), pin.method_sha256, pin.sha256
        )
        contract.check_decision(ctx, pin, decision)
        for kw in (
            {"role": "SEC_SAC"},
            {"status": "PASS"},
            {"reason": "external path"},
            {"context_sha256": hashed("wrong")},
            {"method_sha256": hashed("wrong")},
            {"evidence_sha256": hashed("wrong")},
        ):
            with self.assertRaises(contract.Refusal):
                contract.check_decision(ctx, pin, replace(decision, **kw))


if __name__ == "__main__":
    unittest.main()
