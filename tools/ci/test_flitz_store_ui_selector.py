"""Original bounded synthetic UI selector and apartment controls."""

from __future__ import annotations

import unittest
from dataclasses import fields, replace

import flitz_private_store_evidence as shadow
import flitz_store_audit_contract as contract
import flitz_store_ui_selector as ui


def audit_context(
    product: shadow.Product = shadow.Product.ZIP,
    arch: str = "X64",
    phase: shadow.Phase = shadow.Phase.PRIVATE_TEST,
    mode: shadow.Mode = shadow.Mode.SYNTHETIC,
) -> contract.AuditContext:
    width = 64 if product is shadow.Product.RAM else 40
    source = shadow.Context(product, phase, mode, "1" * width, "2" * width, "3" * 64, "4" * 64, "synthetic-ui-r1")
    artifact = "UNPRODUCED" if phase is shadow.Phase.PREPACK else "7" * 64
    return contract.AuditContext(source, "5" * 64, "6" * 64, artifact, arch, "WIN11_" + arch)


def window(ctx: contract.AuditContext, generation: int = 1) -> ui.WindowScope:
    return ui.WindowScope(
        contract.context_sha256(ctx),
        "8" * 64,
        "9" * 64,
        "a" * 64,
        123,
        456,
        generation,
        generation + 10,
        generation + 20,
        789,
        generation + 30,
    )


def element(
    w: ui.WindowScope,
    ordinal: int,
    parent: int | None,
    name: str,
    control: ui.Control,
    patterns: tuple[ui.Pattern, ...] = (),
) -> ui.Element:
    return ui.Element(
        ordinal,
        parent,
        w.pid,
        w.hwnd if ordinal == 0 else None,
        (42, ordinal),
        name,
        control,
        patterns,
        True,
        False,
    )


def snapshot(w: ui.WindowScope, sample: int) -> ui.Snapshot:
    return ui.Snapshot(
        w,
        sample,
        (
            element(w, 0, None, "", ui.Control.WINDOW),
            element(w, 1, 0, "Left", ui.Control.PANE),
            element(w, 2, 0, "Right", ui.Control.PANE),
            element(w, 3, 1, "Do", ui.Control.BUTTON, (ui.Pattern.INVOKE,)),
            element(w, 4, 2, "Do", ui.Control.BUTTON, (ui.Pattern.INVOKE,)),
            element(w, 5, 2, "", ui.Control.TEXT),
        ),
        True,
        True,
    )


def lifecycle(w: ui.WindowScope) -> ui.Lifecycle:
    steps = tuple(
        ui.LifecycleStep(phase, w.origin_thread, w.apartment_generation, w.worker_generation, w.capture_generation)
        for phase in ui.Phase
    )
    return ui.Lifecycle(w, steps, True, True, True, True, True, True, True, True, True)


def selector(w: ui.WindowScope, evidence: ui.Evidence, branch: str = "Left") -> ui.SelectorRequest:
    return ui.SelectorRequest(
        w,
        (ui.Step(branch, ui.Control.PANE), ui.Step("Do", ui.Control.BUTTON)),
        ui.Pattern.INVOKE,
        ui.snapshot_sha256(evidence.before),
        ui.snapshot_sha256(evidence.after),
        ui.lifecycle_sha256(evidence.lifecycle),
    )


def fixture(ctx: contract.AuditContext | None = None, generation: int = 1):
    if ctx is None:
        ctx = audit_context()
    w = window(ctx, generation)
    evidence = ui.Evidence(snapshot(w, 1), snapshot(w, 2), lifecycle(w))
    return ctx, selector(w, evidence), evidence


def replace_row(snap: ui.Snapshot, selected_ordinal: int, **changes) -> ui.Snapshot:
    rows = tuple(replace(row, **changes) if i == selected_ordinal else row for i, row in enumerate(snap.rows))
    return replace(snap, rows=rows)


