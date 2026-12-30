"""Private compact-index compatibility and selected-member fixtures.

Only original neutral fixtures and seven independently measured, checksummed
Zstandard metadata frame literals. No codec invocation, subprocess, user data,
release, or default change. Existing first-party bounded file-owner primitives
retain their T2 source exactly. Hosted generation requires the fixed ordinary
Release CPU route; the ordinary component test is pure memory-only.
"""

from __future__ import annotations

import base64
import errno
import hashlib
import json
import os
import re
import shutil
import stat
import struct
import sys
import zlib
from pathlib import Path

NAME = "flitzzip_compact17_archive_fixture.py"
BASE = Path(__file__).absolute().parent
HOST_CHECKOUT = r"D:\a\FlitzZip\FlitzZip"
HOST_TEMP = r"D:\a\_temp"
RECEIPT_CAP = 65536
RESERVE = 3221225472
WINDOWS = os.name == "nt"
FLAGS = getattr(os, "O_CLOEXEC", 0) | getattr(os, "O_BINARY", 0) | getattr(os, "O_NOINHERIT", 0)
if os.name == "posix":
    FLAGS |= os.O_NOFOLLOW
elif not WINDOWS:
    raise SystemExit(78)
ACTIVE = None
COUNTS = {"directoriesCreated": 0, "writesClosed": 0, "readsClosed": 0, "scansClosed": 0}


class Hold(Exception):
    pass


class Unknown(Exception):
    pass


def need(ok, label):
    if not ok:
        raise Hold(label)


def certain(ok, label):
    if not ok:
        raise Unknown(label)


def sha(body):
    return hashlib.sha256(body).hexdigest()


def fields(info):
    named = (
        "st_dev",
        "st_ino",
        "st_mode",
        "st_nlink",
        "st_uid",
        "st_gid",
        "st_size",
        "st_mtime_ns",
        "st_ctime_ns",
    )
    if WINDOWS:
        named += ("st_file_attributes", "st_reparse_tag", "st_birthtime_ns")
    result = tuple(getattr(info, key) for key in named)
    certain(all(type(v) is int for v in result), "MARK_TYPE")
    return result


def plain(info, directory):
    kind = stat.S_ISDIR(info.st_mode) if directory else stat.S_ISREG(info.st_mode)
    if WINDOWS:
        kind = kind and (info.st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT) == 0
        kind = kind and info.st_reparse_tag == 0
    return kind and (directory or info.st_nlink == 1) and info.st_ino != 0


def cross_mark(named, held):
    # CPython Windows named ctime is creation time; fd ctime is change time.
    # Preserve both same-view marks and exact birthtime cross-view.
    return named == held if not WINDOWS else named[:8] + named[9:] == held[:8] + held[9:]


def chain(path):
    need(path.is_absolute(), "CANONICAL_PATH")
    for parent in (*reversed(path.parents), path):
        need(plain(parent.lstat(), True), "PLAIN_DIRECTORY")
    need(str(path.resolve(strict=True)) == str(path), "CANONICAL_PATH")


def reserve(kind, path, payload=None):
    global ACTIVE
    certain(ACTIVE is None, "OWNER_GRAPH")
    ACTIVE = {
        "kind": kind,
        "path": path,
        "attempted": False,
        "fd": None,
        "iterator": None,
        "payload": payload,
        "pending": None,
    }
    return ACTIVE


def retire(slot):
    global ACTIVE
    certain(ACTIVE is slot and slot["attempted"] and slot["fd"] is None and slot["iterator"] is None, "OWNER_GRAPH")
    slot["pending"] = None
    slot["payload"] = None
    ACTIVE = None


def close_fd(slot):
    fd = slot["fd"]
    certain(type(fd) is int and fd >= 0 and os.close(fd) is None, "FILE_CLOSE")
    try:
        os.fstat(fd)
    except OSError as exc:
        certain(exc.errno == errno.EBADF, "FILE_CLOSE")
    else:
        raise Unknown("FILE_CLOSE")
    slot["fd"] = None


def mkdir_new(path):
    chain(path.parent)
    slot = reserve("mkdir", path)
    slot["attempted"] = True
    certain(os.mkdir(path, 0o700) is None, "DIRECTORY_CREATE")
    chain(path)
    retire(slot)
    COUNTS["directoriesCreated"] += 1


def read_file(path, cap, expected=None, retain=False):
    chain(path.parent)
    initial = path.lstat()
    need(plain(initial, False) and 0 <= initial.st_size <= cap, "FILE_ADMISSION")
    need(str(path.resolve(strict=True)) == str(path), "CANONICAL_FILE")
    if expected is not None:
        need(type(expected) is bytes and initial.st_size == len(expected), "FILE_EXTENT")
    need(not retain or cap <= RECEIPT_CAP, "RETAIN_CAP")
    named = fields(initial)
    slot = reserve("read", path, bytearray() if retain else None)
    slot["expected"] = expected
    slot["attempted"] = True
    slot["fd"] = os.open(path, os.O_RDONLY | FLAGS)
    fd = slot["fd"]
    first = os.fstat(fd)
    held = fields(first)
    certain(plain(first, False) and cross_mark(named, held) and fields(path.lstat()) == named, "FILE_MARK")
    digest = hashlib.sha256()
    position = 0
    matched = True
    while position < initial.st_size:
        request = min(65536, initial.st_size - position)
        slot["pending"] = os.read(fd, request)
        block = slot["pending"]
        certain(type(block) is bytes and 0 < len(block) <= request, "FILE_READ")
        digest.update(block)
        if expected is not None and block != expected[position : position + len(block)]:
            matched = False
        if retain:
            slot["payload"].extend(block)
        position += len(block)
        slot["pending"] = None
    slot["pending"] = os.read(fd, 1)
    certain(
        slot["pending"] == b"" and fields(os.fstat(fd)) == held and fields(path.lstat()) == named, "FILE_EOF_REPEAT"
    )
    close_fd(slot)
    certain(fields(path.lstat()) == named, "FILE_POST_CLOSE")
    result = bytes(slot["payload"]) if retain else None
    retire(slot)
    COUNTS["readsClosed"] += 1
    need(matched, "FILE_BODY")
    return {"bytes": position, "sha256": digest.hexdigest()}, named, result


def write_close_mark(before, after, windows):
    if type(before) is not tuple or type(after) is not tuple or type(windows) is not bool:
        return False
    if windows:
        # Win32 File Times: last-write time can finalize when the writing handle closes.
        # Only mtime (field 7) may change here; every other named field remains exact.
        return len(before) == len(after) == 12 and before[:7] + before[8:] == after[:7] + after[8:]
    return len(before) == len(after) == 9 and before == after


def write_file(path, body, cap):
    chain(path.parent)
    need(type(body) is bytes and len(body) <= cap <= RECEIPT_CAP, "WRITE_CAP")
    slot = reserve("write", path, body)
    slot["offset"] = 0
    slot["attempted"] = True
    slot["fd"] = os.open(path, os.O_WRONLY | os.O_CREAT | os.O_EXCL | FLAGS, 0o400)
    fd = slot["fd"]
    first = os.fstat(fd)
    named = path.lstat()
    certain(
        plain(first, False) and plain(named, False) and first.st_size == 0 and cross_mark(fields(named), fields(first)),
        "WRITE_CREATED",
    )
    while slot["offset"] < len(body):
        offset = slot["offset"]
        slot["pending"] = body[offset : offset + 65536]
        count = os.write(fd, slot["pending"])
        certain(type(count) is int and 0 < count <= len(slot["pending"]), "WRITE_PROGRESS")
        slot["offset"] += count
        slot["pending"] = None
    final = os.fstat(fd)
    named = path.lstat()
    certain(
        plain(final, False)
        and plain(named, False)
        and final.st_size == len(body)
        and final.st_dev == first.st_dev
        and final.st_ino == first.st_ino
        and cross_mark(fields(named), fields(final)),
        "WRITE_FINAL",
    )
    close_fd(slot)
    post = path.lstat()
    post_mark = fields(post)
    certain(plain(post, False) and write_close_mark(fields(named), post_mark, WINDOWS), "WRITE_POST_CLOSE")
    retire(slot)
    COUNTS["writesClosed"] += 1
    observed, readback_mark, _ = read_file(path, cap, expected=body)
    certain(readback_mark == post_mark, "WRITE_READBACK_MARK")
    need(observed == {"bytes": len(body), "sha256": sha(body)}, "WRITE_READBACK")


