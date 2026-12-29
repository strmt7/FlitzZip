"""Original fake API/transport controls. No credential, HTTP, supplier or actual scan."""


def verify_tls(actor):
    """Use only invented SSL-shaped objects; never construct an actual context."""
    protocol = object()
    required = object()

    class Versions:
        TLSv1_2 = object()
        TLSv1_3 = object()

    class Context:
        def __init__(self, mode, trace):
            self.mode = mode
            self.trace = trace
            self.check_hostname = True
            self.verify_mode = required
            self.keylog_filename = None
            self._minimum_version = None
            if mode == "hostname_false":
                self.check_hostname = False
            if mode == "hostname_integer":
                self.check_hostname = 1
            if mode == "certificate_none":
                self.verify_mode = None
            if mode == "keylog_enabled":
                self.keylog_filename = "invented-not-written"
            if mode == "keylog_missing":
                del self.keylog_filename

        @property
        def minimum_version(self):
            self.trace.append("readback")
            if self.mode == "readback_missing":
                raise AttributeError("invented")
            if self.mode == "readback_wrong":
                return Versions.TLSv1_3
            return self._minimum_version

        @minimum_version.setter
        def minimum_version(self, value):
            assert value is Versions.TLSv1_2
            self.trace.append("minimum")
            if self.mode == "minimum_failure":
                raise ValueError("invented")
            self._minimum_version = value

        def load_verify_locations(self, *, cafile):
            assert cafile == "/etc/ssl/certs/ca-certificates.crt"
            self.trace.append("trust")
            if self.mode == "trust_failure":
                raise OSError("invented")

    class Module:
        def __init__(self, mode):
            self.mode = mode
            self.trace = []
            self.context = None
            self.PROTOCOL_TLS_CLIENT = protocol
            self.CERT_REQUIRED = required
            self.TLSVersion = Versions
            self.SSLContext = self.make_context
            if mode == "protocol_missing":
                del self.PROTOCOL_TLS_CLIENT
            if mode == "version_missing":
                del self.TLSVersion

        def make_context(self, value):
            assert value is protocol
            self.trace.append("construct")
            if self.mode == "constructor_failure":
                raise OSError("invented")
            self.context = Context(self.mode, self.trace)
            return self.context

    complete = ["construct", "minimum", "trust", "readback"]
    module = Module("positive")
    assert actor["tls_context"](module) is module.context
    assert module.trace == complete
    for mode, expected in (
        ("protocol_missing", []),
        ("constructor_failure", ["construct"]),
        ("version_missing", ["construct"]),
        ("minimum_failure", ["construct", "minimum"]),
        ("trust_failure", ["construct", "minimum", "trust"]),
        ("readback_missing", complete),
        ("readback_wrong", complete),
        ("hostname_false", complete),
        ("hostname_integer", complete),
        ("certificate_none", complete),
        ("keylog_enabled", complete),
        ("keylog_missing", complete),
    ):
        module = Module(mode)
        try:
            actor["tls_context"](module)
        except actor["Hold"] as error:
            assert error.args == ("TRANSPORT",)
        else:
            raise AssertionError("invented insecure TLS context admitted")
        assert module.trace == expected
    return 1, 12


