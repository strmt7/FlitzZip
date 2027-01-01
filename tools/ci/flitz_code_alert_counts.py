"""Original read-only GitHub main code alert counts; Dependabot unassessed."""

import http.client
import json
import math
import os
import re
import ssl
import time
import urllib.parse

API_HOST = "api.github.com"
API_VERSION = "2026-03-10"
REPOSITORIES = {
    "strmt7/FlitzZip": (1269047288, "ZIP"),
    "strmt7/FlitzFS": (1449269445, "FS"),
    "strmt7/FlitzRAM": (1519938174, "RAM"),
}
LANES = {"code": "code-scanning/alerts"}
PAGE_SIZE = 100
MAX_PAGES = 80
MAX_ALERTS = 8000
MAX_PAGE_BYTES = 4 * 1024 * 1024
MAX_PASS_BYTES = 64 * 1024 * 1024
MAX_LINK = 8192
MAX_CURSOR = 512
MAX_SECONDS = 240
TOKEN_ENV = "FLITZ_ALERT_COUNT_TOKEN"
# A returned HTTP graph whose retirement is uncertain is retained through
# process terminal. Managed interpreter teardown itself is not qualified.
RETAINED_TRANSPORT = None
REASON_CODES = frozenset(
    (
        "AUTHORITY",
        "TOKEN",
        "PATH",
        "LINK",
        "PAGINATION",
        "PAGE_LIMIT",
        "ALERT_LIMIT",
        "BYTE_LIMIT",
        "DEADLINE",
        "HTTP_AUTH",
        "HTTP_FORBIDDEN",
        "HTTP_NOT_FOUND",
        "HTTP_RATE",
        "HTTP_UNAVAILABLE",
        "HTTP_REDIRECT",
        "HTTP_OTHER",
        "HTTP_HEADER",
        "HTTP_LENGTH",
        "TRANSPORT",
        "CLOSE_UNKNOWN",
        "JSON",
        "JSON_DEPTH",
        "ALERT_SHAPE",
        "ALERT_DUPLICATE",
        "MAIN_REF",
        "UNSTABLE",
        "UNEXPECTED",
    )
)


class Hold(ValueError):
    pass


def need(ok, reason):
    if ok is not True:
        raise Hold(reason)


def repo_ok(repo):
    need(type(repo) is str and repo in REPOSITORIES, "AUTHORITY")


def lane_ok(lane):
    need(type(lane) is str and lane in LANES, "PATH")


def base_query(lane):
    lane_ok(lane)
    entries = [
        ("state", "open"),
        ("per_page", str(PAGE_SIZE)),
        ("sort", "created"),
        ("direction", "asc"),
        ("ref", "refs/heads/main"),
    ]
    return dict(entries)


def pagination_ok(value):
    if value is None:
        return True
    if type(value) is not tuple or len(value) != 2 or type(value[1]) is not str:
        return False
    key, text = value
    if key == "page":
        return (
            1 <= len(text) <= 3
            and text.isascii()
            and text.isdigit()
            and text[0] != "0"
            and 1 <= int(text) <= MAX_PAGES + 1
        )
    if key in ("after", "before"):
        return (
            0 < len(text) <= MAX_CURSOR and text.isascii() and re.fullmatch(r"[A-Za-z0-9._~+/:=-]+", text) is not None
        )
    return False


def request_path(repo, lane, pagination):
    repo_ok(repo)
    lane_ok(lane)
    need(pagination_ok(pagination) and (pagination is None or pagination[0] != "before"), "PAGINATION")
    query = base_query(lane)
    if pagination is not None:
        query[pagination[0]] = pagination[1]
    return "/repos/" + repo + "/" + LANES[lane] + "?" + urllib.parse.urlencode(query)