def names_exact(path, expected):
    chain(path)
    need(type(expected) is tuple and len(expected) <= 100 and len(set(expected)) == len(expected), "ROSTER_SHAPE")
    before = fields(path.lstat())
    slot = reserve("directory", path, [])
    slot["attempted"] = True
    slot["iterator"] = os.scandir(path)
    while True:
        try:
            slot["pending"] = next(slot["iterator"])
        except StopIteration:
            break
        leaf = slot["pending"].name
        certain(type(leaf) is str and 0 < len(leaf) <= 255 and len(slot["payload"]) < len(expected), "ROSTER_CAP")
        slot["payload"].append(leaf)
        slot["pending"] = None
    certain(slot["iterator"].close() is None and fields(path.lstat()) == before, "DIRECTORY_REPEAT")
    slot["iterator"] = None
    observed = tuple(sorted(slot["payload"]))
    retire(slot)
    COUNTS["scansClosed"] += 1
    need(observed == tuple(sorted(expected)), "DIRECTORY_ROSTER")
    return before


FRAME_PINS = {
    "C12": [853, "68b9bfb82ce3485d6f07eec46cfe430cf999da22294de6638f55eaec27f4ce67"],
    "C13": [853, "43262adb72ea90a8aa977d02ca7dcae53de4792c968b3e57b1011bd561e8bab9"],
    "L01": [563, "867b564b668e5b7c6639d17e91e64fd51dd0b4d788a1dc8183415af0b06c24d0"],
    "L02": [565, "2bcc54314cb6e319240a49c61334b46695fae9a348413a157a095aa2e9a003a3"],
    "L03": [563, "46c8869957705023abc9f49b35d680e89dd39d1b8b2bba803f51f118903be748"],
    "lanes": [563, "585d053e1e9ba21740f4993bf445f2e6733d3abb23bbe1ee2118be87a5bd3845"],
    "plain": [853, "17a5f91e89b6e8fe932521ec187a551be2ed6f79eb22442de93d6c29237953b4"],
}
ARCHIVE_PINS = {
    "lanes-L01.flzip": [2329, "6ba927b63d6bf881bce991fd7ad81e9506760080f41f8bd4acedbfb16acde9d8"],
    "lanes-L02.flzip": [2331, "3670e2f5bb957a54db23da26fe9bb78fcaebcfca68e794e055682d8aa4cd1f35"],
    "lanes-L03.flzip": [2329, "aa14084078cd78d81bd1939ec3a37a1e561215a6eaf7277a63e890b7beadc2ea"],
    "lanes-L04.flzip": [2329, "6aa871f91ba857c0746ff964d571d5a09a2c75604aa66c32b0129605acdf6797"],
    "plain-C01.flzip": [2619, "4210dbafb797922219609cb396c2f220cd8c53dfd762dd5bc1ecb606a4a780fa"],
    "plain-C02.flzip": [2619, "9d7ea790e2ea551d95f9594b64d3bea2798b261dbbecb81cc45653e2777a6244"],
    "plain-C03.flzip": [2619, "517ca62d575fa01baf3993922e7a1e4c8767330ebe731cd4155ba9059aa88ad4"],
    "plain-C04.flzip": [2619, "7a0eff6fe6a34e3a0ab047c081965bfc1faa406a1a5da4e7ccff263a1de0ca56"],
    "plain-C05.flzip": [2619, "cdedc61b47052530a9e88d6c7b676c3eb884c1e7ff148b04878d296c3db57671"],
    "plain-C06.flzip": [2619, "5acf47d9b6debf7fdcf03b4cb3bed8bd87fc56d6db2e9833452d16784f442cba"],
    "plain-C07.flzip": [2619, "93258f9c0203803363c908ed807e89ca4e2794141af6c85f0015c8fcd311ba65"],
    "plain-C08.flzip": [5838, "16070056be231d9e090e13584f08df60a3b6b508fc935b281d1899626bfb5290"],
    "plain-C09.flzip": [2619, "5fd6af16e008f5b589fdcff7f21a62387dbeb4b85cd6e3924ca494070b55d1ca"],
    "plain-C10.flzip": [2619, "34658b463bed3c2d4131d7d2f098e5164b2e7def8b35749342bddaf7d4d39da7"],
    "plain-C11.flzip": [2620, "ccf5703a5e3047d262a7f0f841c243620fec507b0b1ebbf5d838fc7e276050eb"],
    "plain-C12.flzip": [2619, "8890148e3e035c0778fc96ca054c0f84d8980e9a1011b45bf2c46d508e8bd937"],
    "plain-C13.flzip": [2619, "881b9406e73d4159cd5c37cf10625e008f768c8b4ffe517129702d272fe22da6"],
    "plain-F01.flzip": [2619, "02381a1aedbff27b03bad6a48635790edbf14afcd6da0f5dfc0acb506fda59d4"],
    "plain-F02.flzip": [2619, "536a0f7b913b8c7321a630bafca12ffd1843a40c84f6fbf8e393db69cdc36756"],
    "plain-F03.flzip": [2619, "385c3aaa77b2c5a8e6f4aea26efd51eb993d8ecf5b26531883b0352201081bed"],
    "plain-F04.flzip": [2619, "7e49db3e3a389c94f46d034f285f3ea4b35576b1fdf33e3774a6dca5b1b4a465"],
    "plain-F05.flzip": [2619, "ad74c97b5ae132268ae3d40a52558db461a926e8c3171895e5b7fa4c2509a8e7"],
    "v16.flzip": [8951, "651533bb9a450531438fb847db2a08792545dbabced1b460e8c7edaf24ce8c77"],
    "v17-lanes-payload-other.flzip": [2329, "2ed6e3c9b2da0423658ac34fcac6f91441cd15bfc42166be109d34eb5bf5092f"],
    "v17-lanes-payload-target.flzip": [2329, "e9e24b8ead535f4b297e05e6c571fe75fa817c516b2a745ce0af762df79c5c93"],
    "v17-lanes.flzip": [2329, "0286e61cc8982295ec653312a29b8fae27e355291a631cefaae2f46bbc1a7984"],
    "v17-plain-footer16.flzip": [2619, "a56c6613b61aac734c68318d4f5f373a7e09805af8efb93d07d97c7536e3a17d"],
    "v17-plain-payload-other.flzip": [2619, "1e61dbfff5db77cf32970266bf265e27dbd51914026737b2f0c320c05396aab7"],
    "v17-plain-payload-target.flzip": [2619, "b47f57b2c1a8e092cb6904c3396489989e0b67a839affd76798a012d22b887c5"],
    "v17-plain.flzip": [2619, "519194b17c06f073f852d5af1896440f0f8ada7410eb598180cb759bdcc0d771"],
    "v3.flzip": [8951, "9e429e94de15527caa7323b891895bfbfc7f2f02a92185b04e849ac92dcc7db3"],
}
RAW_PINS = {
    "plain": [7209, "17cd40114ef60644d0cff8ec55ed30871135246d5290807396a5203dfb6c610b"],
    "lanes": [2140, "b09de62cc848fe3bc96cba25431167611f4d211af7ec97d585823d1b5df0f109"],
    "C12": [7209, "3aff8337bf102a15c5ba8bc73d9b7239853f2f612c2f33fd00756121922de8b3"],
    "C13": [7209, "fbe5fe60ff0cecb5aca903f9642108b582c37820d616e4292ef48d4b36fdc69b"],
    "L01": [2140, "f706ce2b1eb5f9de179abcac87c6a6b46287cffe6ccdf6318f9705fe11ca43e6"],
    "L02": [2140, "0c843ab890685c110530e65ac57a0450d231cf17c9778f46903bedb0c6311374"],
    "L03": [2141, "d77b0d5bdb5027baa3dba38b48593a7d703d506dead80a134f2e946d3bbfa35b"],
}
PAYLOAD_PINS = {
    "base": [1718, "c877344053c8a1fd0f372716b47b3cf179d26e2016b957e4559202508e97d70c"],
    "other": [1718, "d8c127878f2db898319b9ff795008e8ccaa62d2aad2098693ad589933a7ec5ca"],
    "target": [1718, "a7e514ffbcd89e8b3951f61eb3d97d3f59c067e87086c8f473075ccef91e4007"],
}
MEMBER_PINS = {
    "folder/empty.txt": [0, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"],
    "folder/member-000.bin": [17, "ec5e2b1538b71b2ed5b6b2029b83efb4895bf1a41cf8647c5b85c42a1a1ae788"],
    "folder/member-001.bin": [17, "b9019eb0093dea9a210631f7a35bcfc585a7f883c6e48dfa1b16a229186f58f4"],
    "folder/member-002.bin": [17, "1745bd1c5517da4648edd35608c39bd0681e8c78ff74947e32c559e218b53f35"],
    "folder/member-003.bin": [17, "e7c6be3284900e94abea802ce3272c26142feb95eff61cbccb8ba7228c586aa9"],
    "folder/member-004.bin": [17, "969e2a10dfe9fe69df8d3a6d29eecdd6637f4e530ba165f6b03103c1125bcc61"],
    "folder/member-005.bin": [17, "a9b809bce191a106ffbd24f837d3071ffc5b676339f03190e13be489c6aa34a5"],
    "folder/member-006.bin": [17, "04a287842c78d64f9418b010c729a4585e044390ac5a0bacc20d98c0de7e3021"],
    "folder/member-007.bin": [17, "55ea68bf89bef55452ace0434e768231e129207fb880426d0547a0bb06b18858"],
    "folder/member-008.bin": [17, "9f531b14649cc4cead481fb234453b465e5ebecde4685c4cc6f426388b69ad3a"],
    "folder/member-009.bin": [17, "d65b0f10bb69209787bc13fe73ba9822f8682ce9702743b8d0d1d32bf4adb377"],
    "folder/member-010.bin": [18, "54a43fb14eb552e2a49c8bc061c7fb36b634c5ebde4e1b948df7df613b5b7d28"],
    "folder/member-011.bin": [18, "c96d7500ad8b5e2c09972f2e09d2e1f41e0585042a08d6ad109dabd4746c6c06"],
    "folder/member-012.bin": [18, "44f1a22f8e80ddbebba386194099edf7a2610a32a0fcdf51bc2f6e408e8bd71a"],
    "folder/member-013.bin": [18, "8bf27912dc5da3994670adda691b71db097c7ecf87e07cf4f05f632f1b9fc1f9"],
    "folder/member-014.bin": [18, "0c8d1071b469478314b4314376c1461d8646b464ec795a938a85332eb56986c1"],
    "folder/member-015.bin": [18, "068b04cc75a57c39b4532a76782d7d63f6daec69fdfd16b9573788206380227b"],
    "folder/member-016.bin": [18, "6bf58cffb66acf124f00ba92db429271b7e48ff193f50e2eb562560bcf60f1c1"],
    "folder/member-017.bin": [18, "8b04898909485c6680e436f2550cf5459c7fbdd8692921c3b58feb3eeed2b002"],
    "folder/member-018.bin": [18, "bdbfbc51a62c7aa4efc2a77bc48d0e288ac149a3e71400fe4f2da9242e158f35"],
    "folder/member-019.bin": [18, "660a261f6e1581d23e3726b9314e66fa0540e0106086bbc9f50fadf1f525d756"],
    "folder/member-020.bin": [18, "9d3b6f67d6d842b7b82fd52511596df2f609aefe5e520497064b62695f5d8029"],
    "folder/member-021.bin": [18, "71c2a7bdb639aa838604d7e0888a77f4ba053ad6c907169ea785d11239149fdc"],
    "folder/member-022.bin": [18, "0c51381a80ae4bf4a141b20f3b3727ae57675173d72949ae540943e0a1605657"],
    "folder/member-023.bin": [18, "2e641a75f154a2ab34017ac5a93a383e95cd9173616d884772456da254c9a645"],
    "folder/member-024.bin": [18, "477f136f3a5e5489f367011f78bc7cd660330e33be5ca95a3331bb671d1f093b"],
    "folder/member-025.bin": [18, "76d9714d13049e397e5133378bd9033f4d24e61cc4c75f27fd19d15bea93dbc9"],
    "folder/member-026.bin": [18, "130fa7b49d5be672c165b19b42916ce8c931d89a8ccce38344e34214547762ee"],
    "folder/member-027.bin": [18, "c4fa7676dcca22515b2e10b5a88f2bd4e0f1e95fbe13d411227078d3f3adb34b"],
    "folder/member-028.bin": [18, "358159ea231425769a3e106f2e742f8402acda4209883585b6c45e9002f04d73"],
    "folder/member-029.bin": [18, "2adfd59b8aa20692eb6acd6ce0fe808d7c59b1fec0a536194c56090cc9064a04"],
    "folder/member-030.bin": [18, "d6b61f742da501a5894609ad1ccb30ac259f6cc313d167e6d3679045024217e4"],
    "folder/member-031.bin": [18, "9671f59f9f9afd667e87e49dfba01da97c8be5085b1fa63a5264cb532502980a"],
    "folder/member-032.bin": [18, "2a8de3def7cd4125dc509dc5f5c1eef9cc4610ddc6301c4aff96425365244c20"],
    "folder/member-033.bin": [18, "82271c9c63542149c65635f614f7643aacfc591eb1e11659e3ef34b4732c53fc"],
    "folder/member-034.bin": [18, "25361dde794ddb5dfae9bddbc7c945555ba6d9ae403839ee1dce035d416571b3"],
    "folder/member-035.bin": [18, "2e21d7b05e44d3e534227a8099cc4af15f9354ce72a375fe0758bbe7f49b1ee0"],
    "folder/member-036.bin": [18, "d0bbde1248b2456161103e7ff56ba6a1c88fafd01cea6b592a013fd1995f6d49"],
    "folder/member-037.bin": [18, "bb4776607ea6a22fe3667fa2a5b13c3e8f7fc4229b165c5783152802c29f87e9"],
    "folder/member-038.bin": [18, "07258920c2624373faf257f38319d2e7d9273dba8b90190a7c79dec37431b8eb"],
    "folder/member-039.bin": [18, "af712e588e6b1d0ba4a20ee0cfcacabc8a29633bbd881046768becc22fe224a0"],
    "folder/member-040.bin": [18, "fe69288cc2dc39a24477db843b992949d54f936151dd1f846a704fcd4ceb35aa"],
    "folder/member-041.bin": [18, "18f4c18fad036bab70301f1d9ec60760753e8a7654eb390bc6a57899558c8dbf"],
    "folder/member-042.bin": [18, "a87f38f53e1c265d10a3fb75cd0c6ffddcdad7eb91a8e655abea15fde55e04dc"],
    "folder/member-043.bin": [18, "0426b0d065cdb485e2d9f30504dd363c28617bedea7003feaa0aae1f15453d05"],
    "folder/member-044.bin": [18, "a3959974bc4d2a201483433239b98d9986458ea3433e549fd233391d0afe22d1"],
    "folder/member-045.bin": [18, "616c656ddd1f4c7f732cfa42890d7f0f402543e2e4630e9060438e39ce338aed"],
    "folder/member-046.bin": [18, "a1715fe56adf8bc07567c73bf7e2767b927d29437a0e1f861f2344c7dce6822a"],
    "folder/member-047.bin": [18, "6d6e8cf8f75e8d3f4108a3be7338fa52eebf674cdf5c5031f5b8ca9c4cf88824"],
    "folder/member-048.bin": [18, "1d15d00cfaae309077a0389ed691c1812d40e892396848c80309308d4473d7ae"],
    "folder/member-049.bin": [18, "50de8f92ee52de40941f252c809f0d7bba238aae0b4d3e3bbf8dba00fe935412"],
    "folder/member-050.bin": [18, "b7051b91ecc90a5816c7cffed0c094cc8f5360d5c96d5f8b62514bdfd8073ffb"],
    "folder/member-051.bin": [18, "4a6f42c7bfaa7283971100f6e09b877c2b3dad1e7f6068a9737ec5c561a11acf"],
    "folder/member-052.bin": [18, "aa4b5d1df3a4e3f6522adfcd11cb069921ad4b64c332df026200e747339f2e53"],
    "folder/member-053.bin": [18, "7eeae0f6bed4c07fc2befc4b7ed5ebb59b94d9dea5c7f83bcffa83f2eba4771f"],
    "folder/member-054.bin": [18, "1560c73b7851573f20300db79a6af21cf7f2ee6a01d32fa86e67eb8ac14e2869"],
    "folder/member-055.bin": [18, "e1ba3cb0ff260d7c0ec52653d5f326de39ce0a9eab66d60849ad2c8962882637"],
    "folder/member-056.bin": [18, "96f4d3aa6798e8cb874405d91dd69d6e5834bcc4fa484580292c1bfa88ca0365"],
    "folder/member-057.bin": [18, "cfe7371bc12e36d08be174ab381bcd49387a53021da55de4754d9f901d59f3cf"],
    "folder/member-058.bin": [18, "10110684085de1f297184307001f5964ac17a7b01adda6cebc28ffec57a7e06b"],
    "folder/member-059.bin": [18, "cda10377d11fe017773975de05a8f7c11e0fee158d36c0620103090007ea9f82"],
    "folder/member-060.bin": [18, "2fdb85a8baf230074e4421f00c2e51ef8b467c942120c90be4a6bbd78384f7e6"],
    "folder/member-061.bin": [18, "9f720f4c351ae00a2cb01ce56e632070835737e14d7ba025aa87e89687225b10"],
    "folder/member-062.bin": [18, "f4189c2664edc10d60494cc4747810d8feaf78f40c26dc6c44ba9d567543ad33"],
    "folder/member-063.bin": [18, "6f996ae1a53c36f67f4887aaa1a3fd003a94653da9f293f6a5c5c52c9a87ec0e"],
    "folder/member-064.bin": [18, "96f45b58aff7423738dfcee47709877cec4dabb188b8d6dd0efb3e70997323e2"],
    "folder/member-065.bin": [18, "90f721eb7ee27ebd7c2faf14efc10c04f92cd2a4988d80c28be9bf94f954e85a"],
    "folder/member-066.bin": [18, "89bc42443e36a4cdcae3e8c90e3e0ec9461e02c9b085a0702e9440b980002f9c"],
    "folder/member-067.bin": [18, "7ce95b613a29908189330a1c4fccc5688a708a9e6d0f13aa386e44aa33ff1a12"],
    "folder/member-068.bin": [18, "c311209f9b28dccc12f4228476e018919bfd362603009c93ee0db2b2e62cbe0b"],
    "folder/member-069.bin": [18, "82ad2352171f34b61ce6984e4e5e01a6f896a5852585da0aae03f35d1f4e3259"],
    "folder/member-070.bin": [18, "7d0ec002a8f0cc38d63519e854086f7f1e54132e40c28a90a122d41c6515450d"],
    "folder/member-071.bin": [18, "9c4cc74b8574832f78ef406f71ce2d1e2aa91405c7363ebecf47c5d7d87878f1"],
    "folder/member-072.bin": [18, "fa91709a56f5e6c4fb01b71a044d4eabccc50f7a8e542e72e1db984f1fb21f63"],
    "folder/member-073.bin": [18, "905cdbaff6b1b2a7838a3c63b78102819fae7bcaf7a00f14fdfc99d1bc37a7c7"],
    "folder/member-074.bin": [18, "896b4815a4dd5a1418c6975cb967a3fbeb33b62b6be76375ee55fd81b9fb137f"],
    "folder/member-075.bin": [18, "d9b89b037d7fac281d7158d8cb99254ab938cca14fc52074d821e6419d6f82c3"],
    "folder/member-076.bin": [18, "c6a537262925cd1315f0bc951dcb50a7a14c8889975bebec6b1c74b309bcb24c"],
    "folder/member-077.bin": [18, "4650dbadb066f54f7275184d6082b369dd14a54351fa957614d5684e79b49646"],
    "folder/member-078.bin": [18, "18a8cab79d6899d6f8e06b58343eb2ee6a901f689f6917a427189dedaf108390"],
    "folder/member-079.bin": [18, "5e12f08c80845868f608d0084cfc6c8e51e65803d5d4553c1a748de626e19f28"],
    "folder/member-080.bin": [18, "4d8d33f18dda55ac06bcfd269f47af47f374220786edbcae1fd73144b4ea85aa"],
    "folder/member-081.bin": [18, "37ba79663a2a17d05422d9a49da2c3f8faa637114feaf878d76b1e31828f5f21"],
    "folder/member-082.bin": [18, "163280e9229a216c021dde97de7f78d5b59a13123b9ce198dab10930a1a44903"],
    "folder/member-083.bin": [18, "138700122c2e8ab11e0c83ad0c77fd87861404ecf494e16e7d992a422d297c2a"],
    "folder/member-084.bin": [18, "6eae9116a1adece1102e5d781c5ae87a0fa6307a3a1d3dc2f1ee3d31278bcf8d"],
    "folder/member-085.bin": [18, "8c1618711b6466e9ea7f63cdde9cfb830eb2e272e67713c80b08e0b79e284c7c"],
    "folder/member-086.bin": [18, "06e3c8526cbbc8ff66eb73d8714b770c5e06087059c1d9b4b73973144a875332"],
    "folder/member-087.bin": [18, "21b301c60af029d9f0da48c4b0b56461b7d2b5d3544861ae0f2de571bbc94d8a"],
    "folder/member-088.bin": [18, "5859413b6d94336a959ccff503b53156d387cdfe83d25dba04305a70100cdb22"],
    "folder/member-089.bin": [18, "cd4a3627047dc70c2e0b4f88b264d03394e8229caa739f58c185ad0817009302"],
    "folder/member-090.bin": [18, "57c7b366368eb0bd697868f00855c216da8681972bfbe68a8c889ac58d48e011"],
    "folder/member-091.bin": [18, "6062a3475720fdeb78075c02a1dc9eeace813762780f6b32b94de2553178d6bf"],
    "folder/member-092.bin": [18, "d2f341cc79af50043bfee7646644ebaad7d1d17879962e4f6f80aa1486a91637"],
    "folder/member-093.bin": [18, "6afe41bb5f2783621ed5e6ff612f0f7fe212269deae2e1c43ad676006adc772c"],
    "folder/member-094.bin": [18, "f5587ad22607f5262aa74db9fe5e907821f095fd5de07ad9ebaa67010cc4845b"],
    "folder/member-095.bin": [18, "8b59069a1b9a16eceaf276ea9726544988fe7f23d670c155e7c263af3af6f24a"],
}
TARGETS = [
    (2, "full-extract", None, True),
    (3, "selected-extract", "folder/member-000.bin", True),
    (4, "selected-extract", "folder/member-047.bin", True),
    (5, "selected-extract", "folder/member-095.bin", True),
    (6, "selected-extract", "folder/empty.txt", True),
    (9, "full-extract", None, True),
    (10, "selected-extract", "folder/member-000.bin", True),
    (11, "selected-extract", "folder/member-047.bin", True),
    (12, "selected-extract", "folder/member-095.bin", True),
    (13, "selected-extract", "folder/empty.txt", True),
    (16, "full-extract", None, True),
    (17, "selected-extract", "folder/member-000.bin", True),
    (18, "selected-extract", "folder/member-047.bin", True),
    (19, "selected-extract", "folder/member-095.bin", True),
    (20, "selected-extract", "folder/empty.txt", True),
    (21, "selected-extract", "folder/", False),
    (22, "selected-extract", "folder/not-present.bin", False),
    (23, "selected-extract", "folder/Member-047.bin", False),
    (25, "selected-extract", "folder/member-047.bin", True),
    (27, "selected-extract", "folder/member-047.bin", False),
    (28, "selected-extract", "folder/", False),
    (29, "selected-extract", "folder/not-present.bin", False),
    (30, "selected-extract", "folder/Member-047.bin", False),
    (32, "selected-extract", "folder/member-047.bin", True),
    (34, "selected-extract", "folder/member-047.bin", False),
    (35, "selected-extract", "folder/member-047.bin", False),
    (36, "selected-extract", "folder/member-047.bin", False),
    (37, "selected-extract", "folder/member-047.bin", False),
    (38, "selected-extract", "folder/member-047.bin", False),
    (39, "selected-extract", "folder/member-047.bin", False),
    (40, "selected-extract", "folder/member-047.bin", False),
    (41, "selected-extract", "folder/member-047.bin", False),
    (42, "selected-extract", "folder/member-047.bin", False),
    (43, "selected-extract", "folder/member-047.bin", False),
    (44, "selected-extract", "folder/member-047.bin", False),
    (45, "selected-extract", "folder/member-047.bin", False),
    (46, "selected-extract", "folder/member-047.bin", False),
    (47, "selected-extract", "folder/member-047.bin", False),
    (48, "selected-extract", "folder/member-047.bin", False),
    (49, "selected-extract", "folder/member-047.bin", False),
    (50, "selected-extract", "folder/member-047.bin", False),
    (51, "selected-extract", "folder/member-047.bin", False),
    (52, "selected-extract", "folder/member-047.bin", False),
    (53, "selected-extract", "folder/member-047.bin", False),
    (54, "selected-extract", "folder/member-047.bin", False),
    (55, "selected-extract", "folder/member-047.bin", False),
    (56, "selected-extract", "folder/member-047.bin", False),
]
FRAME_BASE64 = {
    "C12": (
        "KLUv/WQpGz0aAEQoU1VaUBAAAABiAAAABwBmb2xkZXIvAQAQZW1wdHkudHh0FW1lbWJlci0wMDAuYmluABER/HVP"
        "RBExEWpFSDMyItAUQaozM0YkRt00ROWxIkM1VXOBJTQ2ZsnQLK03d1/gK9o4iM79lEo5mVjNkz0xMBKqEiIfj1kS"
        "Mby0L4guMs4OfoG3M+CYTobANPI72+JeNQQBrevlKTYWF7rssDcogYrrxzg6EJdUVzlMhqdTIDIwXuFMonIxcHd8"
        "pQUygs0trJwzlFsdq+s0pviIz3U1uG64yAI2ytTpwZs33ELZxuw47tPEeXw5AAJF9H4LMzASoH25azEkNk2+HDI2"
        "jBy3hTNIGiyw8jRaubnUbDVsL4nTGzZ+ldjagjeQA+jd9TiikvViZTm0BMVlEjQwxmfr+CQx2PHb/1My6kuK9soz"
        "/N268b00DgN+L5UjNSDoH5JUNjJSTpvNN0TEfpy6OFZVYyMqOWjDUyRdNTB6JtrjPTGMsOrkSjKeCrvt0zOwnIvq"
        "pDTCPx6OOjXUqS6JTTbmE3+A1Df4hU+HozgKBBRSODM5HIJiP0Q2MC7lic4WMUBzuclhMlLJ6MD4M2Rf2MePNHb8"
        "TaMRNYhqfaRmNprQLK3/N6xGHKqIOL7XARUYOdBBMRJvNzDipLjVDzH0MojSeDIGBYjZ2+EzGB7p3JY0Kr18uAg1"
        "PCtMv382TpEdtuY3YActsZE4cpYwDgE5hAAACXY4MJZrpE2IMaj9lEr/MrpHxUNmM8zR9UQRNN5yYCCPNfDkUCf4"
        "NgIGXgEuYTcUyDEpFjgmWSyWhjk4zxyR8TkwSiqVVpExXLylUeYybgb0WH8zgJDEXwg0kjNRO5Y1pKVhPOGBLagh"
        "mCTgja010ZdCBxJAIBAMBCFACDARZkgERUCEFeF+ukaPe9WYZxHle4ad6PdVGw+GvedAKbvoWBe8fsRrl+R9VRed"
        "HOreMOcsOtaCtx+Lni9he3nME0O9N8yZxRVITV475rVL2C5P88SQVHe0cxYae5HXjrz2TMhJav2ZYd0Zdp6Fxi6W"
        "Pj/w+hw7mFp/Mqx3UH4AgKJmRp6v1/qlMU8c6t4wZy4avqNRH8ABWtGFGUsoY380OXDUtp82YqgCN8rMuA=="
    ),
    "C13": (
        "KLUv/WQpGz0aADQoU1VaUBEAAABiAAAABwBmb2xkZXIvAQAQZW1wdHkudHh0FW1lbWJlci0wMDAuYmluABER/HVP"
        "RBERakVIMzIi0BRBqjMzRiRG3TRE5bEiQzVVc4ElNDZmydAsrTd3X+Ar2jiIzv2USjmZWM2TPTEwEqoSIh+PWRIx"
        "vLQviC4yzg5+gbcz4JhOhsA08jvb4l41BAGt6+UpNhYXuuywNyiBiuvHODoQl1RXOUyGp1MgMjBe4UyicjFwd3yl"
        "BTKCzS2snDOUWx2r6zSm+IjPdTW4brjIAjbK1OnBmzfcQtnG7Dju08R5fDkAAkX0fgszMBKgfblrMSQ2Tb4cMjaM"
        "HLeFM0gaLLDyNFq5udRsNWwvidMbNn6V2NqCN5AD6N31OKKS9WJlObQExWUSNDDGZ+v4JDHY8dv/UzLqS4r2yjP8"
        "3brxvTQOA34vlSM1IOgfklQ2MlJOm803RMR+nLo4VlVjIyo5aMNTJF01MHom2uM9MYyw6uRKMp4Ku+3TM7Cci+qk"
        "NMI/Ho46NdSpLolNNuYTf4DUN/iFT4ejOAoEFFI4MzkcgmI/RDYwLuWJzhYxQHO5yWEyUsnowPgzZF/Yx480dvxN"
        "oxE1iGp9pGY2mtAsrf83rEYcqog4vtcBFRg50EExEm83MOKkuNUPMfQyiNJ4MgYFiNnb4TMYHuncljQqvXy4CDU8"
        "K0y/fzZOkR225jdgBy2xkThyljAOATmEAAAJdjgwlmukTYgxqP2USv8yukfFQ2YzzNH1RBE03nJgII818ORQJ/g2"
        "AgZeAS5hNxTIMSkWOCZZLJaGOTjPHJHxOTBKKpVWkTFcvKVR5jJuBvRYfzOAkMRfCDSSM1E7ljWkpWE84YEsqCGY"
        "JOCNrTXRl0IHEkAgEAwEIUAIKBFmSARFQIQVIswPXdHnGOP1cF35C6+eNVHjt+GOP/JFKr1oMQcMO956X+R8c1ZV"
        "PWPeaOcY89pwpz+WHp8BNPL18I599KpTiwtCUgw1/npfMF297JgzIe7Y5xjx+vCOPXrVk5Qg09Xjjjlj3ujOGPNa"
        "Y/3Yo1edISjy9fAea5kHAIqaGXm+XstXjh3zjHmjnXEE/9WoCOAArejCjCWUsT+aHDjE20+7NlQBK+WZag=="
    ),
    "L01": (
        "KLUv/WRcBy0RAMQdWFVaTDAwMDFTVVpQEQAAAGIAAADGAogBYMAHZm9sZGVyLwcJZW1wdHkudHh0Bw5tZW1iZXIt"
        "MDAwLmJpbhAFMTIzNDU2Nzg5DwYxMjM0NTY3ODkBABESAPx1T0RqRUgz0BRBqkYkRt3lsSJDc4ElNMnQLK1f4Cva"
        "zv2USljNkz0iH49ZtC+ILg5+gbeYTobAO9viXq3r5SkXuuywgYrrxxCXVFeGp1Mg4Uyicnd8pQXNLaycWx2r6/iI"
        "z3VuuMgC1OnBm0LZxuzTxHl8RfR+C6B9uWs2Tb4cjBy3hRossPK5udRsL4nTG5XY2oID6N31kvViZQTFZRJn6/gk"
        "8dv/U0uK9srduvG9fi+VI+gfklRSTpvNxH6culVjIyrDUyRdJtrjPbDq5EoKu+3TnIvqpD8ejjqpLolNE3+A1IVP"
        "h6MUUjgzgmI/ROWJzhZzuclhyejA+F/Yx4/8TaMRan2kZtAsrf9GHKqI1wEVGEExEm+kuNUPMojSeIjZ2+Ee6dyW"
        "vXy4CCtMv3+RHbbmBy2xkZYwDgEAAAl2a6RNiP2USv9HxUNm0fVEEXJgII/kUCf4XgEuYcgxKRZZLJaGzxyR8SqV"
        "VpG8pVHmBvRYf5DEXwgzUTuWpWE84QAAAQAeANxAFQYZTIMEFBMwBRT3cRMGJRuAygD0BqBsACoD0BuAsgFUjBJw"
        "wDqAGRgCxoHBwBAwDgxmlSE0g+zscCG8DLjjwYbSBLdXfz0="
    ),
    "L02": (
        "KLUv/WRcBz0RAOQdU1VaTDAwMDFTVVpQEQAAAGIAAAD/////iAFgwAdmb2xkZXIvBwllbXB0eS50eHQHDm1lbWJl"
        "ci0wMDAuYmluEAUxMjM0NTY3ODkPBjEyMzQ1Njc4OQEAERIA/HVPRGpFSDPQFEGqRiRG3eWxIkNzgSU0ydAsrV/g"
        "K9rO/ZRKWM2TPSIfj1m0L4guDn6Bt5hOhsA72+JerevlKRe67LCBiuvHEJdUV4anUyDhTKJyd3ylBc0trJxbHavr"
        "+IjPdW64yALU6cGbQtnG7NPEeXxF9H4LoH25azZNvhyMHLeFGiyw8rm51GwvidMbldjaggPo3fWS9WJlBMVlEmfr"
        "+CTx2/9TS4r2yt268b1+L5Uj6B+SVFJOm83Efpy6VWMjKsNTJF0m2uM9sOrkSgq77dOci+qkPx6OOqkuiU0Tf4DU"
        "hU+HoxRSODOCYj9E5YnOFnO5yWHJ6MD4X9jHj/xNoxFqfaRm0Cyt/0YcqojXARUYQTESb6S41Q8yiNJ4iNnb4R7p"
        "3Ja9fLgIK0y/f5EdtuYHLbGRljAOAQAACXZrpE2I/ZRK/0fFQ2bR9UQRcmAgj+RQJ/heAS5hyDEpFlkslobPHJHx"
        "KpVWkbylUeYG9Fh/kMRfCDNRO5alYTzhAAABAB4A3EAVBhlMgwQUEzAFFPdxEwYlG4DKAPQGoGwAKgPQG4CyAVSM"
        "EnDAOoAZGALGgcHAEDAODGaVITSD7OxwIbwMuOPArDIGKNGCyg=="
    ),
    "L03": (
        "KLUv/WRdBy0RAMQdU1VaTDAwMDFTVVpQEQAAAGIAAADGAogBYMAHZm9sZGVyLwcJZW1wdHkudHh0Bw5tZW1iZXIt"
        "MDAwLmJpbhAFMTIzNDU2Nzg5DwYxMjM0NTY3ODkBABESAPx1T0RqRUgz0BRBqkYkRt3lsSJDc4ElNMnQLK1f4Cva"
        "zv2USljNkz0iH49ZtC+ILg5+gbeYTobAO9viXq3r5SkXuuywgYrrxxCXVFeGp1Mg4Uyicnd8pQXNLaycWx2r6/iI"
        "z3VuuMgC1OnBm0LZxuzTxHl8RfR+C6B9uWs2Tb4cjBy3hRossPK5udRsL4nTG5XY2oID6N31kvViZQTFZRJn6/gk"
        "8dv/U0uK9srduvG9fi+VI+gfklRSTpvNxH6culVjIyrDUyRdJtrjPbDq5EoKu+3TnIvqpD8ejjqpLolNE3+A1IVP"
        "h6MUUjgzgmI/ROWJzhZzuclhyejA+F/Yx4/8TaMRan2kZtAsrf9GHKqI1wEVGEExEm+kuNUPMojSeIjZ2+Ee6dyW"
        "vXy4CCtMv3+RHbbmBy2xkZYwDgEAAAl2a6RNiP2USv9HxUNm0fVEEXJgII/kUCf4XgEuYcgxKRZZLJaGzxyR8SqV"
        "VpG8pVHmBvRYf5DEXwgzUTuWpWE84QAAAQAeAN1AFQYZTIMEFBMwBRT3cRMGJRuAygD0BqBsACoD0BuAsgFUjBJw"
        "wDqAGRgCxoHBwBAwDgxmlSE0g+zscCG8DLjjwYbSBKFRE5U="
    ),
    "lanes": (
        "KLUv/WRcBy0RAMQdU1VaTDAwMDFTVVpQEQAAAGIAAADGAogBYMAHZm9sZGVyLwcJZW1wdHkudHh0Bw5tZW1iZXIt"
        "MDAwLmJpbhAFMTIzNDU2Nzg5DwYxMjM0NTY3ODkBABESAPx1T0RqRUgz0BRBqkYkRt3lsSJDc4ElNMnQLK1f4Cva"
        "zv2USljNkz0iH49ZtC+ILg5+gbeYTobAO9viXq3r5SkXuuywgYrrxxCXVFeGp1Mg4Uyicnd8pQXNLaycWx2r6/iI"
        "z3VuuMgC1OnBm0LZxuzTxHl8RfR+C6B9uWs2Tb4cjBy3hRossPK5udRsL4nTG5XY2oID6N31kvViZQTFZRJn6/gk"
        "8dv/U0uK9srduvG9fi+VI+gfklRSTpvNxH6culVjIyrDUyRdJtrjPbDq5EoKu+3TnIvqpD8ejjqpLolNE3+A1IVP"
        "h6MUUjgzgmI/ROWJzhZzuclhyejA+F/Yx4/8TaMRan2kZtAsrf9GHKqI1wEVGEExEm+kuNUPMojSeIjZ2+Ee6dyW"
        "vXy4CCtMv3+RHbbmBy2xkZYwDgEAAAl2a6RNiP2USv9HxUNm0fVEEXJgII/kUCf4XgEuYcgxKRZZLJaGzxyR8SqV"
        "VpG8pVHmBvRYf5DEXwgzUTuWpWE84QAAAQAeANxAFQYZTIMEFBMwBRT3cRMGJRuAygD0BqBsACoD0BuAsgFUjBJw"
        "wDqAGRgCxoHBwBAwDgxmlSE0g+zscCG8DLjjwYbSBJ379x8="
    ),
    "plain": (
        "KLUv/WQpGz0aAEQoU1VaUBEAAABiAAAABwBmb2xkZXIvAQAQZW1wdHkudHh0FW1lbWJlci0wMDAuYmluABER/HVP"
        "RBExEWpFSDMyItAUQaozM0YkRt00ROWxIkM1VXOBJTQ2ZsnQLK03d1/gK9o4iM79lEo5mVjNkz0xMBKqEiIfj1kS"
        "Mby0L4guMs4OfoG3M+CYTobANPI72+JeNQQBrevlKTYWF7rssDcogYrrxzg6EJdUVzlMhqdTIDIwXuFMonIxcHd8"
        "pQUygs0trJwzlFsdq+s0pviIz3U1uG64yAI2ytTpwZs33ELZxuw47tPEeXw5AAJF9H4LMzASoH25azEkNk2+HDI2"
        "jBy3hTNIGiyw8jRaubnUbDVsL4nTGzZ+ldjagjeQA+jd9TiikvViZTm0BMVlEjQwxmfr+CQx2PHb/1My6kuK9soz"
        "/N268b00DgN+L5UjNSDoH5JUNjJSTpvNN0TEfpy6OFZVYyMqOWjDUyRdNTB6JtrjPTGMsOrkSjKeCrvt0zOwnIvq"
        "pDTCPx6OOjXUqS6JTTbmE3+A1Df4hU+HozgKBBRSODM5HIJiP0Q2MC7lic4WMUBzuclhMlLJ6MD4M2Rf2MePNHb8"
        "TaMRNYhqfaRmNprQLK3/N6xGHKqIOL7XARUYOdBBMRJvNzDipLjVDzH0MojSeDIGBYjZ2+EzGB7p3JY0Kr18uAg1"
        "PCtMv382TpEdtuY3YActsZE4cpYwDgE5hAAACXY4MJZrpE2IMaj9lEr/MrpHxUNmM8zR9UQRNN5yYCCPNfDkUCf4"
        "NgIGXgEuYTcUyDEpFjgmWSyWhjk4zxyR8TkwSiqVVpExXLylUeYybgb0WH8zgJDEXwg0kjNRO5Y1pKVhPOGBLagh"
        "mCTgja010ZdCBxJAIBAMBCFACDARZkgERUCEFeF+ukaPe9WYZxHle4ad6PdVGw+GvedAKbvoWBe8fsRrl+R9VRed"
        "HOreMOcsOtaCtx+Lni9he3nME0O9N8yZxRVITV475rVL2C5P88SQVHe0cxYae5HXjrz2TMhJav2ZYd0Zdp6Fxi6W"
        "Pj/w+hw7mFp/Mqx3UH4AgKJmRp6v1/qlMU8c6t4wZy4avqNRH8ABWtGFGUsoY380OXDUtp82YqgCG+chuw=="
    ),
}


def hosted_profile(run_id, attempt, actions, repo, owner, actor, trigger, event, ref, workspace, temp):
    return (
        type(run_id) is str
        and re.fullmatch(r"[1-9][0-9]{0,19}", run_id) is not None
        and all(
            type(value) is str for value in (attempt, actions, repo, owner, actor, trigger, event, ref, workspace, temp)
        )
        and (attempt, actions, repo, owner, actor, trigger, event, ref, workspace, temp)
        == (
            "1",
            "true",
            "strmt7/FlitzZip",
            "strmt7",
            "strmt7",
            "strmt7",
            "push",
            "refs/heads/main",
            HOST_CHECKOUT,
            HOST_TEMP,
        )
    )


def pair(body):
    return [len(body), sha(body)]


def require_pair(body, expected, label):
    need(type(body) is bytes and pair(body) == expected, label)


def entries():
    files = {"folder/": None, "folder/empty.txt": b""}
    files.update({f"folder/member-{i:03d}.bin": f"original member {i}".encode("ascii") for i in range(96)})
    need(len(files) == 98 and set(MEMBER_PINS) == {k for k, v in files.items() if v is not None}, "FIXTURE_ROSTER")
    for key, body in files.items():
        if body is not None:
            require_pair(body, MEMBER_PINS[key], "MEMBER_FORMULA")
    return files


def variable(value):
    out = bytearray()
    while value >= 128:
        out.append((value & 127) | 128)
        value >>= 7
    out.append(value)
    return bytes(out)


def representations(files):
    payload = bytearray()
    header = struct.pack("<4sII", b"SUZP", 17, len(files))
    raw = bytearray(header)
    lanes = [bytearray() for _ in range(12)]
    previous = b""
    for name, data in files.items():
        path = name.encode("ascii")
        content = data or b""
        flag = int(data is None)
        count = int(bool(content))
        crc = zlib.crc32(content)
        raw.extend(struct.pack("<H", len(path)) + path)
        raw.extend(struct.pack("<BQQQII", flag, len(content), len(payload), len(content), crc, count))
        if count:
            raw.extend(struct.pack("<BBIQI", 0, 0, len(content), 0, len(content)))
        common = next(
            (i for i, (a, b) in enumerate(zip(path, previous, strict=False)) if a != b), min(len(path), len(previous))
        )
        lanes[0].extend(variable(common) + variable(len(path) - common) + path[common:])
        lanes[1].append(flag)
        lanes[2].extend(variable(len(content)))
        lanes[3].append(0)
        lanes[4].append(0)
        lanes[5].extend(struct.pack("<I", crc))
        lanes[6].append(count)
        if count:
            for i in (8, 9, 10):
                lanes[i].append(0)
            lanes[11].extend(b"\0\0")
        previous = path
        payload.extend(content)
    lengths = [len(lane) for lane in lanes]
    need(lengths == [710, 98, 98, 98, 98, 392, 98, 0, 96, 96, 96, 192], "LANE_FORMULA")
    transformed = b"SUZL0001" + header + struct.pack("<12I", *lengths) + b"".join(lanes)
    return bytes(payload), bytes(raw), transformed


def frame_shape(body, decoded):
    need(
        type(body) is bytes and 10 <= len(body) <= 8192 and type(decoded) is int and 1 <= decoded <= 7209, "FRAME_BOUND"
    )
    need(body[:4] == b"\x28\xb5\x2f\xfd", "FRAME_MAGIC")
    flag = body[4] >> 6
    need((body[4] & 63) == 36, "FRAME_FLAGS")
    n = (1, 2, 4, 8)[flag]
    i = 5 + n
    need(i + 3 <= len(body) - 4, "FRAME_EXTENT")
    size = int.from_bytes(body[5:i], "little") + (256 if flag == 1 else 0)
    need(size == decoded, "FRAME_SIZE")
    block = int.from_bytes(body[i : i + 3], "little")
    kind = (block >> 1) & 3
    extent = block >> 3
    need(block & 1 and kind != 3 and extent <= min(size, 131072), "FRAME_BLOCK")
    need(i + 3 + (1 if kind == 1 else extent) + 4 == len(body), "FRAME_EOF")


def build_archives(files):
    payload, plain, lanes = representations(files)
    need(zlib.crc32(plain) == 868001087, "RAW_CRC")
    other = bytes([payload[0] ^ 1]) + payload[1:]
    target = payload[:836] + bytes([payload[836] ^ 1]) + payload[837:]
    for key, body in (("base", payload), ("other", other), ("target", target)):
        require_pair(body, PAYLOAD_PINS[key], "PAYLOAD_FORMULA")
    c12 = plain[:4] + struct.pack("<I", 16) + plain[8:]
    needle = b"folder/member-001.bin"
    need(plain.count(needle) == 1, "RAW_PATH")
    c13 = plain.replace(needle, b"folder/member-000.bin", 1)
    raw = {
        "plain": plain,
        "lanes": lanes,
        "C12": c12,
        "C13": c13,
        "L01": b"X" + lanes[1:],
        "L02": lanes[:20] + struct.pack("<I", 4294967295) + lanes[24:],
        "L03": lanes + b"\0",
    }
    frames = {}
    need(set(raw) == set(RAW_PINS) == set(FRAME_PINS) == set(FRAME_BASE64), "FRAME_ROSTER")
    for key, data in raw.items():
        require_pair(data, RAW_PINS[key], "RAW_FORMULA")
        frame = base64.b64decode(FRAME_BASE64[key], validate=True)
        require_pair(frame, FRAME_PINS[key], "FRAME_PIN")
        need(base64.b64encode(frame).decode("ascii") == FRAME_BASE64[key], "FRAME_BASE64")
        frame_shape(frame, len(data))
        frames[key] = frame
    need(sum(map(len, frames.values())) == 4813, "FRAME_COUNT")
    crc = zlib.crc32(plain)

    def envelope(tag, rep, raw_bytes=7209, decoded=None, check=None, magic=b"SUZC", version=17):
        decoded = len(raw[tag]) if decoded is None else decoded
        check = crc if check is None else check
        return struct.pack("<4sIIIII", magic, version, rep, raw_bytes, decoded, check) + frames[tag]

    def archive(data, stored, magic=b"SUZF", version=17, off=1718, size=None):
        return data + stored + struct.pack("<4sIQQ", magic, version, off, len(stored) if size is None else size)

    old3 = plain[:4] + struct.pack("<I", 3) + plain[8:]
    first, second = envelope("plain", 0), envelope("lanes", 1)
    out = {
        "v3.flzip": archive(payload, old3, version=3),
        "v16.flzip": archive(payload, c12, version=16),
        "v17-plain.flzip": archive(payload, first),
        "v17-lanes.flzip": archive(payload, second),
        "v17-plain-footer16.flzip": archive(payload, first, version=16),
    }
    for key, stored in (("plain", first), ("lanes", second)):
        for variant, data in (("other", other), ("target", target)):
            out[f"v17-{key}-payload-{variant}.flzip"] = archive(data, stored)
    out.update(
        {
            "plain-F01.flzip": archive(payload, first, magic=b"SUYX"),
            "plain-F02.flzip": archive(payload, first, version=0),
            "plain-F03.flzip": archive(payload, first, version=19),
            "plain-F04.flzip": archive(payload, first, off=1719),
            "plain-F05.flzip": archive(payload, first, size=len(first) + 1),
            "plain-C01.flzip": archive(payload, envelope("plain", 0, magic=b"SUYX")),
            "plain-C02.flzip": archive(payload, envelope("plain", 0, version=16)),
            "plain-C03.flzip": archive(payload, envelope("plain", 2)),
            "plain-C04.flzip": archive(payload, envelope("plain", 0, raw_bytes=4095)),
            "plain-C05.flzip": archive(payload, envelope("plain", 0, raw_bytes=8388609)),
            "plain-C06.flzip": archive(payload, envelope("plain", 0, decoded=0)),
            "plain-C07.flzip": archive(payload, envelope("plain", 0, decoded=8388609)),
            "plain-C08.flzip": archive(payload, struct.pack("<4sIIIII", b"SUZC", 17, 0, 4096, 4096, crc) + bytes(4072)),
            "plain-C09.flzip": archive(payload, envelope("plain", 0, decoded=7208)),
            "plain-C10.flzip": archive(payload, envelope("plain", 0, check=crc ^ 1)),
            "plain-C11.flzip": archive(payload, first + b"\0"),
            "plain-C12.flzip": archive(payload, envelope("C12", 0, check=zlib.crc32(c12))),
            "plain-C13.flzip": archive(payload, envelope("C13", 0, check=zlib.crc32(c13))),
            "lanes-L04.flzip": archive(payload, envelope("lanes", 1, decoded=2141)),
        }
    )
    for key in ("L01", "L02", "L03"):
        out[f"lanes-{key}.flzip"] = archive(payload, envelope(key, 1))
    need(len(out) == 31 and set(out) == set(ARCHIVE_PINS) and sum(map(len, out.values())) == 95045, "ARCHIVE_ROSTER")
    for key, body in out.items():
        require_pair(body, ARCHIVE_PINS[key], "ARCHIVE_FORMULA")
    return out


def target_plan(files):
    success = {}
    refused = []
    need(len(TARGETS) == 47 and len({row[0] for row in TARGETS}) == 47, "TARGET_ROSTER")
    for ordinal, mode, member, expect in TARGETS:
        name = f"case-{ordinal:02d}"
        if expect:
            selected = (
                {k.removeprefix("folder/"): v for k, v in files.items() if v is not None}
                if mode == "full-extract"
                else {member.removeprefix("folder/"): files[member]}
            )
            need(bool(selected) and all(type(v) is bytes for v in selected.values()), "TARGET_FORMULA")
            success[name] = selected
        else:
            refused.append(name)
    need(len(success) == 17 and len(refused) == 30 and sum(map(len, success.values())) == 305, "TARGET_DENOMINATOR")
    need(sum(len(v) for rows in success.values() for v in rows.values()) == 5349, "TARGET_BYTES")
    return success, refused


def absent(path):
    chain(path.parent)
    try:
        path.lstat()
    except FileNotFoundError:
        return
    raise Hold("TARGET_PRESENT")


def hosted_scope():
    need(WINDOWS and Path(__file__).name == NAME and str(BASE) == HOST_CHECKOUT + "\\tools\\ci", "HOST_SCOPE")
    need(sys.flags.isolated == 1 and sys.dont_write_bytecode, "HOST_FLAGS")
    values = tuple(
        os.environ.get(key)
        for key in (
            "GITHUB_RUN_ID",
            "GITHUB_RUN_ATTEMPT",
            "GITHUB_ACTIONS",
            "GITHUB_REPOSITORY",
            "GITHUB_REPOSITORY_OWNER",
            "GITHUB_ACTOR",
            "GITHUB_TRIGGERING_ACTOR",
            "GITHUB_EVENT_NAME",
            "GITHUB_REF",
            "GITHUB_WORKSPACE",
            "RUNNER_TEMP",
        )
    )
    need(hosted_profile(*values), "HOSTED_PROFILE")
    expected = os.environ.get("FLITZZIP_COMPACT17_FIXTURE_SHA")
    need(type(expected) is str and re.fullmatch(r"[0-9a-f]{64}", expected) is not None, "HOST_SOURCE_PIN")
    source = BASE / NAME
    seen, mark, body = read_file(source, RECEIPT_CAP, retain=True)
    need(seen == {"bytes": len(body), "sha256": expected} and len(body) > 0, "HOST_SOURCE_PIN")
    arena = Path(HOST_TEMP + "\\flitzzip-compact17-" + values[0] + "-1")
    chain(arena.parent)
    free = shutil.disk_usage(arena.parent).free
    need(type(free) is int and free >= RESERVE, "PRIVATE_FREE_RESERVE")
    return arena, source, seen, mark, body


def identity(path):
    chain(path)
    mark = fields(path.lstat())
    return [mark[0], mark[1], mark[-1]]


def json_body(value):
    return (json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True) + "\n").encode("ascii")