def verify(actor, json, urllib):
    assert verify_tls(actor) == (1, 12)
    hold = actor["Hold"]
    repo = "strmt7/FlitzZip"
    api = "https://api.github.com"

    def clock():
        return 0.0

    def raw(value):
        return json.dumps(value, separators=(",", ":"), ensure_ascii=True).encode("ascii")

    def body(lane, values):
        return raw(
            [
                {
                    "number": n,
                    "state": "open",
                    **({"most_recent_instance": {"ref": "refs/heads/main"}} if lane == "code" else {}),
                    "ignored": "never output",
                }
                for n in values
            ]
        )

    def link(repo_, lane, key, value, rel="next", numeric=False):
        path = "/repositories/" + str(actor["REPOSITORIES"][repo_][0]) if numeric else "/repos/" + repo_
        query = actor["base_query"](lane)
        query[key] = value
        return (
            "<" + api + path + "/" + actor["LANES"][lane] + "?" + urllib.parse.urlencode(query) + '>; rel="' + rel + '"'
        )

    def refused(fn, reason=None):
        try:
            fn()
        except hold as error:
            assert reason is None or error.args == (reason,), (error.args, reason)
            return
        raise AssertionError("unexpected accepted fixture")

    # All three exact code-only repository and native-width authorities.
    assert actor["LANES"] == {"code": "code-scanning/alerts"}
    authority_positive = 0
    route_checks = 0
    rejected = 0
    for name in actor["REPOSITORIES"]:
        path = actor["request_path"](name, "code", None)
        assert path.startswith("/repos/" + name + "/code-scanning/alerts?")
        assert urllib.parse.parse_qs(urllib.parse.urlsplit(path).query) == {
            key: [value] for key, value in actor["base_query"]("code").items()
        }
        assert actor["next_link"](name, "code", link(name, "code", "page", "2", numeric=True)) == ("page", "2")
        route_checks += 2
        width = 64 if name == "strmt7/FlitzRAM" else 40
        other_width = 40 if width == 64 else 64
        env = {
            "GITHUB_REPOSITORY": name,
            "GITHUB_REPOSITORY_OWNER": "strmt7",
            "GITHUB_REF": "refs/heads/main",
            "GITHUB_REF_TYPE": "branch",
            "GITHUB_API_URL": api,
            "GITHUB_SERVER_URL": "https://github.com",
            "GITHUB_RUN_ATTEMPT": "1",
            "GITHUB_EVENT_NAME": "push",
            "GITHUB_ACTOR": "strmt7",
            "GITHUB_TRIGGERING_ACTOR": "strmt7",
            "RUNNER_ENVIRONMENT": "github-hosted",
            "RUNNER_OS": "Linux",
            "RUNNER_ARCH": "X64",
            "GITHUB_WORKFLOW_REF": name + "/.github/workflows/flitz-code-alert-counts.yml@refs/heads/main",
            "FLITZ_ALERT_COUNT_PUBLIC": "true",
            "FLITZ_ALERT_COUNT_CREATED": "false",
            "FLITZ_ALERT_COUNT_DELETED": "false",
            "FLITZ_ALERT_COUNT_FORCED": "false",
            "FLITZ_ALERT_COUNT_BEFORE": "1" * width,
            "FLITZ_ALERT_COUNT_REQUIRED_PARENT": "1" * width,
            "FLITZ_ALERT_COUNT_AFTER": "2" * width,
            "GITHUB_SHA": "2" * width,
            "GITHUB_WORKFLOW_SHA": "2" * width,
        }
        assert actor["job_authority"](env) == name
        authority_positive += 1
        for key in (
            "FLITZ_ALERT_COUNT_BEFORE",
            "FLITZ_ALERT_COUNT_REQUIRED_PARENT",
            "FLITZ_ALERT_COUNT_AFTER",
            "GITHUB_SHA",
            "GITHUB_WORKFLOW_SHA",
        ):
            for value in ("a" * other_width, "0" * width, "A" * width, "g" * width):
                refused(lambda key=key, value=value, env=env: actor["job_authority"]({**env, key: value}), "AUTHORITY")
                rejected += 1
            invalid = dict(env)
            del invalid[key]
            refused(lambda invalid=invalid: actor["job_authority"](invalid), "AUTHORITY")
            rejected += 1
    for key, value in (
        ("GITHUB_REPOSITORY", "other/project"),
        ("GITHUB_REPOSITORY_OWNER", "other"),
        ("GITHUB_REF", "refs/pull/1/merge"),
        ("GITHUB_REF_TYPE", "tag"),
        ("GITHUB_API_URL", "https://else.invalid"),
        ("GITHUB_SERVER_URL", "https://else.invalid"),
        ("GITHUB_RUN_ATTEMPT", "2"),
        ("GITHUB_EVENT_NAME", "workflow_dispatch"),
        ("GITHUB_ACTOR", "other"),
        ("GITHUB_TRIGGERING_ACTOR", "other"),
        ("RUNNER_ENVIRONMENT", "self-hosted"),
        ("RUNNER_OS", "Windows"),
        ("RUNNER_ARCH", "ARM64"),
        ("GITHUB_WORKFLOW_REF", "strmt7/FlitzZip/.github/workflows/other.yml@refs/heads/main"),
        ("FLITZ_ALERT_COUNT_PUBLIC", "false"),
        ("FLITZ_ALERT_COUNT_CREATED", "true"),
        ("FLITZ_ALERT_COUNT_DELETED", "true"),
        ("FLITZ_ALERT_COUNT_FORCED", "true"),
        ("FLITZ_ALERT_COUNT_REQUIRED_PARENT", "3" * 64),
        ("GITHUB_WORKFLOW_SHA", "3" * 64),
    ):
        refused(lambda key=key, value=value: actor["job_authority"]({**env, key: value}), "AUTHORITY")
        rejected += 1
    # Stable offset and cursor pages; no other endpoint or false zero.
    token = "abc/def+=:"
    calls = []

    def fetch(repo_, lane, page, remaining, deadline):
        assert repo_ == repo and lane == "code" and remaining > 0 and deadline == 240
        calls.append((lane, page))
        if page is None:
            return body(lane, range(1, 101)), link(repo_, lane, "page", "2", numeric=True)
        assert page == ("page", "2")
        return body(lane, (101, 102)), link(repo_, lane, "page", "1", "prev")

    result = actor["observe"](repo, fetch, clock)
    assert result["state"] == "OBSERVED" and result["code"]["count"] == 102
    assert result["code"]["pages"] == [2, 2] and result["dependabot"] == {"state": "UNASSESSED"}
    assert result["dependabotScope"] == "UNASSESSED" and result["coverage"] == "UNASSESSED"
    assert not any(result[k] for k in ("alertWrites", "detailsOutput", "credentialOutput"))
    assert calls == [("code", None), ("code", ("page", "2"))] * 2
    assert "ignored" not in str(result) and token not in str(result)
    empty = actor["observe"]("strmt7/FlitzFS", lambda _r, lane, _p, _remain, _deadline: (body(lane, ()), None), clock)
    assert empty["state"] == "OBSERVED" and empty["code"]["count"] == 0
    assert empty["dependabot"] == {"state": "UNASSESSED"} and empty["coverage"] == "UNASSESSED"
    calls.clear()

    def cursor(_r, lane, page, _rem, _deadline):
        assert lane == "code"
        calls.append(page)
        if page is None:
            return body(lane, (1, 2)), link(repo, lane, "after", token)
        assert page == ("after", token)
        return body(lane, (3,)), None

    cursor_row = actor["observe"](repo, cursor, clock)
    assert cursor_row["state"] == "OBSERVED" and cursor_row["code"]["count"] == 3
    assert cursor_row["dependabot"] == {"state": "UNASSESSED"} and calls == [None, ("after", token)] * 2
    assert token not in str(cursor_row)
    calls.clear()

    def unstable(_repo, lane, page, _remaining, _deadline):
        assert lane == "code"
        calls.append((lane, page))
        return body(lane, (1,) if len(calls) == 1 else (2,)), None

    unstable_row = actor["observe"](repo, unstable, clock)
    assert unstable_row["state"] == "HOLD" and unstable_row["code"] == {"state": "HOLD", "reason": "UNSTABLE"}
    assert unstable_row["dependabot"] == {"state": "UNASSESSED"} and len(calls) == 2
    calls.clear()

    def close_unknown(_r, lane, page, _rem, _deadline):
        assert lane == "code"
        calls.append((lane, page))
        raise hold("CLOSE_UNKNOWN")

    stopped = actor["observe"](repo, close_unknown, clock)
    assert calls == [("code", None)] and stopped["code"] == {"state": "HOLD", "reason": "CLOSE_UNKNOWN"}
    assert stopped["dependabot"] == {"state": "UNASSESSED"}
    calls.clear()

    def duplicate(_r, lane, page, _rem, _deadline):
        calls.append(page)
        return (body(lane, (1,)), link(repo, lane, "page", "2")) if page is None else (body(lane, (1,)), None)

    refused(lambda: actor["pass_once"](repo, "code", duplicate, 240, clock), "ALERT_DUPLICATE")
    assert calls == [None, ("page", "2")]
    rejected += 1
    calls.clear()

    def page_cap(_r, lane, page, _rem, _deadline):
        calls.append(page)
        value = len(calls)
        return body(lane, (value,)), link(repo, lane, "after", "cursor" + str(value))

    refused(lambda: actor["pass_once"](repo, "code", page_cap, 240, clock), "PAGE_LIMIT")
    assert len(calls) == 80
    rejected += 1
    valid = link(repo, "code", "page", "2")
    bad_links = (
        valid.replace("api.github.com", "else.invalid"),
        valid.replace("api.github.com", "api.github.com:443"),
        valid.replace("api.github.com", "evil@api.github.com"),
        valid.replace("https:", "http:"),
        valid.replace("/repos/strmt7/FlitzZip/", "/repos/strmt7/FlitzFS/"),
        link("strmt7/FlitzFS", "code", "page", "2", numeric=True),
        valid.replace("state=open", "state=fixed"),
        valid.replace("state=open&", ""),
        valid.replace("page=2", "page=2&page=2"),
        valid.replace("page=2", "page=2&extra=x"),
        valid.replace("page=2", "before=cursor"),
        valid.replace("page=2", "page=02"),
        valid.replace("page=2", "page=0"),
        valid.replace("page=2", "after=%ZZ"),
        valid.replace("page=2", "after=%0A"),
        valid.replace("page=2", "after=" + ("x" * 513)),
        valid.replace(">;", "#x>;"),
        valid + ", " + valid,
        valid.replace('rel="next"', 'rel="foreign"'),
        "x" * 8193,
    )
    for item in bad_links:
        refused(lambda item=item: actor["next_link"](repo, "code", item), "LINK")
        rejected += 1
    assert actor["next_link"](repo, "code", link(repo, "code", "page", "1", "prev")) is None
    assert actor["next_link"](repo, "code", link(repo, "code", "after", token)) == ("after", token)
    refused(lambda: actor["request_path"](repo, "dependabot", None), "PATH")
    refused(lambda: actor["next_link"](repo, "dependabot", valid), "PATH")
    refused(
        lambda: actor["next_link"](repo, "code", valid.replace("code-scanning/alerts", "dependabot/alerts")),
        "LINK",
    )
    refused(lambda: actor["alert_ids"]("dependabot", body("code", (1,))), "PATH")
    rejected += 4
    for page in ("3", "1"):
        refused(
            lambda page=page: actor["pass_once"](
                repo,
                "code",
                lambda _r, lane, _p, _rem, _deadline, page=page: (body(lane, (1,)), link(repo, lane, "page", page)),
                240,
                clock,
            ),
            "PAGINATION",
        )
        rejected += 1
    refused(
        lambda: actor["pass_once"](
            repo,
            "code",
            lambda _r, lane, _p, _rem, _deadline: (body(lane, ()), link(repo, lane, "page", "2")),
            240,
            clock,
        ),
        "PAGINATION",
    )
    rejected += 1
    bad_bodies = (
        (raw([{"number": True, "state": "open"}]), "ALERT_SHAPE"),
        (raw([{"number": 0, "state": "open"}]), "ALERT_SHAPE"),
        (raw([{"number": 2**63, "state": "open"}]), "ALERT_SHAPE"),
        (raw([{"number": 1, "state": "fixed"}]), "ALERT_SHAPE"),
        (body("dependabot", (1,)), "MAIN_REF"),
        (raw([{"number": 1, "state": "open", "most_recent_instance": {"ref": "refs/heads/dev"}}]), "MAIN_REF"),
        (body("code", (1, 1)), "ALERT_DUPLICATE"),
        (body("code", range(1, 102)), "ALERT_SHAPE"),
        (b'[{"number":1,"number":2,"state":"open"}]', "JSON"),
        (b'[{"number":1,"state":"open","ignored":NaN}]', "JSON"),
        (b'[{"number":1,"state":"open","ignored":1e9999}]', "JSON"),
        (b"[" * 41 + b"0" + b"]" * 41, "JSON_DEPTH"),
        (b"\xff", "JSON"),
        (b'{"not":"array"}', "ALERT_SHAPE"),
    )
    for data, reason in bad_bodies:
        refused(lambda data=data: actor["alert_ids"]("code", data), reason)
        rejected += 1

    # Fake direct HTTP response/connection; no socket, real token, proxy,
    # redirect, URL handoff or actual API query can occur in these controls.
    class Response:
        def __init__(
            self, status, headers, payload, fail_close=False, will_close=True, fail_read=False, bad_read=False
        ):
            self.status = status
            self.headers = headers
            self.payload = payload
            self.reads = 0
            self.closed = 0
            self.fail_close = fail_close
            self.will_close = will_close
            self.fail_read = fail_read
            self.bad_read = bad_read

        def getheaders(self):
            return self.headers

        def read(self, n):
            self.reads += 1
            if self.fail_read:
                raise RuntimeError("fake internal close uncertainty")
            if self.bad_read:
                return None
            out = self.payload[:n]
            self.payload = self.payload[n:]
            return out

        def close(self):
            self.closed += 1
            if self.fail_close:
                raise RuntimeError("fake close uncertainty")

    class Connection:
        def __init__(self, response, fail_request=False, fail_response=False):
            self.response = response
            self.calls = []
            self.closed = 0
            self.internal_close = 0
            self.fail_request = fail_request
            self.fail_response = fail_response

        def request(self, method, path, headers):
            self.calls.append((method, path, headers))
            if self.fail_request:
                raise RuntimeError("fake uncertain request")

        def getresponse(self):
            if self.fail_response:
                raise RuntimeError("fake uncertain response return")
            if self.response.will_close is True:
                self.internal_close += 1
            return self.response

        def close(self):
            self.closed += 1
            self.response.close()

    fixture_token = "synthetic-fake-token-only"
    transport_positives = 0
    requests = []

    def actual(
        response,
        remaining=1024,
        deadline=240,
        token_=fixture_token,
        fail_request=False,
        fail_response=False,
        fail_constructor=False,
    ):
        assert actor["RETAINED_TRANSPORT"] is None
        connection = Connection(response, fail_request, fail_response)

        def factory(host, timeout):
            assert host == "api.github.com" and 0 < timeout <= 10
            requests.append(connection)
            if fail_constructor:
                raise RuntimeError("fake uncertain constructor return")
            return connection

        try:
            return actor["fetch_page"](repo, "code", None, remaining, deadline, token_, factory, clock)
        finally:
            if connection.calls:
                assert len(connection.calls) == 1
                method, path, headers = connection.calls[0]
                assert method == "GET" and path == actor["request_path"](repo, "code", None)
                assert headers["Authorization"] == "Bearer " + fixture_token
                assert headers["Accept"] == "application/vnd.github+json"
                assert headers["X-GitHub-Api-Version"] == "2026-03-10"
                assert headers["Accept-Encoding"] == "identity" and headers["Connection"] == "close"
                if fail_request or fail_response:
                    assert response.closed == connection.closed == connection.internal_close == 0
                elif response.fail_read or response.bad_read or type(response.will_close) is not bool:
                    assert response.closed == connection.closed == 0
                    assert connection.internal_close == (1 if response.will_close is True else 0)
                elif response.will_close:
                    assert response.closed == connection.internal_close == 1 and connection.closed == 0
                else:
                    assert response.closed == connection.closed == 1 and connection.internal_close == 0
            graph = actor["RETAINED_TRANSPORT"]
            uncertain = (
                fail_constructor
                or fail_request
                or fail_response
                or response.fail_read
                or response.bad_read
                or response.fail_close
                or type(response.will_close) is not bool
            )
            if uncertain:
                assert type(graph) is dict and graph["known"] is False and graph["retired"] is False
                assert graph["connectionReturned"] is (not fail_constructor)
                assert graph["connection"] is (None if fail_constructor else connection)
                returned = not (fail_constructor or fail_request or fail_response)
                assert graph["responseReturned"] is returned
                assert graph["response"] is (response if returned else None)
                expected_owner = (
                    (response if response.will_close else connection)
                    if (returned and type(response.will_close) is bool)
                    else None
                )
                assert graph["owner"] is expected_owner
                assert graph["closeAttempted"] is (
                    response.fail_close
                    and not response.fail_read
                    and not response.bad_read
                    and returned
                    and type(response.will_close) is bool
                )
                before = len(requests)
                refused(
                    lambda: actor["fetch_page"](repo, "code", None, 1024, 240, fixture_token, factory, clock),
                    "CLOSE_UNKNOWN",
                )
                assert len(requests) == before and actor["RETAINED_TRANSPORT"] is graph
                # Fake fixture only: these are inert test objects, not actual
                # owners. Simulate a fresh process for the next directed case.
                actor["RETAINED_TRANSPORT"] = None
            else:
                assert graph is None

    data = body("code", (1,))
    aa = [("Content-Type", "application/json; charset=utf-8"), ("Content-Length", str(len(data)))]
    for headers, will_close in (
        (aa, True),
        ([("Content-Type", "application/vnd.github+json"), ("Content-Encoding", "identity")], False),
    ):
        resp = Response(200, headers, data, will_close=will_close)
        assert actual(resp) == (data, None) and resp.reads >= 2
        transport_positives += 1
    for status, reason in (
        (401, "HTTP_AUTH"),
        (403, "HTTP_FORBIDDEN"),
        (404, "HTTP_NOT_FOUND"),
        (429, "HTTP_RATE"),
        (503, "HTTP_UNAVAILABLE"),
        (302, "HTTP_REDIRECT"),
        (418, "HTTP_OTHER"),
    ):
        resp = Response(status, [("Location", "https://not-followed.invalid")], b"never read error detail")
        refused(lambda resp=resp: actual(resp), reason)
        assert resp.reads == 0
        rejected += 1
    for headers, reason in (
        ([], "HTTP_HEADER"),
        (aa + [("content-type", "application/json")], "HTTP_HEADER"),
        (aa + [("Content-Encoding", "gzip")], "HTTP_HEADER"),
        ([("Content-Type", "application/json"), ("Content-Length", "x")], "HTTP_LENGTH"),
        ([("Content-Type", "application/json"), ("Content-Length", "99999999")], "BYTE_LIMIT"),
        ([("Content-Type", "application/json"), ("Content-Length", str(len(data) + 1))], "HTTP_LENGTH"),
    ):
        refused(lambda headers=headers: actual(Response(200, headers, data)), reason)
        rejected += 1
    refused(lambda: actual(Response(200, [("Content-Type", "application/json")], data), remaining=2), "BYTE_LIMIT")
    refused(lambda: actual(Response(200, aa, data, fail_close=True)), "CLOSE_UNKNOWN")
    refused(lambda: actual(Response(200, aa, data, fail_close=True, will_close=False)), "CLOSE_UNKNOWN")
    refused(lambda: actual(Response(200, aa, data, fail_read=True)), "CLOSE_UNKNOWN")
    refused(lambda: actual(Response(200, aa, data, fail_read=True, will_close=False)), "CLOSE_UNKNOWN")
    refused(lambda: actual(Response(200, aa, data, will_close=1)), "CLOSE_UNKNOWN")
    refused(lambda: actual(Response(200, aa, data), fail_request=True), "CLOSE_UNKNOWN")
    refused(lambda: actual(Response(200, aa, data), fail_response=True), "CLOSE_UNKNOWN")
    refused(lambda: actual(Response(200, aa, data), fail_constructor=True), "CLOSE_UNKNOWN")
    refused(lambda: actual(Response(200, aa, data, bad_read=True)), "CLOSE_UNKNOWN")
    rejected += 10
    prev = len(requests)
    refused(lambda: actual(Response(200, aa, data), deadline=0), "DEADLINE")
    refused(lambda: actual(Response(200, aa, data), token_="short"), "TOKEN")
    assert len(requests) == prev
    rejected += 2
    return {
        "authorityPositive": authority_positive,
        "routeChecks": route_checks,
        "countControls": 5,
        "transportPositive": transport_positives,
        "refusals": rejected,
        "pageCap": 80,
        "actualHTTP": False,
        "actualToken": False,
        "scanner": False,
        "writes": False,
        "detailsOutput": False,
    }
