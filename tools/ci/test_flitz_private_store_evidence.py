"""Original synthetic-only tests of the common private Store evidence resolver."""

import unittest
from dataclasses import replace
from hashlib import sha256

from flitz_private_store_evidence import (
    COMMON,
    MAX_RECEIPT_BYTES,
    MAX_TOTAL_BYTES,
    PRIVATE_TEST,
    PRODUCT_ROLES,
    READBACK,
    Context,
    Mode,
    Outcome,
    Phase,
    Product,
    ReceiptBody,
    ReceiptPin,
    Refusal,
    canonical,
    required_roles,
    resolve,
    synthetic_object,
)


def context(product=Product.ZIP, phase=Phase.PREPACK, mode=Mode.SYNTHETIC):
    width = 64 if product is Product.RAM else 40
    return Context(product, phase, mode, "1" * width, "2" * width, "3" * 64, "4" * 64, "synthetic-fixed")


def bound(role, raw):
    return ReceiptPin(role, len(raw), sha256(raw).hexdigest()), ReceiptBody(role, raw)


def fixture(ctx, outcomes=None, omit=()):
    outcomes = {} if outcomes is None else outcomes
    pairs = [
        bound(role, canonical(synthetic_object(ctx, role, outcomes.get(role, Outcome.OBSERVED))))
        for role in required_roles(ctx.product, ctx.phase)
        if role not in omit
    ]
    return tuple(p for p, _ in pairs), tuple(b for _, b in pairs)