def closed_json(body):
    def pairs(xs):
        result = {}
        for key, value in xs:
            need(type(key) is str and key not in result, "JSON_DUPLICATE")
            result[key] = value
        return result

    need(type(body) is bytes and body.isascii(), "JSON_FRAME")
    value = json.loads(
        body, object_pairs_hook=pairs, parse_constant=lambda _: (_ for _ in ()).throw(Hold("JSON_FRAME"))
    )
    need(type(value) is dict and json_body(value) == body, "JSON_CANONICAL")
    return value


def generate_hosted():
    arena, source, seen, mark, source_body = hosted_scope()
    files = entries()
    archives = build_archives(files)
    target_plan(files)
    mkdir_new(arena)
    mkdir_new(arena / "archives")
    mkdir_new(arena / "results")
    marks = {}
    for name, body in sorted(archives.items()):
        path = arena / "archives" / name
        write_file(path, body, 8951)
        marks[name] = list(fields(path.lstat()))
    repeat, after, _ = read_file(source, RECEIPT_CAP, expected=source_body)
    certain(after == mark and repeat == seen, "HOST_SOURCE_REPEAT")
    receipt = {
        "schema": "ZIP_COMPACT17_HOSTED_STAGE_R0",
        "root": identity(arena),
        "source": seen,
        "sourceMark": list(mark),
        "archiveMarks": marks,
        "archivePins": ARCHIVE_PINS,
    }
    raw = json_body(receipt)
    write_file(arena / "stage.json", raw, RECEIPT_CAP)
    names_exact(arena / "archives", tuple(archives))
    names_exact(arena / "results", ())
    names_exact(arena, ("archives", "results", "stage.json"))
    need(
        COUNTS == {"directoriesCreated": 3, "writesClosed": 32, "readsClosed": 34, "scansClosed": 3},
        "STAGE_DENOMINATOR",
    )
    print(
        json_body(
            {
                "state": "ZIP_COMPACT17_HOSTED_STAGE_READY",
                "source": seen,
                "archiveCount": 31,
                "archiveBytes": 95045,
                "receipt": pair(raw),
                "root": receipt["root"],
                "owner": COUNTS,
            }
        ).decode("ascii"),
        end="",
    )