def link_page(repo, lane, url):
    repo_ok(repo)
    lane_ok(lane)
    need(
        type(url) is str
        and 0 < len(url) <= MAX_LINK
        and url.isascii()
        and all(33 <= ord(c) <= 126 for c in url)
        and url.startswith("https://" + API_HOST + "/")
        and re.search(r"%(?![0-9A-Fa-f]{2})", url) is None,
        "LINK",
    )
    result = urllib.parse.urlsplit(url)
    need(
        result.scheme == "https"
        and result.netloc == API_HOST
        and not result.fragment
        and result.path
        in ("/repos/" + repo + "/" + LANES[lane], "/repositories/" + str(REPOSITORIES[repo][0]) + "/" + LANES[lane]),
        "LINK",
    )
    try:
        pairs = urllib.parse.parse_qsl(
            result.query,
            keep_blank_values=True,
            strict_parsing=True,
            encoding="ascii",
            errors="strict",
            max_num_fields=8,
        )
    except (ValueError, UnicodeError):
        raise Hold("LINK") from None
    query = {}
    for key, value in pairs:
        need(key not in query, "LINK")
        query[key] = value
    base = base_query(lane)
    need(all(query.get(key) == value for key, value in base.items()), "LINK")
    extra = set(query) - set(base)
    need(len(extra) == 1, "LINK")
    key = next(iter(extra))
    output = (key, query[key])
    need(pagination_ok(output), "LINK")
    return output


def next_link(repo, lane, header):
    if header is None:
        return None
    need(type(header) is str and 0 < len(header) <= MAX_LINK and header.isascii(), "LINK")
    rows = {}
    for item in header.split(","):
        match = re.fullmatch(r'\s*<([^<>]+)>;\s*rel="(next|prev|first|last)"\s*', item)
        need(match is not None, "LINK")
        url, rel = match.groups()
        need(rel not in rows, "LINK")
        page = link_page(repo, lane, url)
        need(rel != "next" or page[0] in ("page", "after"), "LINK")
        rows[rel] = page
    return rows.get("next")


def unique_pairs(items):
    result = {}
    for key, value in items:
        need(type(key) is str and key not in result, "JSON")
        result[key] = value
    return result


def bounded_int(value):
    need(type(value) is str and len(value) <= 20, "JSON")
    return int(value)


def bounded_float(value):
    need(type(value) is str and len(value) <= 64, "JSON")
    number = float(value)
    need(math.isfinite(number), "JSON")
    return number


def bad_constant(_value):
    raise Hold("JSON")


def json_depth(raw):
    depth = 0
    quoted = escaped = False
    for byte in raw:
        if quoted:
            if escaped:
                escaped = False
            elif byte == 92:
                escaped = True
            elif byte == 34:
                quoted = False
        elif byte == 34:
            quoted = True
        elif byte in (91, 123):
            depth += 1
            need(depth <= 40, "JSON_DEPTH")
        elif byte in (93, 125):
            depth -= 1
            need(depth >= 0, "JSON")
    need(depth == 0 and not quoted and not escaped, "JSON")


def alert_ids(lane, raw):
    lane_ok(lane)
    need(type(raw) is bytes and 0 < len(raw) <= MAX_PAGE_BYTES, "BYTE_LIMIT")
    json_depth(raw)
    try:
        rows = json.loads(
            raw.decode("utf-8", "strict"),
            object_pairs_hook=unique_pairs,
            parse_int=bounded_int,
            parse_float=bounded_float,
            parse_constant=bad_constant,
        )
    except Hold:
        raise
    except (UnicodeError, ValueError, RecursionError, OverflowError):
        raise Hold("JSON") from None
    need(type(rows) is list and len(rows) <= PAGE_SIZE, "ALERT_SHAPE")
    ids = set()
    for row in rows:
        need(
            type(row) is dict
            and type(row.get("number")) is int
            and 0 < row["number"] < 2**63
            and row.get("state") == "open",
            "ALERT_SHAPE",
        )
        instance = row.get("most_recent_instance")
        need(type(instance) is dict and instance.get("ref") == "refs/heads/main", "MAIN_REF")
        need(row["number"] not in ids, "ALERT_DUPLICATE")
        ids.add(row["number"])
    return ids


def http_status(status):
    need(type(status) is int, "HTTP_OTHER")
    if status == 200:
        return
    if status == 401:
        raise Hold("HTTP_AUTH")
    if status == 403:
        raise Hold("HTTP_FORBIDDEN")
    if status == 404:
        raise Hold("HTTP_NOT_FOUND")
    if status == 429:
        raise Hold("HTTP_RATE")
    if status in (500, 502, 503, 504):
        raise Hold("HTTP_UNAVAILABLE")
    if 300 <= status <= 399:
        raise Hold("HTTP_REDIRECT")
    raise Hold("HTTP_OTHER")