class EvidenceTests(unittest.TestCase):
    def assert_no_authority(self, result):
        self.assertIs(result.package_ready, False)
        self.assertIs(result.package_created, False)
        self.assertIs(result.install_authorized, False)
        self.assertIs(result.rights_assessed, False)
        self.assertIs(result.signing_authorized, False)
        self.assertIs(result.submission_authorized, False)

    def test_exact_common_roster_and_product_views(self):
        # Preserve the prior string-enum wire, display, identity and type behavior.
        for kind, values in (
            (Product, ("FlitzZip", "FlitzFS", "FlitzRAM")),
            (Phase, ("PREPACK", "READBACK", "PRIVATE_TEST")),
            (Mode, ("SYNTHETIC_CONTROL", "REAL_ADAPTER_REQUIRED")),
            (Outcome, ("OBSERVED", "HOLD", "UNASSESSED")),
        ):
            self.assertEqual(tuple(member.value for member in kind), values)
            for member, value in zip(kind, values, strict=True):
                self.assertIs(type(member), kind)
                self.assertIsInstance(member, str)
                self.assertIs(kind(value), member)
                self.assertEqual(member, value)
                self.assertEqual(hash(member), hash(value))
                self.assertEqual(canonical(member), canonical(value))
                display = f"{kind.__name__}.{member.name}"
                self.assertEqual(str(member), display)
                self.assertEqual(format(member, ">24"), format(display, ">24"))
        self.assertEqual(len(COMMON), 12)
        self.assertEqual(len(PRODUCT_ROLES), 3)
        self.assertEqual(len(READBACK), 3)
        self.assertEqual(len(PRIVATE_TEST), 5)
        for product in Product:
            for phase, count in zip(Phase, (14, 17, 22), strict=True):
                roles = required_roles(product, phase)
                self.assertEqual(len(roles), count)
                self.assertEqual(len(set(roles)), count)
                self.assertEqual(roles[:12], COMMON)
                self.assertEqual(roles[12:14], PRODUCT_ROLES[product])
                for foreign in Product:
                    if foreign is not product:
                        self.assertTrue(set(roles).isdisjoint(PRODUCT_ROLES[foreign]))

    def test_all_nine_complete_synthetic_cases_never_ready(self):
        for product in Product:
            for phase in Phase:
                ctx = context(product, phase)
                pins, bodies = fixture(ctx)
                for ps, bs in ((pins, bodies), (pins[::-1], bodies[::-1])):
                    result = resolve(ctx, ps, bs)
                    self.assertEqual(result.state, "SYNTHETIC_EVIDENCE_MODEL_ONLY")
                    self.assertEqual(result.observed, required_roles(product, phase))
                    self.assertEqual(result.blockers, ())
                    self.assert_no_authority(result)

    def test_each_missing_role_and_pin_stays_required(self):
        for product in Product:
            for phase in Phase:
                ctx = context(product, phase)
                roles = required_roles(product, phase)
                for role in roles:
                    pins, bodies = fixture(ctx, omit=(role,))
                    for p in (pins, pins + (bound(role, canonical(synthetic_object(ctx, role, Outcome.OBSERVED)))[0],)):
                        result = resolve(ctx, p, bodies)
                        self.assertEqual(result.blockers, ((role, "MISSING_EXACT_RECEIPT"),))
                        self.assertEqual(result.state, "SYNTHETIC_HOLD")
                        self.assert_no_authority(result)

    def test_each_hold_and_unassessed_role_never_clears(self):
        for product in Product:
            for phase in Phase:
                ctx = context(product, phase)
                for role in required_roles(product, phase):
                    for outcome in (Outcome.HOLD, Outcome.UNASSESSED):
                        pins, bodies = fixture(ctx, {role: outcome})
                        result = resolve(ctx, pins, bodies)
                        self.assertEqual(result.blockers, ((role, outcome.value),))
                        self.assert_no_authority(result)

    def test_real_route_always_explicit_hold_and_no_synthetic_bypass(self):
        for product in Product:
            for phase in Phase:
                ctx = context(product, phase, Mode.REAL)
                result = resolve(ctx, (), ())
                self.assertEqual(result.state, "REAL_REVIEW_REQUIRED")
                self.assertEqual(result.observed, ())
                self.assertEqual(result.blockers, tuple((r, "REAL_SCOPE_UNASSESSED") for r in result.roles))
                self.assert_no_authority(result)
                p, b = fixture(context(product, phase))
                with self.assertRaisesRegex(Refusal, "^REAL_ADAPTER_UNAVAILABLE$"):
                    resolve(ctx, p, b)

    def test_cross_product_phase_and_transaction_refusal(self):
        initial = context()
        role = COMMON[0]
        obj = synthetic_object(initial, role, Outcome.OBSERVED)
        p, b = bound(role, canonical(obj))
        for foreign in (
            context(Product.FS),
            context(Product.RAM),
            context(phase=Phase.READBACK),
            replace(initial, transaction="synthetic-other"),
            replace(initial, commit="9" * 40),
            replace(initial, tree="9" * 40),
            replace(initial, actor_sha256="9" * 64),
            replace(initial, plan_sha256="9" * 64),
        ):
            with self.assertRaisesRegex(Refusal, "^RECEIPT_CONTEXT_OR_SCHEMA$"):
                resolve(foreign, (p,), (b,))

    def test_wrong_role_with_same_body_pin_is_not_admitted(self):
        ctx = context()
        first, second = COMMON[:2]
        p, b = bound(second, canonical(synthetic_object(ctx, first, Outcome.OBSERVED)))
        with self.assertRaisesRegex(Refusal, "^RECEIPT_CONTEXT_OR_SCHEMA$"):
            resolve(ctx, (p,), (b,))

    def test_duplicate_foreign_unbound_and_wrong_receipt_pin(self):
        ctx = context()
        p, b = fixture(ctx)
        with self.assertRaisesRegex(Refusal, "^PIN_DUPLICATE$"):
            resolve(ctx, (p[0], p[0]), (b[0],))
        with self.assertRaisesRegex(Refusal, "^BODY_AUTHORITY$"):
            resolve(ctx, (p[0],), (b[0], b[0]))
        with self.assertRaisesRegex(Refusal, "^PIN_ROLE$"):
            resolve(ctx, (replace(p[0], role="FS_LOCAL_PROVIDER_RIGHTS"),), ())
        with self.assertRaisesRegex(Refusal, "^BODY_AUTHORITY$"):
            resolve(ctx, (), (b[0],))
        for pin in (replace(p[0], bytes=p[0].bytes + 1), replace(p[0], sha256="0" * 64)):
            with self.assertRaisesRegex(Refusal, "^RECEIPT_PIN$"):
                resolve(ctx, (pin,), (b[0],))

    def test_closed_receipt_schema_and_canonical_encoding(self):
        ctx = context()
        role = COMMON[0]
        good = synthetic_object(ctx, role, Outcome.OBSERVED)
        raw = canonical(good)
        variants = [
            (raw.replace(b'"installed":false', b'"installed":true'), "RECEIPT_CONTEXT_OR_SCHEMA"),
            (raw.replace(b'"rights":"UNASSESSED"', b'"rights":"APPROVED"'), "RECEIPT_CONTEXT_OR_SCHEMA"),
            (raw.replace(b'"installed":false', b'"installed":0'), "RECEIPT_NUMBER"),
            (raw.replace(b'"installed":false', b'"installed":0.0'), "RECEIPT_NUMBER"),
            (raw.replace(b'"origin":', b'"origin":"duplicate","origin":'), "RECEIPT_DUPLICATE"),
            (raw.replace(b'"origin":', b'"extra":false,"origin":'), "RECEIPT_CONTEXT_OR_SCHEMA"),
            (raw.replace(b'"origin":', b'"extra":[],"origin":'), "RECEIPT_ARRAY"),
            (raw.replace(b'"context":{', b'"context":{"extra":{},'), "RECEIPT_DEPTH"),
            (raw.replace(b'"FlitzZip"', b'"Flitz\x5cu005aip"'), "RECEIPT_ESCAPE"),
            (raw.replace(b'":', b'": ', 1), "RECEIPT_CONTEXT_OR_SCHEMA"),
            (raw[:-1], "RECEIPT_ASCII"),
            (raw[:-1] + b"\r\n", "RECEIPT_ASCII"),
            (raw[:-1] + b"\x00\n", "RECEIPT_ASCII"),
            (raw.replace(b'"OBSERVED"', b'"PASS"'), "RECEIPT_OUTCOME"),
            (b'{"x":}\n', "RECEIPT_PARSE"),
        ]
        for body, code in variants:
            self.assertNotEqual(body, raw)
            p, b = bound(role, body)
            with self.assertRaisesRegex(Refusal, f"^{code}$"):
                resolve(ctx, (p,), (b,))

    def test_context_native_format_and_synthetic_domain(self):
        ctx = context()
        controls = [
            (replace(ctx, product="FlitzZip"), "CONTEXT_ENUM"),
            (replace(ctx, phase="PREPACK"), "CONTEXT_ENUM"),
            (replace(ctx, mode="SYNTHETIC_CONTROL"), "CONTEXT_ENUM"),
            (replace(ctx, commit="1" * 64), "CONTEXT_NATIVE"),
            (replace(context(Product.RAM), tree="2" * 40), "CONTEXT_NATIVE"),
            (replace(ctx, actor_sha256="G" * 64), "CONTEXT_ACTOR"),
            (replace(ctx, transaction="synthetic-../external"), "CONTEXT_TRANSACTION"),
            (replace(ctx, transaction="real-context"), "CONTEXT_SYNTHETIC"),
        ]
        for foreign, code in controls:
            with self.assertRaisesRegex(Refusal, f"^{code}$"):
                resolve(foreign, (), ())

    def test_roster_and_body_caps_before_receipt_parse(self):
        ctx = context(phase=Phase.PRIVATE_TEST)
        role = COMMON[0]
        p, b = bound(role, b"x" * (MAX_RECEIPT_BYTES + 1))
        with self.assertRaisesRegex(Refusal, "^PIN_EXTENT$"):
            resolve(ctx, (p,), ())
        with self.assertRaisesRegex(Refusal, "^BODY_EXTENT$"):
            resolve(ctx, (replace(p, bytes=1),), (b,))
        with self.assertRaisesRegex(Refusal, "^PIN_EXTENT$"):
            resolve(ctx, (replace(p, bytes=True),), ())
        count = MAX_TOTAL_BYTES // MAX_RECEIPT_BYTES + 1
        pairs = [bound(r, b"x" * MAX_RECEIPT_BYTES) for r in required_roles(ctx.product, ctx.phase)[:count]]
        self.assertEqual(len(pairs), count)
        with self.assertRaisesRegex(Refusal, "^BODY_AGGREGATE$"):
            resolve(ctx, tuple(p for p, _ in pairs), tuple(b for _, b in pairs))
        with self.assertRaisesRegex(Refusal, "^ROSTER_TYPE$"):
            resolve(ctx, [], ())
        with self.assertRaisesRegex(Refusal, "^ROSTER_CAP$"):
            resolve(ctx, (pairs[0][0],) * (len(required_roles(ctx.product, ctx.phase)) + 1), ())


if __name__ == "__main__":
    unittest.main()
