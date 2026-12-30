"""Invented controls for the dormant R3 source-only caller."""


def need(ok):
    if ok is not True:
        raise ValueError("CONTROL")


class UnexpectedEquality:
    calls = 0

    def __eq__(self, _other):
        self.calls += 1
        raise AssertionError("CUSTOM_EQUALITY")


def flip(raw):
    need(type(raw) is bytes and len(raw) > 0)
    return bytes([raw[0] ^ 1]) + raw[1:]


def head_change(rows, item):
    return (item,) + rows[1:]


def preview_mutation(tag, enrollment, frame, graph, custom):
    if tag == "EXACT":
        pass
    elif tag == "ENROLLMENT_LIST":
        enrollment = list(enrollment)
    elif tag == "ENROLLMENT_REORDER":
        enrollment = (enrollment[1], enrollment[0]) + enrollment[2:]
    elif tag == "ENROLLMENT_DUPLICATE":
        enrollment = enrollment[:1] + enrollment[:1] + enrollment[2:]
    elif tag == "ENROLLMENT_CASE_ALIAS":
        enrollment = head_change(enrollment, (enrollment[0][0].upper(), enrollment[0][1]))
    elif tag == "ENROLLMENT_BODY_BIT":
        enrollment = head_change(enrollment, (enrollment[0][0], flip(enrollment[0][1])))
    elif tag == "ENROLLMENT_BODY_APPEND":
        enrollment = head_change(enrollment, (enrollment[0][0], enrollment[0][1] + b"x"))
    elif tag == "FRAME_LIST":
        frame = list(frame)
    elif tag == "FRAME_REORDER":
        frame = (frame[1], frame[0]) + frame[2:]
    elif tag == "FRAME_BODY_BIT":
        frame = head_change(frame, (frame[0][0], flip(frame[0][1])))
    elif tag == "GRAPH_BIT":
        graph = flip(graph)
    elif tag == "GRAPH_TRUNCATED":
        graph = graph[:-1]
    elif tag == "GRAPH_MUTABLE":
        graph = bytearray(graph)
    elif tag == "ENROLLMENT_CUSTOM":
        enrollment = custom
    else:
        raise ValueError("CASE")
    return enrollment, frame, graph


def entry_mutation(q, tag, custom):
    if tag == "EXACT":
        return q.entry(["--dormant"])
    if tag == "EXTRA_ARG":
        return q.entry(["--dormant", "extra"])
    if tag == "TUPLE":
        return q.entry(("--dormant",))
    if tag == "CUSTOM":
        return q.entry([custom])
    if tag == "PROFILE_OBJECT":
        prior = q.LIVE_PROFILE
        try:
            q.LIVE_PROFILE = object()
            return q.entry(["--dormant"])
        finally:
            q.LIVE_PROFILE = prior
    raise ValueError("CASE")


def run_controls(q, fixture, enrollment, frame, graph):
    need(q.LIVE_PROFILE is None)
    custom = UnexpectedEquality()
    counts = {"PRELIMINARY": 0, "HOLD78": 0}
    for _, tag, state, reason in fixture["fixtureCases"]:
        e, f, g = preview_mutation(tag, enrollment, frame, graph, custom)
        result = q.preview(e, f, g)
        need(result == q.outcome(state, reason))
        counts[state] += 1
    entry_hold = 0
    for _, tag, reason in fixture["entryControls"]:
        result = entry_mutation(q, tag, custom)
        need(result == q.outcome("HOLD78", reason))
        entry_hold += 1
    need(q.LIVE_PROFILE is None and custom.calls == 0)
    output = {
        "preview": sum(counts.values()),
        "preliminary": counts["PRELIMINARY"],
        "hold": counts["HOLD78"],
        "entry": entry_hold,
        "entryHold": entry_hold,
        "customEqualityCalls": custom.calls,
        "authority": False,
        "provider": False,
        "activation": False,
        "successor": False,
    }
    need(output == fixture["expected"])
    return output


def run_oversize_controls(q, fixture, enrollment, frame, graph):
    """Refuse unexpected extent before hashing or building a framed copy."""
    need(q.LIVE_PROFILE is None)
    all_calls = known = oversize_calls = 0
    original = q.strong_pin
    for row in fixture["cases"]:
        e, f, g = enrollment, frame, graph
        if row["kind"] == "enrollment":
            oversized = e[0][1] + b"x"
            e = head_change(e, (e[0][0], oversized))
        elif row["kind"] == "frame":
            oversized = f[0][1] + b"x"
            f = head_change(f, (f[0][0], oversized))
        elif row["kind"] == "graph":
            oversized = g + b"x"
            g = oversized
        else:
            raise ValueError("CASE")
        calls = 0

        def spy(raw, oversized=oversized):
            nonlocal calls, oversize_calls
            calls += 1
            if raw is oversized:
                oversize_calls += 1
                raise AssertionError("OVERSIZE_HASH")
            return original(raw)

        try:
            q.strong_pin = spy
            result = q.preview(e, f, g)
        finally:
            q.strong_pin = original
        need(result == q.outcome(row["state"], row["reason"]) and calls == row["hashCallsBeforeRefusal"])
        all_calls += calls
        known += 1
    need(q.strong_pin is original and q.LIVE_PROFILE is None)
    output = {
        "cases": len(fixture["cases"]),
        "knownHold": known,
        "hashCalls": all_calls,
        "oversizeHashCalls": oversize_calls,
        "authority": False,
        "provider": False,
        "activation": False,
        "successor": False,
    }
    need(output == fixture["expected"])
    return output
