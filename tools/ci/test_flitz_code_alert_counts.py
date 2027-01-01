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


def verify_connection_policy(actor):
    """Invented stock-shaped classes; no socket, SSL context or HTTP."""
    fixture_token = "synthetic-fake-token-only"
    repo = "strmt7/FlitzZip"
    host = "api.github.com"
    required = object()
    minimum = object()

    class Versions:
        TLSv1_2 = minimum

    class Context:
        minimum_version = minimum
        verify_mode = required
        check_hostname = True
        keylog_filename = None

    class SSLModule:
        SSLContext = Context
        TLSVersion = Versions
        CERT_REQUIRED = required

    class Response:
        will_close = True
        status = 200
        closed = False

        def __init__(self, trace):
            self.trace = trace
            self.payload = b"[]"

        def getheaders(self):
            return [("Content-Type", "application/json"), ("Content-Length", "2")]

        def read(self, n):
            self.trace.append("read")
            out = self.payload[:n]
            self.payload = self.payload[n:]
            return out

        def close(self):
            self.trace.append("close")
            self.closed = True

        def isclosed(self):
            return self.closed

    def fake_create(*_args, **_kwargs):
        raise AssertionError("no actual socket")

    class SocketModule:
        create_connection = staticmethod(fake_create)

    def fresh(mode="positive"):
        trace = []
        owners = []
        context = Context()
        ssl_module = SSLModule()
        socket_module = SocketModule()

        class Trap:
            def __getattribute__(self, _name):
                trace.append("badAttribute")
                raise AssertionError("wrong class examined")

        class Connection:
            response_class = Response
            _http_vsn = 11
            _http_vsn_str = "HTTP/1.1"
            debuglevel = 0

            def __new__(cls, *_args, **_kwargs):
                trace.append("construct")
                if mode == "returned_type":
                    owner = Trap()
                    owners.append(owner)
                    return owner
                return object.__new__(cls)

            def __init__(self, host_, *, port, timeout, context):
                owners.append(self)
                self.host = host_
                self.port = port
                self.timeout = timeout
                self._context = context
                self.source_address = None
                self.sock = None
                self._HTTPConnection__response = None
                self._HTTPConnection__state = "Idle"
                self._method = None
                self._buffer = []
                self.blocksize = 8192
                self._tunnel_host = None
                self._tunnel_port = None
                self._tunnel_headers = {}
                self._raw_proxy_headers = None
                self._create_connection = socket_module.create_connection
                changes = {
                    "host": ("host", "other.invalid"),
                    "host_type": ("host", True),
                    "port": ("port", 444),
                    "port_type": ("port", True),
                    "timeout": ("timeout", timeout + 1),
                    "timeout_type": ("timeout", int(timeout)),
                    "context": ("_context", object()),
                    "source": ("source_address", ("invented", 0)),
                    "socket": ("sock", object()),
                    "response": ("_HTTPConnection__response", object()),
                    "state": ("_HTTPConnection__state", "Other"),
                    "method": ("_method", "GET"),
                    "buffer": ("_buffer", [b"invented"]),
                    "buffer_type": ("_buffer", ()),
                    "blocksize": ("blocksize", 4096),
                    "tunnel_host": ("_tunnel_host", "invented"),
                    "tunnel_port": ("_tunnel_port", 443),
                    "tunnel_headers": ("_tunnel_headers", {"invented": "value"}),
                    "tunnel_headers_type": ("_tunnel_headers", ()),
                    "proxy": ("_raw_proxy_headers", ()),
                    "debug": ("debuglevel", 1),
                    "debug_type": ("debuglevel", False),
                    "response_class": ("response_class", object),
                    "socket_factory": ("_create_connection", object()),
                    "http_number": ("_http_vsn", 10),
                    "http_version": ("_http_vsn_str", "HTTP/1.0"),
                }
                if mode in changes:
                    key, value = changes[mode]
                    setattr(self, key, value)
                if mode == "missing":
                    del self._context
                if mode == "tls":
                    context.check_hostname = False
                if mode == "stock_class":
                    module.HTTPSConnection = object
                if mode == "stock_factory":
                    socket_module.create_connection = object()

            def request(self, method, _path, headers):
                assert method == "GET" and headers["Authorization"] == "Bearer " + fixture_token
                trace.append("request")

            def getresponse(self):
                trace.append("response")
                return Response(trace)

            def close(self):
                trace.append("unexpectedClose")
                raise AssertionError("wrong owner")

        class HTTPModule:
            HTTPSConnection = Connection
            HTTPResponse = Response
            _CS_IDLE = "Idle"
            socket = socket_module
            ssl = ssl_module

        module = HTTPModule()
        construct, check = actor["api_connection_policy"](module, ssl_module, context)
        return construct, check, trace, owners, module, ssl_module, context

    def refused(call, reason):
        try:
            call()
        except actor["Hold"] as error:
            assert error.args == (reason,)
        else:
            raise AssertionError("invented refusal was admitted")

    def page(construct, check):
        return actor["fetch_page"](repo, "code", None, 1024, 240, fixture_token, construct, check, lambda: 0)

    assert actor["RETAINED_TRANSPORT"] is None
    construct, check, trace, owners, _, _, _ = fresh()
    assert page(construct, check) == (b"[]", None)
    assert trace == ["construct", "request", "response", "read", "read", "close"]
    assert len(owners) == 1 and actor["RETAINED_TRANSPORT"] is None

    constructor_refusals = 0
    for host_, timeout in (
        ("other.invalid", 10.0),
        (True, 10.0),
        (host, True),
        (host, 0.0),
        (host, 10.1),
        (host, float("nan")),
        (host, float("inf")),
    ):
        construct, _, trace, owners, _, _, _ = fresh()
        refused(lambda construct=construct, host_=host_, timeout=timeout: construct(host_, timeout), "TRANSPORT")
        assert trace == owners == []
        constructor_refusals += 1

    for drift in ("context", "class", "factory"):
        construct, _, trace, owners, module, _, context = fresh()
        if drift == "context":
            context.keylog_filename = "invented"
        elif drift == "class":
            module.HTTPSConnection = object
        else:
            module.socket.create_connection = object()
        refused(lambda construct=construct: construct(host, 10.0), "TRANSPORT")
        assert trace == owners == []
        constructor_refusals += 1

    sticky = 0
    for mode in (
        "returned_type",
        "host",
        "host_type",
        "port",
        "port_type",
        "timeout",
        "timeout_type",
        "context",
        "source",
        "socket",
        "response",
        "state",
        "method",
        "buffer",
        "buffer_type",
        "blocksize",
        "tunnel_host",
        "tunnel_port",
        "tunnel_headers",
        "tunnel_headers_type",
        "proxy",
        "debug",
        "debug_type",
        "response_class",
        "socket_factory",
        "http_number",
        "http_version",
        "missing",
        "tls",
        "stock_class",
        "stock_factory",
    ):
        construct, check, trace, owners, _, _, _ = fresh(mode)
        refused(lambda construct=construct, check=check: page(construct, check), "CLOSE_UNKNOWN")
        retained = actor["RETAINED_TRANSPORT"]
        assert type(retained) is dict and retained["known"] is False
        assert retained["connectionReturned"] is True and retained["connection"] is owners[0]
        assert retained["response"] is None and retained["responseReturned"] is False
        assert retained["owner"] is None and retained["closeAttempted"] is False
        assert retained["retired"] is False and trace == ["construct"] and len(owners) == 1
        refused(lambda construct=construct, check=check: page(construct, check), "CLOSE_UNKNOWN")
        assert trace == ["construct"] and actor["RETAINED_TRANSPORT"] is retained
        # Invented object graph only. Do not retry or retire an actual owner.
        actor["RETAINED_TRANSPORT"] = None
        sticky += 1

    # Incorrect context supplied before creating any constructor policy.
    _, _, trace, owners, module, ssl_module, _ = fresh()
    refused(lambda: actor["api_connection_policy"](module, ssl_module, object()), "TRANSPORT")
    assert trace == owners == []
    return {
        "positive": 1,
        "constructorRefusals": constructor_refusals + 1,
        "retainedRefusals": sticky,
        "successorRefusals": sticky,
        "actualHTTP": False,
        "actualToken": False,
        "actualSocket": False,
    }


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
    assert actor["REPOSITORIES"]["strmt7/FlitzRAM"] == (1519938174, "RAM")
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
        width = 40
        other_width = 64
        env = {
            "GITHUB_REPOSITORY": name,
            "GITHUB_REPOSITORY_ID": str(actor["REPOSITORIES"][name][0]),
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
        ("GITHUB_REPOSITORY_ID", "1494726194"),
        ("GITHUB_REPOSITORY_ID", ""),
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
        ("FLITZ_ALERT_COUNT_REQUIRED_PARENT", "3" * 40),
        ("GITHUB_WORKFLOW_SHA", "3" * 40),
    ):
        refused(lambda key=key, value=value: actor["job_authority"]({**env, key: value}), "AUTHORITY")
        rejected += 1
    retired_link = link("strmt7/FlitzRAM", "code", "page", "2", numeric=True).replace(
        "/repositories/1519938174/", "/repositories/1494726194/"
    )
    refused(lambda: actor["next_link"]("strmt7/FlitzRAM", "code", retired_link), "LINK")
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
            self,
            status,
            headers,
            payload,
            fail_close=False,
            will_close=True,
            fail_read=False,
            bad_read=False,
            close_mode="good",
        ):
            self.status = status
            self.headers = headers
            self.payload = payload
            self.reads = 0
            self.close_calls = 0
            self.closed = False
            self.fp = object()
            self.close_mode = close_mode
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
            self.close_calls += 1
            if self.fail_close:
                raise RuntimeError("fake close uncertainty")
            if self.close_mode != "closed_false":
                self.closed = True
            if self.close_mode != "fp_retained":
                self.fp = None
            if self.close_mode == "wrong_return":
                return 1
            return None

        def isclosed(self):
            if self.close_mode == "isclosed_nonbool":
                return 1
            if self.close_mode == "isclosed_raise":
                raise RuntimeError("fake post-state uncertainty")
            return self.fp is None

    class Connection:
        def __init__(self, response, fail_request=False, fail_response=False, close_mode="good"):
            self.response = response
            self.calls = []
            self.closed = 0
            self.internal_close = 0
            self.sock = object()
            self._HTTPConnection__response = None
            self.close_mode = close_mode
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
                if self.close_mode != "detach_sock":
                    self.sock = None
                if self.close_mode == "detach_response":
                    self._HTTPConnection__response = self.response
            elif self.response.will_close is False:
                self._HTTPConnection__response = self.response
            return self.response

        def close(self):
            self.closed += 1
            if self.close_mode != "sock_retained":
                self.sock = None
            if self.close_mode != "response_retained":
                self._HTTPConnection__response = None
            self.response.close()
            if self.close_mode == "wrong_return":
                return 1
            return None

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
        connection_close_mode="good",
    ):
        assert actor["RETAINED_TRANSPORT"] is None
        connection = Connection(response, fail_request, fail_response, connection_close_mode)

        def factory(host, timeout):
            assert host == "api.github.com" and 0 < timeout <= 10
            requests.append(connection)
            if fail_constructor:
                raise RuntimeError("fake uncertain constructor return")
            return connection

        def check(returned, host, timeout):
            assert returned is connection and host == "api.github.com" and 0 < timeout <= 10

        try:
            return actor["fetch_page"](repo, "code", None, remaining, deadline, token_, factory, check, clock)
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
                    assert response.close_calls == connection.closed == connection.internal_close == 0
                elif response.fail_read or response.bad_read or type(response.will_close) is not bool:
                    assert response.close_calls == connection.closed == 0
                    assert connection.internal_close == (1 if response.will_close is True else 0)
                elif response.will_close:
                    assert response.close_calls == connection.internal_close == 1 and connection.closed == 0
                else:
                    assert response.close_calls == connection.closed == 1 and connection.internal_close == 0
            graph = actor["RETAINED_TRANSPORT"]
            uncertain = (
                fail_constructor
                or fail_request
                or fail_response
                or response.fail_read
                or response.bad_read
                or response.fail_close
                or response.close_mode != "good"
                or connection_close_mode != "good"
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
                    (response.fail_close or response.close_mode != "good" or connection_close_mode != "good")
                    and not response.fail_read
                    and not response.bad_read
                    and returned
                    and type(response.will_close) is bool
                )
                before = len(requests)
                refused(
                    lambda: actor["fetch_page"](repo, "code", None, 1024, 240, fixture_token, factory, check, clock),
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
    # Independent fake close return and post-state contradictions. The chosen
    # owner is called once; the existing sticky graph check refuses any new factory.
    for mode in ("wrong_return", "closed_false", "fp_retained", "isclosed_nonbool", "isclosed_raise"):
        refused(lambda mode=mode: actual(Response(200, aa, data, close_mode=mode)), "CLOSE_UNKNOWN")
        rejected += 1
    for mode in ("wrong_return", "sock_retained", "response_retained"):
        refused(
            lambda mode=mode: actual(Response(200, aa, data, will_close=False), connection_close_mode=mode),
            "CLOSE_UNKNOWN",
        )
        rejected += 1
    for mode in ("detach_sock", "detach_response"):
        refused(
            lambda mode=mode: actual(Response(200, aa, data), connection_close_mode=mode),
            "CLOSE_UNKNOWN",
        )
        rejected += 1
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