class UiSelectorTests(unittest.TestCase):
    def assert_hold(self, result, reason):
        self.assertIs(result.state, ui.Outcome.HOLD)
        self.assertEqual(result.reason, reason)
        self.assertEqual((result.before_rows, result.after_rows, result.selector_depth), (0, 0, 0))
        self.assert_no_authority(result)

    def assert_no_authority(self, result):
        for name in (
            "actual_ui_authority",
            "action_authorized",
            "keyboard_assessed",
            "narrator_assessed",
            "accessibility_certified",
            "package_authorized",
            "store_certified",
        ):
            self.assertIs(getattr(result, name), False)

    def test_exact_three_products_two_arches_two_generations(self):
        for product in shadow.Product:
            for arch in ("X64", "ARM64"):
                for generation in (1, 2):
                    with self.subTest(product=product, arch=arch, generation=generation):
                        ctx, request, evidence = fixture(audit_context(product, arch), generation)
                        result = ui.resolve(ctx, request, evidence)
                        self.assertIs(result.state, ui.Outcome.SYNTHETIC_SELECTOR_RELATION)
                        self.assertEqual((result.before_rows, result.after_rows, result.selector_depth), (6, 6, 2))
                        self.assert_no_authority(result)

    def test_sibling_paths_not_global_automation_id(self):
        ctx, request, evidence = fixture()
        other = selector(request.window, evidence, "Right")
        self.assertEqual(ui.selected_element(evidence.before, request).runtime_id, (42, 3))
        self.assertEqual(ui.selected_element(evidence.before, other).runtime_id, (42, 4))
        for chosen in (request, other):
            self.assertIs(ui.resolve(ctx, chosen, evidence).state, ui.Outcome.SYNTHETIC_SELECTOR_RELATION)
        global_id = replace(request, steps=(ui.Step("Do", ui.Control.BUTTON),))
        with self.assertRaisesRegex(ui.Refusal, "UI_SELECTOR_MISSING_OR_AMBIGUOUS"):
            ui.resolve(ctx, global_id, evidence)

    def test_context_real_phase_and_missing_hold(self):
        ctx, request, evidence = fixture()
        self.assert_hold(ui.resolve(ctx, None, None), "UI_EVIDENCE_UNASSESSED")
        self.assert_hold(ui.resolve(ctx, request, None), "UI_EVIDENCE_UNASSESSED")
        real = audit_context(mode=shadow.Mode.REAL)
        self.assert_hold(ui.resolve(real, None, None), "UI_REAL_UNASSESSED")
        with self.assertRaisesRegex(ui.Refusal, "UI_REAL_ADAPTER_REQUIRED"):
            ui.resolve(real, request, evidence)
        for phase in (shadow.Phase.PREPACK, shadow.Phase.READBACK):
            early = audit_context(phase=phase)
            self.assert_hold(ui.resolve(early, None, None), "UI_PHASE_UNASSESSED")
            with self.assertRaisesRegex(ui.Refusal, "UI_PHASE_UNADMITTED"):
                ui.resolve(early, request, evidence)
        with self.assertRaisesRegex(ui.Refusal, "UI_CONTEXT_BINDING"):
            ui.resolve(audit_context(shadow.Product.FS), request, evidence)
        with self.assertRaisesRegex(ui.Refusal, "UI_AUDIT_CONTEXT"):
            ui.resolve(object(), request, evidence)

    def test_exact_window_lifetime_fields(self):
        ctx, request, evidence = fixture()
        variants = {
            "launch_sha256": "b" * 64,
            "desktop_sha256": "c" * 64,
            "process_birth_sha256": "d" * 64,
            "pid": 124,
            "hwnd": 457,
            "root_generation": 2,
            "capture_generation": 12,
            "apartment_generation": 22,
            "origin_thread": 790,
            "worker_generation": 32,
            "context_sha256": "e" * 64,
        }
        for field, value in variants.items():
            w = replace(request.window, **{field: value})
            # Rebuild an internally consistent foreign snapshot, not merely a bad pin.
            changed = replace(evidence, after=snapshot(w, 2))
            pinned = replace(request, after_sha256=ui.snapshot_sha256(changed.after))
            with self.subTest(field=field), self.assertRaisesRegex(ui.Refusal, "UI_FOREIGN_WINDOW"):
                ui.resolve(ctx, pinned, changed)

    def test_snapshot_root_parent_runtime_and_sibling_refusals(self):
        _, request, evidence = fixture()
        s = evidence.before
        directed = (
            (replace_row(s, 4, parent=1, control=ui.Control.EDIT), "UI_DUPLICATE_SIBLING_ID"),
            (replace_row(s, 4, runtime_id=(42, 3)), "UI_DUPLICATE_RUNTIME_ID"),
            (replace_row(s, 3, parent=3), "UI_PARENT"),
            (replace_row(s, 3, parent=None), "UI_PARENT"),
            (replace_row(s, 3, parent=True), "UI_PARENT"),
            (replace_row(s, 3, pid=999), "UI_FOREIGN_PID"),
            (replace_row(s, 0, hwnd=request.window.hwnd + 1), "UI_ROOT"),
            (replace_row(s, 0, control=ui.Control.PANE), "UI_ROOT"),
            (replace_row(s, 1, ordinal=True), "UI_ROW_ORDER"),
            (replace(s, complete=False), "UI_INCOMPLETE_TREE"),
            (replace(s, unique_owned_root=False), "UI_INCOMPLETE_TREE"),
            (replace(s, complete=1), "UI_COMPLETENESS"),
            (replace(s, sample=True), "UI_SAMPLE"),
        )
        for candidate, code in directed:
            with self.subTest(code=code), self.assertRaisesRegex(ui.Refusal, code):
                ui.snapshot_sha256(candidate)

    def test_closed_tree_type_and_resource_bounds(self):
        _, request, evidence = fixture()
        s = evidence.before
        w = request.window
        excessive_rows = tuple(
            element(w, i, 0 if i else None, "", ui.Control.WINDOW if i == 0 else ui.Control.TEXT)
            for i in range(ui.MAX_ROWS + 1)
        )
        excessive_depth = tuple(
            element(w, i, i - 1 if i else None, "", ui.Control.WINDOW if i == 0 else ui.Control.PANE)
            for i in range(ui.MAX_DEPTH + 2)
        )
        excessive_children = tuple(
            element(w, i, 0 if i else None, "", ui.Control.WINDOW if i == 0 else ui.Control.TEXT)
            for i in range(ui.MAX_CHILDREN + 2)
        )
        cases = (
            (replace(s, rows=excessive_rows), "UI_ROW_CAP"),
            (replace(s, rows=excessive_depth), "UI_DEPTH_CAP"),
            (replace(s, rows=excessive_children), "UI_CHILD_CAP"),
            (replace(s, rows=list(s.rows)), "UI_ROW_CAP"),
            (replace_row(s, 3, runtime_id=tuple(range(17))), "UI_RUNTIME_ID"),
            (replace_row(s, 3, runtime_id=(True,)), "UI_RUNTIME_ID"),
            (replace_row(s, 3, runtime_id=(-(2**31) - 1,)), "UI_RUNTIME_ID"),
            (replace_row(s, 3, runtime_id=(2**31,)), "UI_RUNTIME_ID"),
            (replace_row(s, 3, automation_id="x" * 65), "UI_AUTOMATION_ID"),
            (replace_row(s, 3, automation_id="private value"), "UI_AUTOMATION_ID"),
            (replace_row(s, 3, control="BUTTON"), "UI_CONTROL"),
            (replace_row(s, 3, patterns=(ui.Pattern.INVOKE, ui.Pattern.INVOKE)), "UI_PATTERNS"),
            (replace_row(s, 3, patterns=(ui.Pattern.VALUE, ui.Pattern.INVOKE)), "UI_PATTERNS"),
            (replace_row(s, 3, patterns=("INVOKE",)), "UI_PATTERNS"),
            (replace_row(s, 3, enabled=1), "UI_ELEMENT_FLAG"),
            (replace_row(s, 3, hwnd=True), "UI_ELEMENT_HWND"),
        )
        for candidate, code in cases:
            with self.subTest(code=code), self.assertRaisesRegex(ui.Refusal, code):
                ui.snapshot_sha256(candidate)

    def test_inclusive_tree_geometry(self):
        ctx, request, evidence = fixture()
        w = request.window
        # Exact boundary: one root, 32 root children, remaining rows under
        # those children with no more than 32 children per parent.
        rows = [element(w, 0, None, "", ui.Control.WINDOW)]
        for ordinal in range(1, ui.MAX_ROWS):
            parent = 0 if ordinal <= ui.MAX_CHILDREN else 1 + (ordinal - ui.MAX_CHILDREN - 1) // ui.MAX_CHILDREN
            rows.append(element(w, ordinal, parent, "Node" + str(ordinal), ui.Control.PANE))
        max_snap = ui.Snapshot(w, 1, tuple(rows), True, True)
        tree = ui.checked_tree(max_snap)
        self.assertEqual(len(tree), 256)
        self.assertEqual(len(tree[0]), 32)
        self.assertEqual(len(ui.snapshot_sha256(max_snap)), 64)
        # Exact depth 12, separate from the wide boundary.
        deep = tuple(
            element(w, i, i - 1 if i else None, "Level" + str(i), ui.Control.WINDOW if i == 0 else ui.Control.PANE)
            for i in range(ui.MAX_DEPTH + 1)
        )
        deep = (*deep[:-1], replace(deep[-1], control=ui.Control.BUTTON, patterns=(ui.Pattern.INVOKE,)))
        before = ui.Snapshot(w, 1, deep, True, True)
        after = replace(before, sample=2)
        changed = ui.Evidence(before, after, evidence.lifecycle)
        steps = tuple(
            ui.Step("Level" + str(i), ui.Control.PANE if i < ui.MAX_DEPTH else ui.Control.BUTTON)
            for i in range(1, ui.MAX_DEPTH + 1)
        )
        repinned = replace(
            request, steps=steps, before_sha256=ui.snapshot_sha256(before), after_sha256=ui.snapshot_sha256(after)
        )
        result = ui.resolve(ctx, repinned, changed)
        self.assertIs(result.state, ui.Outcome.SYNTHETIC_SELECTOR_RELATION)
        self.assertEqual((result.before_rows, result.after_rows, result.selector_depth), (13, 13, 12))

    def test_selector_missing_control_pattern_disabled_offscreen(self):
        ctx, request, evidence = fixture()
        for steps, code in (
            ((ui.Step("", ui.Control.PANE),), "UI_AUTOMATION_ID"),
            ((ui.Step("Neither", ui.Control.PANE),), "UI_SELECTOR_MISSING_OR_AMBIGUOUS"),
            ((ui.Step("Left", ui.Control.EDIT),), "UI_SELECTOR_CONTROL"),
            ((ui.Step("Left", ui.Control.PANE), ui.Step("Do", ui.Control.EDIT)), "UI_SELECTOR_CONTROL"),
            ((ui.Step("Left", ui.Control.PANE),) * 13, "UI_SELECTOR_DEPTH"),
        ):
            with self.subTest(code=code), self.assertRaisesRegex(ui.Refusal, code):
                ui.resolve(ctx, replace(request, steps=steps), evidence)
        for changes in ({"enabled": False}, {"offscreen": True}, {"patterns": (ui.Pattern.VALUE,)}):
            changed = replace(evidence, after=replace_row(evidence.after, 3, **changes))
            repinned = replace(request, after_sha256=ui.snapshot_sha256(changed.after))
            with self.assertRaisesRegex(ui.Refusal, "UI_SELECTOR_UNAVAILABLE"):
                ui.resolve(ctx, repinned, changed)
        with self.assertRaisesRegex(ui.Refusal, "UI_SELECTOR_PATTERN"):
            ui.resolve(ctx, replace(request, pattern="INVOKE"), evidence)
        for ancestor in (0, 1):
            for changes in ({"enabled": False}, {"offscreen": True}):
                changed = replace(evidence, after=replace_row(evidence.after, ancestor, **changes))
                repinned = replace(request, after_sha256=ui.snapshot_sha256(changed.after))
                with self.assertRaisesRegex(ui.Refusal, "UI_SELECTOR_ANCESTOR"):
                    ui.resolve(ctx, repinned, changed)

    def test_exact_pins_before_after_lifecycle_and_sample(self):
        ctx, request, evidence = fixture()
        for name, code in (
            ("before_sha256", "UI_BEFORE_PIN"),
            ("after_sha256", "UI_AFTER_PIN"),
            ("lifecycle_sha256", "UI_LIFECYCLE_PIN"),
        ):
            with self.subTest(name=name), self.assertRaisesRegex(ui.Refusal, code):
                ui.resolve(ctx, replace(request, **{name: "f" * 64}), evidence)
        changed = replace(evidence, after=replace(evidence.after, sample=1))
        repinned = replace(request, after_sha256=ui.snapshot_sha256(changed.after))
        with self.assertRaisesRegex(ui.Refusal, "UI_SAMPLE_ORDER"):
            ui.resolve(ctx, repinned, changed)
        with self.assertRaisesRegex(ui.Refusal, "UI_RECEIPT_PIN"):
            ui.resolve(ctx, replace(request, before_sha256="secret value"), evidence)

    def test_lifecycle_order_origin_and_known_retirement(self):
        ctx, request, evidence = fixture()
        life = evidence.lifecycle
        for changes, code in (
            ({"steps": life.steps[:-1]}, "UI_LIFECYCLE_ROSTER"),
            ({"steps": (life.steps[1], life.steps[0], *life.steps[2:])}, "UI_LIFECYCLE_ORDER"),
            (
                {"steps": (*life.steps[:4], replace(life.steps[4], origin_thread=790), *life.steps[5:])},
                "UI_LIFECYCLE_FOREIGN_THREAD",
            ),
            (
                {"steps": (*life.steps[:4], replace(life.steps[4], apartment_generation=999), *life.steps[5:])},
                "UI_LIFECYCLE_FOREIGN_THREAD",
            ),
            (
                {"steps": (*life.steps[:4], replace(life.steps[4], worker_generation=999), *life.steps[5:])},
                "UI_LIFECYCLE_FOREIGN_THREAD",
            ),
            (
                {"steps": (*life.steps[:4], replace(life.steps[4], capture_generation=999), *life.steps[5:])},
                "UI_LIFECYCLE_FOREIGN_THREAD",
            ),
            ({"worker_retired": 1}, "UI_LIFECYCLE_FLAG"),
        ):
            with self.subTest(code=code), self.assertRaisesRegex(ui.Refusal, code):
                ui.lifecycle_sha256(replace(life, **changes))
        for field in (
            "mta",
            "windowless",
            "handlers_serial",
            "handler_generation_current",
            "handler_removed",
            "elements_released",
            "worker_retired",
        ):
            changed = replace(evidence, lifecycle=replace(life, **{field: False}))
            repinned = replace(request, lifecycle_sha256=ui.lifecycle_sha256(changed.lifecycle))
            reason = (
                "UI_APARTMENT_UNASSESSED"
                if field in ("mta", "windowless", "handlers_serial", "handler_generation_current")
                else "UI_RETIREMENT_UNKNOWN"
            )
            self.assert_hold(ui.resolve(ctx, repinned, changed), reason)

    def test_runtime_identity_reuse_and_comparison(self):
        ctx, request, evidence = fixture()
        changed = replace(evidence, after=replace_row(evidence.after, 3, runtime_id=(42, 99)))
        repinned = replace(request, after_sha256=ui.snapshot_sha256(changed.after))
        self.assert_hold(ui.resolve(ctx, repinned, changed), "UI_ELEMENT_IDENTITY_UNASSESSED")
        for field in ("compare_succeeded", "compare_same"):
            changed = replace(evidence, lifecycle=replace(evidence.lifecycle, **{field: False}))
            repinned = replace(request, lifecycle_sha256=ui.lifecycle_sha256(changed.lifecycle))
            self.assert_hold(ui.resolve(ctx, repinned, changed), "UI_ELEMENT_IDENTITY_UNASSESSED")

    def test_strict_window_types_and_opaque_runtime_bounds(self):
        ctx, request, evidence = fixture()
        for name, value, code in (
            ("pid", True, "UI_PID"),
            ("hwnd", 0, "UI_HWND"),
            ("origin_thread", True, "UI_THREAD"),
            ("capture_generation", 0, "UI_GENERATION"),
            ("worker_generation", 2**64, "UI_GENERATION"),
            ("launch_sha256", "x", "UI_WINDOW_DIGEST"),
        ):
            changed = replace(request, window=replace(request.window, **{name: value}))
            with self.subTest(name=name), self.assertRaisesRegex(ui.Refusal, code):
                ui.resolve(ctx, changed, evidence)
        # Opaque signed int32 values, not interpreted as UIDs or pointers.
        changed = replace(
            evidence,
            before=replace_row(evidence.before, 3, runtime_id=(-(2**31), 2**31 - 1)),
            after=replace_row(evidence.after, 3, runtime_id=(-(2**31), 2**31 - 1)),
        )
        repinned = replace(
            request, before_sha256=ui.snapshot_sha256(changed.before), after_sha256=ui.snapshot_sha256(changed.after)
        )
        self.assertIs(ui.resolve(ctx, repinned, changed).state, ui.Outcome.SYNTHETIC_SELECTOR_RELATION)

    def test_one_observation_sticky_success_missing_or_invalid(self):
        ctx, request, evidence = fixture()
        for mode in ("success", "missing", "invalid"):
            gate = ui.OneObservation()
            if mode == "success":
                self.assertIs(gate.consume(ctx, request, evidence).state, ui.Outcome.SYNTHETIC_SELECTOR_RELATION)
            elif mode == "missing":
                self.assert_hold(gate.consume(ctx, None, None), "UI_EVIDENCE_UNASSESSED")
            else:
                with self.assertRaisesRegex(ui.Refusal, "UI_RECEIPT_PIN"):
                    gate.consume(ctx, replace(request, before_sha256="bad"), evidence)
            with self.assertRaisesRegex(ui.Refusal, "UI_OBSERVATION_CONSUMED"):
                gate.consume(ctx, request, evidence)

    def test_result_privacy_and_fields(self):
        ctx, request, evidence = fixture()
        result = ui.resolve(ctx, request, evidence)
        self.assertEqual(
            tuple(f.name for f in fields(result)),
            (
                "state",
                "reason",
                "context_sha256",
                "before_rows",
                "after_rows",
                "selector_depth",
                "actual_ui_authority",
                "action_authorized",
                "keyboard_assessed",
                "narrator_assessed",
                "accessibility_certified",
                "package_authorized",
                "store_certified",
            ),
        )
        self.assertNotIn("Left", repr(result))
        self.assertNotIn("runtime_id", repr(result))
        self.assert_no_authority(result)
        with self.assertRaisesRegex(ui.Refusal, "^UI_AUTOMATION_ID$"):
            ui.resolve(ctx, replace(request, steps=(ui.Step("private value", ui.Control.PANE),)), evidence)


if __name__ == "__main__":
    unittest.main()