def final_hosted(receipt_sha):
    need(type(receipt_sha) is str and re.fullmatch(r"[0-9a-f]{64}", receipt_sha) is not None, "RECEIPT_SHA")
    arena, source, seen, mark, source_body = hosted_scope()
    files = entries()
    archives = build_archives(files)
    positive, refused = target_plan(files)
    observed, _, raw = read_file(arena / "stage.json", RECEIPT_CAP, retain=True)
    need(observed["sha256"] == receipt_sha, "RECEIPT_SHA")
    receipt = closed_json(raw)
    need(
        set(receipt) == {"schema", "root", "source", "sourceMark", "archiveMarks", "archivePins"}
        and receipt["schema"] == "ZIP_COMPACT17_HOSTED_STAGE_R0"
        and receipt["root"] == identity(arena)
        and receipt["source"] == seen
        and receipt["sourceMark"] == list(mark)
        and receipt["archivePins"] == ARCHIVE_PINS
        and set(receipt["archiveMarks"]) == set(archives),
        "RECEIPT_SHAPE",
    )
    names_exact(arena, ("archives", "results", "stage.json"))
    names_exact(arena / "archives", tuple(archives))
    names_exact(arena / "results", tuple(positive))
    for name, body in sorted(archives.items()):
        observed, current, _ = read_file(arena / "archives" / name, 8951, expected=body)
        need([observed["bytes"], observed["sha256"]] == ARCHIVE_PINS[name], "ARCHIVE_REPEAT")
        certain(list(current) == receipt["archiveMarks"][name], "ARCHIVE_MARK_REPEAT")
    restored = 0
    logical = 0
    for name, bodies in sorted(positive.items()):
        target = arena / "results" / name
        names_exact(target, ("folder",))
        names_exact(target / "folder", tuple(bodies))
        for leaf, body in sorted(bodies.items()):
            observed, _, _ = read_file(target / "folder" / leaf, 18, expected=body)
            need(observed == {"bytes": len(body), "sha256": sha(body)}, "TARGET_BODY")
            restored += 1
            logical += len(body)
    for name in refused:
        absent(arena / "results" / name)
    repeated, after, _ = read_file(source, RECEIPT_CAP, expected=source_body)
    certain(after == mark and repeated == seen, "HOST_SOURCE_REPEAT")
    need(
        restored == 305
        and logical == 5349
        and COUNTS == {"directoriesCreated": 0, "writesClosed": 0, "readsClosed": 339, "scansClosed": 37},
        "FINAL_DENOMINATOR",
    )
    print(
        json_body(
            {
                "state": "ZIP_COMPACT17_HOSTED_FINAL_READY",
                "source": seen,
                "archiveCount": 31,
                "archiveBytes": 95045,
                "receiptSHA": receipt_sha,
                "root": receipt["root"],
                "successTargets": 17,
                "refusedTargetsAbsent": 30,
                "restoredFiles": restored,
                "restoredBytes": logical,
                "owner": COUNTS,
            }
        ).decode("ascii"),
        end="",
    )