def header_value(response, name):
    values = [value for key, value in response.getheaders() if key.lower() == name.lower()]
    need(len(values) <= 1 and all(type(value) is str and len(value) <= MAX_LINK for value in values), "HTTP_HEADER")
    return values[0] if values else None


def token_ok(token):
    return (
        type(token) is str and 16 <= len(token) <= 512 and token.isascii() and all(33 <= ord(c) <= 126 for c in token)
    )


def fetch_page(repo, lane, pagination, remaining, deadline, token, connection_factory, connection_check, clock):
    # This function is not a generic HTTP client. Endpoint, method, host and
    # query are determined by the fixed repository/lane/typed pagination.
    need(token_ok(token), "TOKEN")
    need(type(remaining) is int and 0 < remaining <= MAX_PASS_BYTES, "BYTE_LIMIT")
    timeout = min(10.0, deadline - clock())
    need(timeout > 0.0, "DEADLINE")
    path = request_path(repo, lane, pagination)
    cap = min(remaining, MAX_PAGE_BYTES)
    global RETAINED_TRANSPORT
    need(RETAINED_TRANSPORT is None, "CLOSE_UNKNOWN")
    graph = {
        "connection": None,
        "response": None,
        "owner": None,
        "known": True,
        "connectionReturned": False,
        "responseReturned": False,
        "closeAttempted": False,
        "retired": False,
    }
    RETAINED_TRANSPORT = graph
    try:
        # Primary CPython http.client ownership: getresponse detaches the
        # response if will_close, otherwise retains it in the connection.
        # Bind every raw return immediately to the already-reserved graph,
        # before validation or use. Unreturned internal objects remain
        # unassessed; returned objects stay retained on any uncertainty.
        try:
            graph["connection"] = connection_factory(API_HOST, timeout)
            graph["connectionReturned"] = True
            connection = graph["connection"]
            connection_check(connection, API_HOST, timeout)
            connection.request(
                "GET",
                path,
                headers={
                    "Accept": "application/vnd.github+json",
                    "X-GitHub-Api-Version": API_VERSION,
                    "Authorization": "Bearer " + token,
                    "User-Agent": "Flitz-read-only-alert-counts/1",
                    "Accept-Encoding": "identity",
                    "Connection": "close",
                },
            )
            graph["response"] = connection.getresponse()
            graph["responseReturned"] = True
            response = graph["response"]
            closes = response.will_close
            need(type(closes) is bool, "CLOSE_UNKNOWN")
            graph["owner"] = response if closes else connection
        except BaseException:
            graph["known"] = False
            raise Hold("CLOSE_UNKNOWN") from None
        http_status(response.status)  # No error body or redirect target is read.
        content_type = header_value(response, "Content-Type")
        need(
            type(content_type) is str
            and content_type.split(";", 1)[0].strip().lower() in ("application/json", "application/vnd.github+json"),
            "HTTP_HEADER",
        )
        encoding = header_value(response, "Content-Encoding")
        need(encoding in (None, "identity"), "HTTP_HEADER")
        length = header_value(response, "Content-Length")
        if length is not None:
            need(1 <= len(length) <= 10 and length.isascii() and length.isdigit(), "HTTP_LENGTH")
            need(0 < int(length) <= cap, "BYTE_LIMIT")
        link = header_value(response, "Link")
        data = bytearray()
        while True:
            need(clock() < deadline, "DEADLINE")
            requested = min(65536, cap + 1 - len(data))
            need(requested > 0, "BYTE_LIMIT")
            try:
                chunk = response.read(requested)
            except BaseException:
                # The stock read can close the underlying fp at EOF. Unknown
                # internal close: retain terminal HOLD and no explicit retry.
                graph["known"] = False
                raise Hold("CLOSE_UNKNOWN") from None
            if type(chunk) is not bytes or len(chunk) > requested:
                graph["known"] = False
                raise Hold("CLOSE_UNKNOWN")
            if not chunk:
                break
            data.extend(chunk)
            need(len(data) <= cap, "BYTE_LIMIT")
        need(clock() < deadline, "DEADLINE")
        need(length is None or len(data) == int(length), "HTTP_LENGTH")
        return bytes(data), link
    except Hold:
        raise
    except BaseException:
        graph["known"] = False
        raise Hold("CLOSE_UNKNOWN") from None
    finally:
        if graph["known"] is True:
            if (
                graph["owner"] is None
                or graph["connectionReturned"] is not True
                or graph["responseReturned"] is not True
                or graph["closeAttempted"] is not False
            ):
                graph["known"] = False
                raise Hold("CLOSE_UNKNOWN")
            graph["closeAttempted"] = True
            try:
                # A natural close also has an exact Python graph post-state.
                # getresponse() detaches or retains the response as above;
                # do not independently close the other owner or infer native FD retirement.
                need(graph["owner"].close() is None, "CLOSE_UNKNOWN")
                response = graph["response"]
                connection = graph["connection"]
                need(
                    response.closed is True
                    and response.isclosed() is True
                    and connection.sock is None
                    and connection._HTTPConnection__response is None,
                    "CLOSE_UNKNOWN",
                )
            except BaseException:
                graph["known"] = False
                raise Hold("CLOSE_UNKNOWN") from None
            graph["retired"] = True
            RETAINED_TRANSPORT = None


