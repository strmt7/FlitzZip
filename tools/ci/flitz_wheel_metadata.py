"""One fixed metadata-only HTTPS acquisition, no wheel bytes or installation.

The caller must separately qualify hosted stock, CA and network scope, source
and fresh owned stage. This module has no command-line entrypoint and does not
write a file or run a child. The caller retains exact returned public metadata
and bundle bytes in its same-job private owner before any later qualification.
"""

from __future__ import annotations

import re
import ssl
import time
import urllib.error
import urllib.request

from flitz_wheel_inert import MAX_PROVENANCE, MAX_RELEASE, Hold, need, pep740_bundle, public_release

MAX_TOTAL_PUBLIC_METADATA = 3 * (MAX_RELEASE + MAX_PROVENANCE)
TIMEOUT_SECONDS = 12
DEADLINE_SECONDS = 90
CONTENT_LENGTH = re.compile(r"[1-9][0-9]{0,7}\Z")
FIXED_CA = "/etc/ssl/certs/ca-certificates.crt"
FIXED_METADATA_URLS = {
    "https://pypi.org/pypi/wcmatch/13.0.2/json": MAX_RELEASE,
    "https://pypi.org/integrity/wcmatch/13.0.2/wcmatch-13.0.2-py3-none-any.whl/provenance": MAX_PROVENANCE,
    "https://pypi.org/pypi/bracex/3.4/json": MAX_RELEASE,
    "https://pypi.org/integrity/bracex/3.4/bracex-3.4-py3-none-any.whl/provenance": MAX_PROVENANCE,
    "https://pypi.org/pypi/clang-format/23.1.8/json": MAX_RELEASE,
    (
        "https://pypi.org/integrity/clang-format/23.1.8/"
        "clang_format-23.1.8-py2.py3-none-manylinux_2_27_x86_64.manylinux_2_28_x86_64.whl/provenance"
    ): MAX_PROVENANCE,
}


class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        return None


def approved_opener():
    """Use only after exact current hosted TLS/CA and egress source admission."""
    context = ssl.create_default_context(cafile=FIXED_CA)
    need(context.check_hostname is True and context.verify_mode == ssl.CERT_REQUIRED, "tls-policy")
    return urllib.request.build_opener(
        urllib.request.ProxyHandler({}), NoRedirect(), urllib.request.HTTPSHandler(context=context)
    )


def single_header(headers, label, default=None):
    values = headers.get_all(label, [])
    if not values and default is not None:
        return default
    need(type(values) is list and len(values) == 1 and type(values[0]) is str, "metadata-header")
    return values[0]


def bounded_read(opener, url, cap, deadline):
    """Only a pre-enrolled exact public metadata URL supplied by the fixed owner.

    No redirects, retries, proxy fallback, authorization, cookies, compression,
    unknown extent, or data beyond the advertised exact finite body is accepted.
    """
    need(type(url) is str and type(cap) is int and FIXED_METADATA_URLS.get(url) == cap, "metadata-url")
    need(time.monotonic() < deadline, "metadata-deadline")
    mime = "application/json" if cap == MAX_RELEASE else "application/vnd.pypi.integrity.v1+json"
    request = urllib.request.Request(
        url,
        method="GET",
        headers={"Accept": mime, "Accept-Encoding": "identity", "User-Agent": "Flitz-internal-supply-chain-metadata/1"},
    )
    try:
        with opener.open(request, timeout=TIMEOUT_SECONDS) as response:
            need(response.geturl() == url and response.status == 200, "metadata-response")
            ctype = single_header(response.headers, "Content-Type")
            need(ctype.split(";", 1)[0].strip().lower() == mime, "metadata-type")
            need(
                single_header(response.headers, "Content-Encoding", "identity").lower() == "identity"
                and not response.headers.get_all("Transfer-Encoding", []),
                "metadata-encoding",
            )
            n = single_header(response.headers, "Content-Length")
            need(CONTENT_LENGTH.fullmatch(n) is not None and 0 < int(n) <= cap, "metadata-extent")
            expected = int(n)
            result = bytearray()
            while len(result) < expected:
                need(time.monotonic() < deadline, "metadata-deadline")
                b = response.read(min(65536, expected - len(result)))
                need(type(b) is bytes and 0 < len(b) <= expected - len(result), "metadata-short")
                result.extend(b)
            need(time.monotonic() < deadline and response.read(1) == b"", "metadata-eof")
            return bytes(result)
    except (urllib.error.URLError, TimeoutError, OSError, ssl.SSLError) as error:
        raise Hold("metadata-transport") from error


def collect(opener, authorities):
    """Exact caller-enrolled three roles only. No raw bytes in scalar receipt.

    Returned raw metadata and converted bundles remain private, for the later
    separately qualified cryptographic verification. This code must not be used
    as a general HTTP client. Authority is the immutable first-party recipe,
    not user-provided or provider-returned URLs.
    """
    need(
        type(authorities) is list and [a.get("name") for a in authorities] == ["wcmatch", "bracex", "clang-format"],
        "metadata-role-roster",
    )
    deadline = time.monotonic() + DEADLINE_SECONDS
    results = []
    all_public = 0
    for a in authorities:
        name, version, filename = (a[k] for k in ("name", "version", "filename"))
        release = f"https://pypi.org/pypi/{name}/{version}/json"
        provenance = f"https://pypi.org/integrity/{name}/{version}/{filename}/provenance"
        need((release, provenance) == (a["release_url"], a["provenance_url"]), "metadata-role-url")
        body = bounded_read(opener, release, MAX_RELEASE, deadline)
        public = public_release(body, a)
        prov = bounded_read(opener, provenance, MAX_PROVENANCE, deadline)
        bundle, parsed = pep740_bundle(prov, a)
        all_public += len(body) + len(prov)
        need(all_public <= MAX_TOTAL_PUBLIC_METADATA and time.monotonic() < deadline, "metadata-aggregate")
        results.append(
            {
                "name": name,
                "release_raw": body,
                "provenance_raw": prov,
                "bundle_raw": bundle,
                "scalar": {
                    "release": public,
                    "publish": parsed,
                    "supplier_wheel": False,
                    "crypto_verified": False,
                    "installed": False,
                    "activation": False,
                },
            }
        )
    need(len(results) == 3, "metadata-role-roster")
    return results