def pure_test():
    files = entries()
    build_archives(files)
    target_plan(files)
    need(
        COUNTS == {"directoriesCreated": 0, "writesClosed": 0, "readsClosed": 0, "scansClosed": 0} and ACTIVE is None,
        "PURE_OWNER",
    )
    print(
        "ZIP_COMPACT17_FIXTURE_PURE PASS frames=7 archives=31 wire=95045 members=98 targets=47 files=305 restored=5349 "
        "codec=NO native=NO io=NO"
    )


def main():
    args = sys.argv[1:]
    if args == ["profile-test"]:
        pure_test()
    elif args == ["hosted-stage"]:
        generate_hosted()
    elif len(args) == 2 and args[0] == "hosted-final":
        final_hosted(args[1])
    else:
        raise Hold("ARGS")


if __name__ == "__main__":
    try:
        main()
    except Hold as exc:
        if ACTIVE is not None:
            print("ZIP_COMPACT17 UNKNOWN RETAINED_OWNER", file=sys.stderr)
            raise SystemExit(79) from None
        print("ZIP_COMPACT17 HOLD " + str(exc), file=sys.stderr)
        raise SystemExit(78) from None
    except BaseException:
        print("ZIP_COMPACT17 UNKNOWN RETAINED_OR_UNQUALIFIED", file=sys.stderr)
        raise SystemExit(79) from None