def pass_once(repo, lane, fetch, deadline, clock):
    repo_ok(repo)
    lane_ok(lane)
    pagination = None
    tokens = set()
    observed = set()
    total_bytes = 0
    for page in range(1, MAX_PAGES + 1):
        need(clock() < deadline, "DEADLINE")
        need(total_bytes < MAX_PASS_BYTES, "BYTE_LIMIT")
        raw, link = fetch(repo, lane, pagination, MAX_PASS_BYTES - total_bytes, deadline)
        need(type(raw) is bytes, "JSON")
        total_bytes += len(raw)
        need(total_bytes <= MAX_PASS_BYTES, "BYTE_LIMIT")
        ids = alert_ids(lane, raw)
        need(not (observed & ids), "ALERT_DUPLICATE")
        observed.update(ids)
        need(len(observed) <= MAX_ALERTS, "ALERT_LIMIT")
        next_page = next_link(repo, lane, link)
        if next_page is None:
            return observed, page, total_bytes
        need(bool(ids) and next_page not in tokens, "PAGINATION")
        if pagination is not None:
            need(next_page[0] == pagination[0], "PAGINATION")
            if next_page[0] == "page":
                need(int(next_page[1]) == int(pagination[1]) + 1, "PAGINATION")
        elif next_page[0] == "page":
            need(next_page[1] == "2", "PAGINATION")
        tokens.add(next_page)
        pagination = next_page
    raise Hold("PAGE_LIMIT")


def lane_count(repo, lane, fetch, deadline, clock):
    first, p1, b1 = pass_once(repo, lane, fetch, deadline, clock)
    second, p2, b2 = pass_once(repo, lane, fetch, deadline, clock)
    need(first == second, "UNSTABLE")
    # Exact repeated ID-set equality is a stability check, not an atomic
    # snapshot. IDs and response contents never leave this function.
    return {
        "state": "STABLE_OPEN_COUNT",
        "count": len(first),
        "passes": 2,
        "pages": [p1, p2],
        "responseBytes": [b1, b2],
        "http": 200,
    }


def hold_row(reason):
    return {"state": "HOLD", "reason": reason if reason in REASON_CODES else "UNEXPECTED"}


def observe(repo, fetch, clock):
    repo_ok(repo)
    deadline = clock() + MAX_SECONDS
    try:
        code = lane_count(repo, "code", fetch, deadline, clock)
    except Hold as error:
        reason = error.args[0] if len(error.args) == 1 and type(error.args[0]) is str else "UNEXPECTED"
        code = hold_row(reason)
    except BaseException:
        code = hold_row("UNEXPECTED")
    complete = code["state"] == "STABLE_OPEN_COUNT"
    return {
        "state": "OBSERVED" if complete else "HOLD",
        "repo": REPOSITORIES[repo][1],
        "code": code,
        "dependabot": {"state": "UNASSESSED"},
        "codeScope": "OPEN_MAIN",
        "dependabotScope": "UNASSESSED",
        "snapshot": "NON_ATOMIC_REPEATED_IDS",
        "coverage": "UNASSESSED",
        "alertWrites": False,
        "detailsOutput": False,
        "credentialOutput": False,
    }


