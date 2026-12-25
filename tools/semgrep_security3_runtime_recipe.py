"""Read the exact isolated Semgrep security3 candidate recipe and selected Linux lock."""

import hashlib
import json
import os
import stat
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
REQUIREMENTS = ROOT / ".github/requirements"
MANIFEST = (61147, "0d48859af4769b793ff4224e262d4d6145c8b9d68b148767e49ea42d55ea7b19")
SELECTED = (6815, "0d4565098c89a08f27bdc8b4429d204c3a25fa3ab4d31e759cb1eb7e5c66614f")


def read_role(name, identity):
    path = REQUIREMENTS / name
    if path.resolve(strict=True) != path or path.is_symlink():
        raise ValueError("fixed runtime recipe role")
    before = path.lstat()
    if not stat.S_ISREG(before.st_mode) or before.st_nlink != 1 or before.st_size != identity[0]:
        raise ValueError("fixed runtime recipe regular role")

    def stamp(info):
        return (
            info.st_dev,
            info.st_ino,
            info.st_mode,
            info.st_nlink,
            info.st_size,
            info.st_mtime_ns,
            info.st_ctime_ns,
        )

    with os.fdopen(os.open(path, os.O_RDONLY | os.O_NOFOLLOW), "rb") as stream:
        if stamp(os.fstat(stream.fileno())) != stamp(before):
            raise ValueError("fixed runtime recipe handle")
        raw = stream.read(identity[0] + 1)
        if stamp(os.fstat(stream.fileno())) != stamp(before):
            raise ValueError("fixed runtime recipe stable handle")
    if stamp(path.lstat()) != stamp(before) or (len(raw), hashlib.sha256(raw).hexdigest()) != identity:
        raise ValueError("fixed runtime recipe identity")
    return raw


def recipe():
    value = json.loads(read_role("semgrep-security3-qualification.json", MANIFEST))
    read_role("requirements-semgrep-linux.txt", SELECTED)
    if (
        value["upstream_version"] != "1.190.0"
        or value["version"] != "1.190.0+flitzzip.security3"
        or value["mcp_after"] != "1.30.0"
        or value["wcmatch_after"] != "13.0.2"
        or value["bracex_lock"] != "3.4"
        or value["target_python"] != "3.14.11"
    ):
        raise ValueError("fixed runtime recipe candidate")
    return value
