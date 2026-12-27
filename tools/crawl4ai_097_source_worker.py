import hashlib
import sys
import urllib.error
import urllib.request

SOURCE_URL = (
    "https://files.pythonhosted.org/packages/85/1f/"
    "4aab8f72eca4f715599a29e8577c2b184a5da41dc5c9878930dcda1c8094/crawl4ai-0.9.7.tar.gz"
)
SOURCE_PIN = (623274, "ed392f4e3295b9f966d1b1e64a6d71b576c40fa2efd25d535c71ef417347714d")


class RejectRedirects(urllib.request.HTTPRedirectHandler):
    def http_error_302(self, req, fp, code, msg, headers):
        # Never inspect Location or dispatch a successor, even for malformed headers.
        fp.close()
        raise ValueError("Crawl4AI source redirect refused")

    http_error_301 = http_error_303 = http_error_307 = http_error_308 = http_error_302


def transfer(url, expected, sink):
    request = urllib.request.Request(url, headers={"Accept": "application/octet-stream"})
    transport = urllib.request.build_opener(urllib.request.ProxyHandler({}), RejectRedirects())
    try:
        response = transport.open(request, timeout=60)
    except urllib.error.HTTPError as error:
        # Nonredirect error responses are still owned streams.
        error.close()
        raise ValueError("Crawl4AI source HTTP response refused") from None
    with response:
        if response.status != 200 or response.url != url:
            raise ValueError("Crawl4AI source response differs from the pinned endpoint")
        remaining = expected[0]
        digest = hashlib.sha256()
        while chunk := response.read1(min(65536, remaining + 1)):
            remaining -= len(chunk)
            if remaining < 0:
                raise ValueError("Crawl4AI source download exceeds pinned length")
            digest.update(chunk)
            if sink.write(chunk) != len(chunk):
                raise ValueError("Crawl4AI source write incomplete")
        if remaining != 0 or digest.hexdigest() != expected[1]:
            raise ValueError("Crawl4AI source download differs from pinned extent or digest")
    sink.flush()


if __name__ == "__main__":
    try:
        if len(sys.argv) != 1:
            raise ValueError("Unexpected source worker arguments")
        transfer(SOURCE_URL, SOURCE_PIN, sys.stdout.buffer)
    except BaseException:
        # The parent admits only natural zero; never emit server/exception details.
        raise SystemExit(78) from None