def job_authority(environ):
    repo = environ.get("GITHUB_REPOSITORY")
    repo_ok(repo)
    width = 40
    need(
        environ.get("GITHUB_REPOSITORY_OWNER") == "strmt7"
        and environ.get("GITHUB_REPOSITORY_ID") == str(REPOSITORIES[repo][0])
        and environ.get("GITHUB_REF") == "refs/heads/main"
        and environ.get("GITHUB_REF_TYPE") == "branch"
        and environ.get("GITHUB_API_URL") == "https://" + API_HOST
        and environ.get("GITHUB_SERVER_URL") == "https://github.com"
        and environ.get("GITHUB_RUN_ATTEMPT") == "1"
        and environ.get("GITHUB_EVENT_NAME") == "push"
        and environ.get("GITHUB_ACTOR") == "strmt7"
        and environ.get("GITHUB_TRIGGERING_ACTOR") == "strmt7"
        and environ.get("RUNNER_ENVIRONMENT") == "github-hosted"
        and environ.get("RUNNER_OS") == "Linux"
        and environ.get("RUNNER_ARCH") == "X64"
        and environ.get("GITHUB_WORKFLOW_REF")
        == repo + "/.github/workflows/flitz-code-alert-counts.yml@refs/heads/main"
        and environ.get("FLITZ_ALERT_COUNT_PUBLIC") == "true"
        and environ.get("FLITZ_ALERT_COUNT_CREATED") == "false"
        and environ.get("FLITZ_ALERT_COUNT_DELETED") == "false"
        and environ.get("FLITZ_ALERT_COUNT_FORCED") == "false",
        "AUTHORITY",
    )
    before = environ.get("FLITZ_ALERT_COUNT_BEFORE")
    required = environ.get("FLITZ_ALERT_COUNT_REQUIRED_PARENT")
    after = environ.get("FLITZ_ALERT_COUNT_AFTER")
    sha = environ.get("GITHUB_SHA")
    workflow_sha = environ.get("GITHUB_WORKFLOW_SHA")
    need(
        all(
            type(value) is str
            and len(value) == width
            and value != "0" * width
            and all(char in "0123456789abcdef" for char in value)
            for value in (before, required, after, sha, workflow_sha)
        ),
        "AUTHORITY",
    )
    need(before == required and after == sha == workflow_sha and before != after, "AUTHORITY")
    return repo


def tls_context(ssl_module):
    # The explicit floor is independent of CPython/OpenSSL build defaults.
    # No default context helper: the trust bundle and key logging are fixed.
    try:
        context = ssl_module.SSLContext(ssl_module.PROTOCOL_TLS_CLIENT)
        context.minimum_version = ssl_module.TLSVersion.TLSv1_2
        context.load_verify_locations(cafile="/etc/ssl/certs/ca-certificates.crt")
        need(
            context.minimum_version is ssl_module.TLSVersion.TLSv1_2
            and context.check_hostname is True
            and context.verify_mode == ssl_module.CERT_REQUIRED
            and context.keylog_filename is None,
            "TRANSPORT",
        )
    except Hold:
        raise
    except BaseException:
        raise Hold("TRANSPORT") from None
    return context


def api_connection_policy(http_client, ssl_module, context):
    """Fixed stock constructor and separate retained-owner pre-request gate."""
    try:
        https_type = http_client.HTTPSConnection
        response_type = http_client.HTTPResponse
        socket_module = http_client.socket
        create_connection = socket_module.create_connection
        context_type = ssl_module.SSLContext
        minimum = ssl_module.TLSVersion.TLSv1_2
        required = ssl_module.CERT_REQUIRED
        idle = http_client._CS_IDLE
        need(
            type(https_type) is type
            and type(response_type) is type
            and type(context_type) is type
            and type(context) is context_type
            and type(idle) is str
            and http_client.ssl is ssl_module
            and https_type.response_class is response_type
            and callable(create_connection),
            "TRANSPORT",
        )
    except Hold:
        raise
    except BaseException:
        raise Hold("TRANSPORT") from None

    def stock():
        need(
            http_client.HTTPSConnection is https_type
            and http_client.HTTPResponse is response_type
            and http_client.socket is socket_module
            and socket_module.create_connection is create_connection
            and http_client.ssl is ssl_module
            and ssl_module.SSLContext is context_type
            and ssl_module.TLSVersion.TLSv1_2 is minimum
            and ssl_module.CERT_REQUIRED is required
            and http_client._CS_IDLE is idle
            and https_type.response_class is response_type
            and type(context) is context_type
            and context.minimum_version is minimum
            and context.verify_mode is required
            and context.check_hostname is True
            and context.keylog_filename is None,
            "TRANSPORT",
        )

    def endpoint(host, timeout):
        need(
            type(host) is str
            and host == API_HOST
            and (type(timeout) is float or type(timeout) is int)
            and 0 < timeout <= 10,
            "TRANSPORT",
        )
        stock()

    def construct(host, timeout):
        endpoint(host, timeout)
        # No inspection or retirement here: fetch_page must retain the raw
        # returned object before any post-constructor validation can fail.
        return https_type(API_HOST, port=443, timeout=timeout, context=context)

    def check(connection, host, timeout):
        endpoint(host, timeout)
        need(type(connection) is https_type, "TRANSPORT")
        need(
            type(connection.host) is str
            and connection.host == API_HOST
            and type(connection.port) is int
            and connection.port == 443
            and type(connection.timeout) is type(timeout)
            and connection.timeout == timeout
            and connection._context is context
            and connection.source_address is None
            and connection.sock is None
            and connection._HTTPConnection__response is None
            and type(connection._HTTPConnection__state) is str
            and connection._HTTPConnection__state == idle
            and connection._method is None
            and type(connection._buffer) is list
            and not connection._buffer
            and type(connection.blocksize) is int
            and connection.blocksize == 8192
            and connection._tunnel_host is None
            and connection._tunnel_port is None
            and type(connection._tunnel_headers) is dict
            and not connection._tunnel_headers
            and connection._raw_proxy_headers is None
            and type(connection.debuglevel) is int
            and connection.debuglevel == 0
            and connection.response_class is response_type
            and connection._create_connection is create_connection
            and type(connection._http_vsn) is int
            and connection._http_vsn == 11
            and type(connection._http_vsn_str) is str
            and connection._http_vsn_str == "HTTP/1.1",
            "TRANSPORT",
        )
        stock()

    return construct, check


def main():
    try:
        repo = job_authority(os.environ)
        token = os.environ.pop(TOKEN_ENV, None)
        need(token_ok(token), "TOKEN")
        # No proxy, redirects, ambient CA overrides, external transport, token
        # retrieval, subprocess, package installation, or API mutation.
        context = tls_context(ssl)

        connection_factory, connection_check = api_connection_policy(http.client, ssl, context)

        def fetch(repo_, lane, pagination, remaining, deadline):
            need(repo_ == repo, "AUTHORITY")
            return fetch_page(
                repo, lane, pagination, remaining, deadline, token, connection_factory, connection_check, time.monotonic
            )

        result = observe(repo, fetch, time.monotonic)
    except Hold as error:
        reason = error.args[0] if len(error.args) == 1 and type(error.args[0]) is str else "UNEXPECTED"
        result = {
            "state": "HOLD",
            "reason": hold_row(reason)["reason"],
            "dependabot": {"state": "UNASSESSED"},
            "dependabotScope": "UNASSESSED",
            "coverage": "UNASSESSED",
            "alertWrites": False,
            "detailsOutput": False,
            "credentialOutput": False,
        }
    except BaseException:
        result = {
            "state": "HOLD",
            "reason": "UNEXPECTED",
            "dependabot": {"state": "UNASSESSED"},
            "dependabotScope": "UNASSESSED",
            "coverage": "UNASSESSED",
            "alertWrites": False,
            "detailsOutput": False,
            "credentialOutput": False,
        }
    print(
        "FLITZ_CODE_ALERT_COUNTS " + json.dumps(result, sort_keys=True, separators=(",", ":"), ensure_ascii=True),
        flush=True,
    )
    return 0 if result["state"] == "OBSERVED" else 78


if __name__ == "__main__":
    raise SystemExit(main())
