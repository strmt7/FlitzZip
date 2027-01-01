set -euo pipefail
set +x
flitz_r4_read_rc=0
LC_ALL=C IFS= read -r -d '' -n 4064 FLITZ_R4_CLOSEFROM_SOURCE <<'FLITZ_R4_EXACT_FLITZ_R4_CLOSEFROM_SOURCE' || flitz_r4_read_rc=$?
"""Fixed one-child CLOSEFROM isolation for the inert R4 transport parent only."""
import os
import sys

PYTHON = "/usr/bin/python3.14"
WORK = "/home/runner/work/FlitzZip/FlitzZip"
STAGE_PREFIX = "/home/runner/work/_temp/flitz-semgrep-wcmatch-r4-held-"
STAGE_CHARS = frozenset("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789")
MARK_CHARS = frozenset("[]0123456789,-")
SYS_PATH = ("/usr/lib/python314.zip", "/usr/lib/python3.14", "/usr/lib/python3.14/lib-dynload")


def emit(message, rc):
    try:
        print("FLITZ_R4_TRANSPORT_FD_PARENT_V1 " + message, flush=True)
    except BaseException:
        os._exit(79)
    return rc


def main():
    try:
        if not (len(sys.argv) == 3 and sys.argv[0] == "-c"):
            return emit("HOLD phase=arguments successor=NO", 78)
        stage, mark = sys.argv[1:]
        if not (stage.startswith(STAGE_PREFIX) and len(stage) == len(STAGE_PREFIX) + 8
                and all(c in STAGE_CHARS for c in stage[len(STAGE_PREFIX):])
                and 0 < len(mark) <= 1024 and all(c in MARK_CHARS for c in mark)):
            return emit("HOLD phase=arguments successor=NO", 78)
        env = {"PATH": "/usr/bin:/bin", "HOME": stage + "/home", "TMPDIR": stage + "/tmp",
               "LANG": "C.UTF-8", "LC_ALL": "C.UTF-8"}
        argv = (PYTHON, "-I", "-S", "-B", "-u", "-", stage, mark)
        if not (sys.platform == "linux" and tuple(sys.version_info) == (3, 14, 4, "final", 0)
                and sys.executable == PYTHON and os.readlink("/proc/self/exe") == PYTHON
                and sys.implementation.name == "cpython" and sys.implementation.cache_tag == "cpython-314"
                and sys.abiflags == "" and sys.flags.isolated == sys.flags.no_site == 1
                and sys.flags.ignore_environment == sys.flags.dont_write_bytecode == 1
                and sys.flags.optimize == 0
                and tuple(sys.path) == SYS_PATH and not os.path.lexists(SYS_PATH[0])
                and os.uname().machine == "x86_64" and os.getcwd() == WORK
                and os.getuid() == os.geteuid() > 0 and os.getgid() == os.getegid() > 0
                and dict(os.environ) == env and os.__spec__.origin == "frozen"
                and sys.__spec__.origin == "built-in"
                and all(os.get_inheritable(fd) is True for fd in (0, 1, 2))):
            return emit("HOLD phase=pre successor=NO", 78)
        action = getattr(os, "POSIX_SPAWN_CLOSEFROM", None)
        if not (type(action) is int and action >= 0
                and all(type(fn) is type(os.getpid) and fn.__module__ == "posix"
                        for fn in (os.posix_spawn, os.waitpid, os.WIFEXITED, os.WEXITSTATUS))):
            return emit("HOLD phase=closefrom-support successor=NO", 78)
    except BaseException:
        return emit("HOLD phase=pre successor=NO", 78)
    # File actions apply only to the new child; no parent descriptor scan/close.
    # Preserve the source pipe and existing stdout/stderr. Do not read stdin.
    try:
        pid = os.posix_spawn(PYTHON, argv, env, file_actions=((action, 3),))
    except BaseException:
        return emit("UNKNOWN phase=spawn successor=NO", 79)
    if type(pid) is not int or pid <= 0:
        return emit("UNKNOWN phase=spawn successor=NO", 79)
    try:
        result = os.waitpid(pid, 0)
        if not (type(result) is tuple and len(result) == 2 and type(result[0]) is int
                and result[0] == pid and type(result[1]) is int and 0 <= result[1] <= 65535
                and os.WIFEXITED(result[1]) is True):
            return emit("UNKNOWN phase=wait successor=NO", 79)
        rc = os.WEXITSTATUS(result[1])
    except BaseException:
        return emit("UNKNOWN phase=wait successor=NO", 79)
    if type(rc) is not int:
        return emit("UNKNOWN phase=terminal successor=NO", 79)
    if rc == 0:
        return emit("KNOWN rc=0 successor=NO", 0)
    if rc == 78:
        return emit("KNOWN rc=78 successor=NO", 78)
    return emit("UNKNOWN phase=terminal successor=NO", 79)


if __name__ == "__main__":
    raise SystemExit(main())
FLITZ_R4_EXACT_FLITZ_R4_CLOSEFROM_SOURCE
[[ "$flitz_r4_read_rc" == 1 && "${#FLITZ_R4_CLOSEFROM_SOURCE}" == 4063 ]] || { printf 'FLITZ_R4_COMPACT HOLD phase=embedded-source successor=NO\n'; exit 78; }
export FLITZ_R4_CLOSEFROM_SOURCE
flitz_r4_read_rc=0
LC_ALL=C IFS= read -r -d '' -n 43471 FLITZ_R4_PARENT_SOURCE <<'FLITZ_R4_EXACT_FLITZ_R4_PARENT_SOURCE' || flitz_r4_read_rc=$?
"""Held exact existing-wheel observation."""
import errno
import fcntl
import hashlib
import json
import os
import re
import selectors
import stat
import subprocess
import sys
import time
import urllib.parse
from pathlib import Path
MIB=1024**2
PYTHON=Path("/usr/bin/python3.14")
WORK=Path("/home/runner/work/FlitzZip/FlitzZip")
TEMP=Path("/home/runner/work/_temp")
BOOTSTRAP="tools/semgrep_active_wcmatch_bootstrap_r4.py"
SOURCE=(73095,"9ac26b4ea101c4847e57f012be1f1d659d57d3d9d0d53016dfb8c0775e97116f")
ACTOR=(10161,"85877197d46951a48fb960af074157b80af536e4f66d6de1e798a4bb08a1ab69")
ACTIVE=("semgrep-1.185.0+flitzzip.security1-"
        "cp310.cp311.cp312.cp313.cp314.py310.py311.py312.py313.py314-none-manylinux_2_34_x86_64.whl")
ACTIVE_SHA="1fc1b677d03d3c14d29140beea3d65adc75028d507b315b0064ef84cc3eb61ab"
ACTIVE_CAP=512*MIB
REFERENCE_STOCK = {
    '/usr/bin/python3.14': (
        7468968,
        "be9a2a5eada8c89c1c399fdfb8397179e877c20d8db0739c802f726d4d0e69fd",
        493,
    ),
    '/usr/lib/locale/C.utf8/LC_CTYPE': (
        369120,
        "40680545df4f92443c15e7c6f51a7fdc9154ebedd9eff1ed5c48437039add365",
        420,
    ),
    '/usr/lib/locale/locale-archive': (
        3064432,
        "74336f094157053703fe153f9fe4efa9efd7589bfc4e9695ac8195cf8d5fa4c4",
        420,
    ),
    '/usr/lib/python3.14/__future__.py': (
        5218,
        "981d4c398849f9ebcab72300d9c1fe288fd6d7f28957b3b3fa3a493a5836d95c",
        420,
    ),
    '/usr/lib/python3.14/_colorize.py': (
        11031,
        "15db41bec8e25fd1ba81cf234df2cc7446d0fbc10285fda73186176365efd730",
        420,
    ),
    '/usr/lib/python3.14/_opcode_metadata.py': (
        10115,
        "d9badc5ab19a66415e230bf8f4299491b2207d584981a92b6e7c447cfa1aeac3",
        420,
    ),
    '/usr/lib/python3.14/_py_warnings.py': (
        30631,
        "7728580177727fa3b295478cef4777a9d2a364c5cbd809efcea352db31144f85",
        420,
    ),
    '/usr/lib/python3.14/_weakrefset.py': (
        3962,
        "2dd7cb459d654fe78b00c5c47ee8e786c037ee77763304603f5e976dd62cbf81",
        420,
    ),
    '/usr/lib/python3.14/annotationlib.py': (
        43220,
        "e0726bf3334247b98070d1eed0a1257c1e27be1fc289aadabf2fd29f6b31b1ff",
        420,
    ),
    '/usr/lib/python3.14/argparse.py': (
        107072,
        "104e328d7e5e6c04a5cd3052d0b866c16fcd5d5bd67426b6308bcbed061c91cb",
        420,
    ),
    '/usr/lib/python3.14/ast.py': (
        25479,
        "5ea9a796353544bea0d706153516f04ef3d92be305d15a73238403837d77e34c",
        420,
    ),
    '/usr/lib/python3.14/base64.py': (
        22029,
        "202d288f0b6d25ed1b206640f86e934381e6766fa0496f6f8d87d9c1bf92cdef",
        420,
    ),
    '/usr/lib/python3.14/bz2.py': (
        11978,
        "368b9ee55f0b6dbfc81b15e1a17c51cccddb009389eae8e9a7acf2402ca4109a",
        420,
    ),
    '/usr/lib/python3.14/collections/__init__.py': (
        52903,
        "dbd563752a57c6633b7566b1e9c95bc8ea81df1a1d213b23f61c5335424e5af5",
        420,
    ),
    '/usr/lib/python3.14/compression/__init__.py': (
        0,
        "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
        420,
    ),
    '/usr/lib/python3.14/compression/_common/__init__.py': (
        0,
        "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
        420,
    ),
    '/usr/lib/python3.14/compression/_common/_streams.py': (
        5670,
        "8b8e943815c748d030e540a023400cb87fb13f75c2f0615a63ec42ef9f156c92",
        420,
    ),
    '/usr/lib/python3.14/compression/zstd/__init__.py': (
        8759,
        "a4a2da5a3f729baf74dc9873afe02da7919a5e394e665dc7beb24438d105cc76",
        420,
    ),
    '/usr/lib/python3.14/compression/zstd/_zstdfile.py': (
        12286,
        "662c2fc97fae490e6dc0e1ceb6a4363bea76ffa05b0acd788aec1274157c4216",
        420,
    ),
    '/usr/lib/python3.14/contextlib.py': (
        27801,
        "c1e0d67b2007de11ae93cd36cf6faf38d9ab32656a832d592a49325eec579f96",
        420,
    ),
    '/usr/lib/python3.14/copy.py': (
        8582,
        "15154fde290d6e65b5007905689a47a9a5a724822c5e06eec35d9ffbb2a3aa69",
        420,
    ),
    '/usr/lib/python3.14/copyreg.py': (
        7716,
        "6376eb5722806396f5842997ac18add369ea9ac3ff4fcfe1460c41a088cac425",
        420,
    ),
    '/usr/lib/python3.14/csv.py': (
        19186,
        "7604e007804bef2693cb9705257a4ab18ab9b7a188fa3c1eb21a8a55f6ae1ddf",
        420,
    ),
    '/usr/lib/python3.14/dataclasses.py': (
        71358,
        "cd1435e8cd7b7fd8b0128e05c2583445ea3f76fb437b065d22cb7587206afca8",
        420,
    ),
    '/usr/lib/python3.14/datetime.py': (
        331,
        "742884b0c8e7dc69911858245db4f34d42e8ec0f769d580c570bd56032b0866c",
        420,
    ),
    '/usr/lib/python3.14/difflib.py': (
        83976,
        "000f99f04cf8fd967753ed9929be6d5025e006437e0ef19b65e3303072538b74",
        420,
    ),
    '/usr/lib/python3.14/dis.py': (
        45533,
        "17d4d9a9195c9ee5aa27a96f3e0871f9363fd501e3a64ef20cb1cc876d7ad553",
        420,
    ),
    '/usr/lib/python3.14/email/__init__.py': (
        1759,
        "dafca994154b9a6eb2b69d0e6e69e7596f397c2aec9bc62702259f4b39bd111a",
        420,
    ),
    '/usr/lib/python3.14/email/_encoded_words.py': (
        8541,
        "f856ad8d42b87d60c596de64beb9bcc1d0bb1fa189af79ea4bfb0a6f5564b7b4",
        420,
    ),
    '/usr/lib/python3.14/email/_parseaddr.py': (
        18120,
        "59924815da3537e55342625a254288931e0585733cb65892bd500adb4b837e69",
        420,
    ),
    '/usr/lib/python3.14/email/_policybase.py': (
        15960,
        "b39778a6dd7803ca768e99c0f3c2f814af8b6fc9ec6a7c8265fcb15e53f2a3f3",
        420,
    ),
    '/usr/lib/python3.14/email/base64mime.py': (
        3546,
        "f9afd67a21d496a2cb571595ecbf79db1f1d4140e6b8b453a569a7eb8a688822",
        420,
    ),
    '/usr/lib/python3.14/email/charset.py': (
        17058,
        "37f291f2390447e43314229202ed7aee2251420ad47e2fb1aa51b3b5b90c1054",
        420,
    ),
    '/usr/lib/python3.14/email/encoders.py': (
        1773,
        "cc09bd113246fd8084162298948bdf64c3684ed2c8780f03814c7897ce32dca3",
        420,
    ),
    '/usr/lib/python3.14/email/errors.py': (
        3809,
        "16e9ae1143667e7224e2ab4048339d0175ed02f3e4946f30daf94d98a25968be",
        420,
    ),
    '/usr/lib/python3.14/email/feedparser.py': (
        22864,
        "2e68e34c6e956e94bdbd5077d75f1fff3e0d2423726914555f5695fc5cb2bacd",
        420,
    ),
    '/usr/lib/python3.14/email/header.py': (
        24459,
        "0af6a163dca4e3405c0b1be9093d0e9f6bb9d3f661a453dfbcf11c286af1e27e",
        420,
    ),
    '/usr/lib/python3.14/email/iterators.py': (
        2124,
        "3fa231c15961a6cf3f61ef8362d9558417b23ab93ce43ab5fc66cb5847e5fcf2",
        420,
    ),
    '/usr/lib/python3.14/email/message.py': (
        48437,
        "65620d24398c60137ea750c3830365916193978af32bd0b412131ee3fa6c7ee7",
        420,
    ),
    '/usr/lib/python3.14/email/parser.py': (
        4970,
        "5af6ef2ef9eb5aed6cae264ec2418ac466fe4316b41fd3f7ece4b149d521a1ee",
        420,
    ),
    '/usr/lib/python3.14/email/quoprimime.py': (
        9859,
        "d7e20e65fd1947daec86f0ef4d07e12b11b5be62368f584654cd7113f9e0effd",
        420,
    ),
    '/usr/lib/python3.14/email/utils.py': (
        16302,
        "628766d0bb6a4dfab2aa6f1da4aeb3088b31e5c23b6a37e3a9155a118ba37a19",
        420,
    ),
    '/usr/lib/python3.14/encodings/__init__.py': (
        5945,
        "2b708410495acf12a6fad9d2de928dd89e567537c253eaa2b51aaae578e96c59",
        420,
    ),
    '/usr/lib/python3.14/encodings/aliases.py': (
        15957,
        "e38fc524cc8b2355807921411c918c0d971419c4d6ba6147409785db42d257a3",
        420,
    ),
    '/usr/lib/python3.14/encodings/cp437.py': (
        34564,
        "5c2a5015cd36cf7f561269f33dec4c323093d3d88b0673969accdabdcb9ce2cb",
        420,
    ),
    '/usr/lib/python3.14/encodings/utf_8.py': (
        1005,
        "ba0cac060269583523ca9506473a755203037c57d466a11aa89a30a5f6756f3d",
        420,
    ),
    '/usr/lib/python3.14/enum.py': (
        85442,
        "982843c2dd6dbec992bfed44abe9ef5464be81876a180d977ccd1a69e26ec16d",
        420,
    ),
    '/usr/lib/python3.14/fnmatch.py': (
        6791,
        "ce582bc266922e4c682e2a85d72095124430a6bf58716c6f2537103480eae742",
        420,
    ),
    '/usr/lib/python3.14/functools.py': (
        43561,
        "046ec9660146db48862c7b22c78e2ef3818eaed6920e5cbf35f551ef09fec6cd",
        420,
    ),
    '/usr/lib/python3.14/gettext.py': (
        22022,
        "00a96d626c8f53cdcb76e72386875dde4be222c7acacd046ad617e53553b31b8",
        420,
    ),
    '/usr/lib/python3.14/glob.py': (
        20768,
        "e3c82e6f0a1fe9442d4c5625e68cb206228408f0342326f6f5c8f59112091b59",
        420,
    ),
    '/usr/lib/python3.14/hashlib.py': (
        9459,
        "88fa624821fbdee7eb2ef87c2437b207afe328cf117c7463367e2db5eb1af492",
        420,
    ),
    '/usr/lib/python3.14/heapq.py': (
        23440,
        "f2d644de141a488db66fc13608a794ef5f2d33162299f6751ea92c3cb0b4c9ea",
        420,
    ),
    '/usr/lib/python3.14/importlib/__init__.py': (
        4767,
        "72b07de4133a7e39b2f6a7920465669aa04626f217e800779587bc0713fe002e",
        420,
    ),
    '/usr/lib/python3.14/importlib/_abc.py': (
        1354,
        "80aab7931dc999dee581c8b8b56fcd973fe156335a96ceeaf6acfc03cebf10e8",
        420,
    ),
    '/usr/lib/python3.14/inspect.py': (
        127349,
        "1da17a5ed9395af63cd76abf28967722d70341488e61f86d82634a659920ed73",
        420,
    ),
    '/usr/lib/python3.14/ipaddress.py': (
        81162,
        "4cba28ab40dc34c685950535cf9adf6251bee5b63c82eed1f315d93853d4eaca",
        420,
    ),
    '/usr/lib/python3.14/json/__init__.py': (
        14066,
        "95022d150a27a2bfd54ac21bfce35812c96b53c420bb7b018dcb573f13e52da0",
        420,
    ),
    '/usr/lib/python3.14/json/decoder.py': (
        12873,
        "302ce57cb6f411122d7ef2ad2997c1fc0f184849fab3f1f585752f18f2195c73",
        420,
    ),
    '/usr/lib/python3.14/json/encoder.py': (
        16990,
        "d68a4d04d2cfd95897498307f29349058b42c3f48ea6aa6739714a09200a7d01",
        420,
    ),
    '/usr/lib/python3.14/json/scanner.py': (
        2434,
        "572958017eae8842eeddd0e3d18d3c56cc0a197348224915e1d87ce937841764",
        420,
    ),
    '/usr/lib/python3.14/keyword.py': (
        1073,
        "18c2be738c04ad20ad375f6a71db34b3823c7f40b0340f5294d0e89f3c9b093b",
        420,
    ),
    '/usr/lib/python3.14/lib-dynload/_bz2.cpython-314-x86_64-linux-gnu.so': (
        32192,
        "9a33035ef5f79d455408adf731280e13a71b9fbb9d07cd7cdcf986619ed706e0",
        420,
    ),
    '/usr/lib/python3.14/lib-dynload/_hashlib.cpython-314-x86_64-linux-gnu.so': (
        64448,
        "ff2748b3baada531de09c9b7317b0b9cf037b713898eb9a86f18fc3a5a510e89",
        420,
    ),
    '/usr/lib/python3.14/lib-dynload/_lzma.cpython-314-x86_64-linux-gnu.so': (
        45216,
        "786be1c2f8b43c41093b9a0be5ea1797ecbae4388f41aaedd9cf423ba5057747",
        420,
    ),
    '/usr/lib/python3.14/lib-dynload/_zstd.cpython-314-x86_64-linux-gnu.so': (
        63136,
        "f8dda074fbf33d9d3b8dddd360aad73d48cc837976eaa180388d3011e72f8032",
        420,
    ),
    '/usr/lib/python3.14/lib-dynload/resource.cpython-314-x86_64-linux-gnu.so': (
        23664,
        "5166487a9a05c84dc58336dc2f83159c71cca170a28f08a31b6d3c56222e739a",
        420,
    ),
    '/usr/lib/python3.14/linecache.py': (
        8044,
        "692daec68e2a419adf46bafc0eb2f8a2fb36c482183fa1ac47e00fec440f7d7e",
        420,
    ),
    '/usr/lib/python3.14/locale.py': (
        79129,
        "0e90907424b4bef150b00feb1bef4687bacb416e6e3f2b463e0758ee34979fe4",
        420,
    ),
    '/usr/lib/python3.14/lzma.py': (
        13426,
        "b01a78a04c6a9ba6c645758cace78ed53a53871ea3ff88744e23f6263613d507",
        420,
    ),
    '/usr/lib/python3.14/opcode.py': (
        3152,
        "1036d90c917bb27c540ac3205d22896ee747214df1f2682458ab915758e4fdf2",
        420,
    ),
    '/usr/lib/python3.14/operator.py': (
        11158,
        "a9f9910965c31f841caad0447ee47299ac539a371422aefe200c86c60f3b4697",
        420,
    ),
    '/usr/lib/python3.14/pathlib/__init__.py': (
        46833,
        "e82f9063fa8081136d04d27a79ba6fa44085ccb7ac78077e1095afce77f2a071",
        420,
    ),
    '/usr/lib/python3.14/pathlib/_os.py': (
        18161,
        "61e844988e54bdf47c0b11ad2b3fd961f058bb370793428f4c6868bd40cab6f2",
        420,
    ),
    '/usr/lib/python3.14/pprint.py': (
        24412,
        "0b807d4a62c4292ead5b64e1b455f98b0ba225667ff3ee74bd7e0b873620402d",
        420,
    ),
    '/usr/lib/python3.14/py_compile.py': (
        7849,
        "f027de16c180c20912f14d43e07a50fa4397e315059f5b1206d6ffd4c1326e44",
        420,
    ),
    '/usr/lib/python3.14/quopri.py': (
        7159,
        "744ae69027b180e7155b8be70ea2bb264c2358f7ea4e3af986a215d4c743390f",
        420,
    ),
    '/usr/lib/python3.14/re/__init__.py': (
        17876,
        "741a9de729ed8207bfa19db990f8826f1bf3661f33d0970a80c08cd1338ebc35",
        420,
    ),
    '/usr/lib/python3.14/re/_casefix.py': (
        5444,
        "1b12d9136f23db6c3f6f26053fefc15ca964b886838c7b9c1fabf8d2efc1e5c8",
        420,
    ),
    '/usr/lib/python3.14/re/_compiler.py': (
        26855,
        "d49f30cf9a1dbae33b200ed8befd9d0ce3ac612783a10ac35196536f98923e91",
        420,
    ),
    '/usr/lib/python3.14/re/_constants.py': (
        6036,
        "42253b3181b81aad6c46392f44a0ab26dcfa31feea411296f43ba16616a1ab0b",
        420,
    ),
    '/usr/lib/python3.14/re/_parser.py': (
        40353,
        "e57bd194a2d42398355ae7c1ccc2ddfb78421dd431eb81e3809dbe8ca9057dc4",
        420,
    ),
    '/usr/lib/python3.14/reprlib.py': (
        8064,
        "b04872e10d76252e44eae50cc785eb0fe478491afc4d7f0825a93f82b2eaba5f",
        420,
    ),
    '/usr/lib/python3.14/selectors.py': (
        19457,
        "4b8a60cfbb619d080f87dffe1578372e56e8c0ac826f043224a154cf7b77606d",
        420,
    ),
    '/usr/lib/python3.14/shutil.py': (
        60568,
        "ab36f39f04e349020cdd13cf41b50905fc399150fb5e6a7cf73d69b22dd949cd",
        420,
    ),
    '/usr/lib/python3.14/signal.py': (
        2495,
        "0363c964c90ac0b3e515de5749205e6e6454051a1211058375d84d91eab6071a",
        420,
    ),
    '/usr/lib/python3.14/string/__init__.py': (
        12355,
        "10c1c744ce2518dd739c3debec3831682d453814ce9e228376fadcc83f0f1a4f",
        420,
    ),
    '/usr/lib/python3.14/struct.py': (
        285,
        "50c14e55f94957804c1e45e975fedbe8e86f7e1dbb745b150370ff681155370a",
        420,
    ),
    '/usr/lib/python3.14/subprocess.py': (
        90732,
        "6628ffdd65c093a6c08cae01ffe82877d3ced515aac9e7be0cff16512c30a7d9",
        420,
    ),
    '/usr/lib/python3.14/textwrap.py': (
        19382,
        "7f05d89c983f5aa8cefcff707a9cc561ed60c51fc8a68e2e3ab61cc6dfa84544",
        420,
    ),
    '/usr/lib/python3.14/threading.py': (
        56923,
        "5323909624ec2165e70b6d31333e4191b63d383d2dc5a7d7d516a3475ea2b7e3",
        420,
    ),
    '/usr/lib/python3.14/token.py': (
        2584,
        "61d4270311099c8a0c0b2e45fb363fd1c4e347a720bcc25f682b63dc28c34234",
        420,
    ),
    '/usr/lib/python3.14/tokenize.py': (
        21849,
        "65ba1bacdc42e768382208ff27f3001ee77d9d61aafba686c67652d22b84b330",
        420,
    ),
    '/usr/lib/python3.14/traceback.py': (
        70138,
        "bb8720e66d690101a30bb97015c86b5e159f44333a8a213eb4bf86c3c9634643",
        420,
    ),
    '/usr/lib/python3.14/types.py': (
        11459,
        "fcfdd1c5ae56a9c35f207743d774e236da0153bf78e6e4629193a8e0e9438a6b",
        420,
    ),
    '/usr/lib/python3.14/typing.py': (
        135278,
        "b474bb90d72d4ea28d0b4635a4fbc42ac54e459b8468a01034f2773656e47a00",
        420,
    ),
    '/usr/lib/python3.14/unittest/__init__.py': (
        3246,
        "2698f2daf7a02609a6825b89cd459ebaa283dec2403c7b846315a0701bc74a0d",
        420,
    ),
    '/usr/lib/python3.14/unittest/case.py': (
        64227,
        "a79b422eec43c90352e25a54bce8cee106811974c8dea9405199e4caa689ffe9",
        420,
    ),
    '/usr/lib/python3.14/unittest/loader.py': (
        20820,
        "b715a61e71ad8d23537fde5471067e5c1ca44b266052fdf417c4e1fe3a8d102c",
        420,
    ),
    '/usr/lib/python3.14/unittest/main.py': (
        11660,
        "12de7da0fea92dbff8713ebe9904ada6dbd1e0a334d58861c6287ccfc0a261d2",
        420,
    ),
    '/usr/lib/python3.14/unittest/result.py': (
        9269,
        "813415b331a53acc1bd88ffebadfcb46886dba1ff2bbda2908533e24548db50c",
        420,
    ),
    '/usr/lib/python3.14/unittest/runner.py': (
        11383,
        "51780085229bd3547a2751e8d75ab1d8f391dd2c9c3ca1d011b54529348faeb4",
        420,
    ),
    '/usr/lib/python3.14/unittest/signals.py': (
        2403,
        "f8286e818ca56e10e03745bc056cdfd31147678f9a1dc8cb6b0fe96ef9a4362a",
        420,
    ),
    '/usr/lib/python3.14/unittest/suite.py': (
        13512,
        "ed2da92bc9f97c53403ee2d3d12cc53b16a96e85d596ebc887b5a93458f3f6bc",
        420,
    ),
    '/usr/lib/python3.14/unittest/util.py': (
        5215,
        "fdcc640c3505d16deab9c32eae7c3f5f67c3b5e81c563dc6698fa7fcf403854d",
        420,
    ),
    '/usr/lib/python3.14/urllib/__init__.py': (
        0,
        "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
        420,
    ),
    '/usr/lib/python3.14/urllib/parse.py': (
        46970,
        "4fc320a48490e5e3db462dfcb9910903b68fdd6c68f9ee31fc6ea0b13218719a",
        420,
    ),
    '/usr/lib/python3.14/warnings.py': (
        1966,
        "142225786de63c593f1c9abdacf5b4fc0b05dd847f6bed0ebb4b4aa2d4d93b02",
        420,
    ),
    '/usr/lib/python3.14/weakref.py': (
        17771,
        "5e5f727a19a858cb4c56dbaf3e0a138ded02fb954a9a58a840a0764216ae9522",
        420,
    ),
    '/usr/lib/python3.14/zipfile/__init__.py': (
        92261,
        "2fff1fe450613d94f2df223bcbf9757c1f7fb96245bc09071c6f51bebb963081",
        420,
    ),
    '/usr/lib/python3.14/zipfile/_path/__init__.py': (
        11953,
        "319c002564b7deca9ca9dc913f5d06bc32a2f376d291094afa635558af6e17ff",
        420,
    ),
    '/usr/lib/python3.14/zipfile/_path/glob.py': (
        3314,
        "d84da9b313d40544a87657a0ea2f9cf719416fd3c3450724c5d2dde5b475d2b5",
        420,
    ),
    '/usr/lib/x86_64-linux-gnu/gconv/gconv-modules.cache': (
        27028,
        "52c227df9d53248238602c1ddaccd2c8ddc4cc6a61aa45d7c425af590b8806a5",
        420,
    ),
    '/usr/lib/x86_64-linux-gnu/ld-linux-x86-64.so.2': (
        250768,
        "b00af3848ad762db4613b92a7ddcf704abfb23393124253ea96e401411815edc",
        493,
    ),
    '/usr/lib/x86_64-linux-gnu/libbz2.so.1.0.4': (
        83120,
        "b50520c0fdd6f3cf5f864cb3d2a920d36b7783cb59588b4b470fac5f31148369",
        420,
    ),
    '/usr/lib/x86_64-linux-gnu/libc.so.6': (
        2206992,
        "31c361456be8bd796b5b3e17fee4b3ffcbaeaf3ceba151cf2907474963d89557",
        493,
    ),
    '/usr/lib/x86_64-linux-gnu/libcrypto.so.3': (
        6386528,
        "688cc367d43cd2839cd65800a7b9205a83a43fc694652a29398879f02716d5ff",
        420,
    ),
    '/usr/lib/x86_64-linux-gnu/libexpat.so.1.11.2': (
        190808,
        "d911498ca2c5ec923f13c68857cba46e972c2ba341135b4d719becf45ef94501",
        420,
    ),
    '/usr/lib/x86_64-linux-gnu/liblzma.so.5.8.3': (
        219544,
        "ce7f54dfcaf86b8001848092c43e549a5806f641ccc9b52716b748b96a0aa6dc",
        420,
    ),
    '/usr/lib/x86_64-linux-gnu/libm.so.6': (
        919848,
        "ec8ce271b245b371368e3f278224fd3911841a6bfc4f6bc28f741b9a899a4152",
        420,
    ),
    '/usr/lib/x86_64-linux-gnu/libz.so.1.3.1': (
        121272,
        "da78d3cbf7c96c9a8d2f6428c9e3e499488cb921673353a699478d12dea75e44",
        420,
    ),
    '/usr/lib/x86_64-linux-gnu/libzstd.so.1.5.7': (
        751768,
        "358a5596ab811b27083c2209ee68c5ad260f8a3965707dfbb6fa77195076e348",
        420,
    ),
}
STOCK_PATH=["/usr/lib/python314.zip","/usr/lib/python3.14","/usr/lib/python3.14/lib-dynload"]
READ=os.O_RDONLY|os.O_NOFOLLOW|os.O_CLOEXEC|os.O_NONBLOCK
DIR=os.O_RDONLY|os.O_DIRECTORY|os.O_NOFOLLOW|os.O_CLOEXEC
ANON_NAME="flitz-r4-bootstrap-stdin"
SEALS=0x2F
STOCK_EMPTY=frozenset(Path(p) for p,v in REFERENCE_STOCK.items() if v[0]==0)
EMPTY_SHA="e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"
PHASE="startup"
DIRECT={"attempted":False,"created":False,"owned":False,"retired":False,"dualEOF":False,"cause":"NOT_ENTERED","rc":None,"knownClose":True}
class Hold(ValueError):
    pass
def need(ok):
    if not ok:
        raise Hold()
def mark(s):
    return[s.st_dev,s.st_ino,s.st_mode,s.st_uid,s.st_gid,s.st_nlink,s.st_size,s.st_ctime_ns,s.st_mtime_ns]
def digest(raw):
    return hashlib.sha256(raw).hexdigest()
def safe_path(v):
    need(type(v)is str and 0<len(v)<=4096 and all(32<=ord(c)<127 for c in v))
    p=Path(v)
    need(p.is_absolute()and str(p)==v and not v.startswith("//")and "\\" not in v
         and "." not in p.parts and ".." not in p.parts and len(p.parts)<=12 and p.resolve(strict=True)==p)
    return p
def read_same(fd,m,deadline,collect=False):
    need(mark(os.fstat(fd))==m)
    h=hashlib.sha256();out=bytearray()if collect else None;at=0
    while at<m[6]:
        need(time.monotonic()<=deadline)
        b=os.pread(fd,min(65536,m[6]-at),at)
        need(type(b)is bytes and 0<len(b)<=m[6]-at)
        at+=len(b);h.update(b)
        if out is not None:out.extend(b)
    need(os.pread(fd,1,at)==b"" and mark(os.fstat(fd))==m and at==m[6])
    return(at,h.hexdigest()),bytes(out)if out is not None else None
def bounded_names(path,cap):
    out=set()
    with os.scandir(path)as rows:
        for row in rows:
            need(len(out)<cap and row.name not in out)
            out.add(row.name)
    return out
def fd_roster(expected):
    need({0,1,2}<=expected and len(expected)<=64)
    found=set();vanished=0
    for name in bounded_names("/proc/self/fd",len(expected)+1):
        need(re.fullmatch(r"0|[1-9][0-9]{0,2}",name))
        fd=int(name)
        try:f=fcntl.fcntl(fd,fcntl.F_GETFD)
        except OSError as e:
            need(e.errno==errno.EBADF and fd not in expected);vanished+=1
        else:
            need(fd<3 or f==fcntl.FD_CLOEXEC);found.add(fd)
    need(found==expected and vanished<=1)
def closed_fd(fd):
    try:fcntl.fcntl(fd,fcntl.F_GETFD)
    except OSError as e:return e.errno==errno.EBADF
    return False
def boundary(stage):
    need(sys.argv[:2]==["-",str(stage)]and len(sys.argv)==3
         and sys.platform=="linux" and os.uname().machine=="x86_64"
         and sys.implementation.name=="cpython" and sys.version_info[:3]==(3,14,4)
         and sys.flags.isolated and sys.flags.no_site and sys.flags.ignore_environment
         and sys.flags.dont_write_bytecode and sys.flags.optimize==0 and sys.path==STOCK_PATH
         and sys.executable==str(PYTHON)and Path("/proc/self/exe").resolve(strict=True)==PYTHON
         and os.getuid()==os.geteuid()>0 and os.getgid()==os.getegid()
         and Path.cwd().resolve(strict=True)==WORK and stage.parent==TEMP
         and re.fullmatch(r"flitz-semgrep-wcmatch-r4-held-[A-Za-z0-9]{8}",stage.name)
         and stage.resolve(strict=True)==stage and set(os.environ)=={"PATH","HOME","TMPDIR","LANG","LC_ALL"}
         and os.environ["PATH"]=="/usr/bin:/bin" and os.environ["LANG"]==os.environ["LC_ALL"]=="C.UTF-8"
         and os.environ["HOME"]==str(stage/"home")and os.environ["TMPDIR"]==str(stage/"tmp"))
    with open("/proc/self/status","rb")as f:raw=f.read(16385)
    need(len(raw)<=16384)
    for n in(b"CapInh",b"CapPrm",b"CapEff",b"CapAmb"):
        need(re.findall(rb"^"+n+rb":\s*([0-9a-f]{16})$",raw,re.M)==[b"0"*16])
    need(re.findall(rb"^Threads:\s*([0-9]+)$",raw,re.M)==[b"1"]
         and bounded_names("/proc/self/task",1)=={str(os.getpid())})
def protected_parent(p):
    for q in(p,*p.parents):
        m=q.lstat()
        need(q.resolve(strict=True)==q and stat.S_ISDIR(m.st_mode)and m.st_uid==m.st_gid==0
             and not m.st_mode&0o7022 and os.access in os.supports_effective_ids
             and not os.access(q,os.W_OK,effective_ids=True))
def protected_file(p,deadline,remaining):
    need(str(p) in REFERENCE_STOCK)
    expected=REFERENCE_STOCK[str(p)]
    need(p.is_relative_to(Path("/usr"))and p.resolve(strict=True)==p)
    protected_parent(p.parent)
    m=mark(p.lstat())
    need(0<=m[6]<=remaining and stat.S_ISREG(m[2])and m[3:5]==[0,0]and m[5]==1 and not m[2]&0o7022
         and os.access in os.supports_effective_ids and not os.access(p,os.W_OK,effective_ids=True)
         and(m[6],stat.S_IMODE(m[2]))==(expected[0],expected[2])
         and((p in STOCK_EMPTY and m[6]==0)or(p not in STOCK_EMPTY and 0<m[6]<=64*MIB)))
    fd=os.open(p,READ)
    try:
        pin,_=read_same(fd,m,deadline)
        need(pin==(expected[0],expected[1]) and read_same(fd,m,deadline)[0]==pin)
    finally:
        os.close(fd);need(closed_fd(fd))
    need(mark(p.lstat())==m and pin==(expected[0],expected[1])
         and(p not in STOCK_EMPTY or pin==(0,EMPTY_SHA)))
    return m,pin
def stock_snapshot(deadline):
    paths={PYTHON}
    for path in map(Path,sys.path):
        protected_parent(path.parent if path.suffix==".zip" else path)
        if path.suffix==".zip" and os.path.lexists(path):paths.add(path)
    for mod in tuple(sys.modules.values()):
        spec=getattr(mod,"__spec__",None);origin=getattr(spec,"origin",None)
        if origin is not None and origin not in("built-in","frozen"):
            p=Path(origin);need(p.is_absolute());paths.add(p.resolve(strict=True))
        locations=getattr(spec,"submodule_search_locations",None)
        if locations is not None:
            need(len(locations)<=16)
            for p in locations:protected_parent(Path(p).resolve(strict=True))
    with open("/proc/self/maps","rb")as f:raw=f.read(MIB+1)
    need(len(raw)<=MIB)
    for line in raw.decode("utf-8","strict").splitlines():
        p=line.split(maxsplit=5)
        if len(p)==6 and not p[5].startswith("["):
            q=Path(p[5]);need(q.is_absolute()and not p[5].endswith(" (deleted)"));paths.add(q.resolve(strict=True))
    need(1<=len(paths)<=122 and all(str(p) in REFERENCE_STOCK for p in paths))
    out={};total=0
    for p in sorted(paths):
        m,pin=protected_file(p,deadline,160*MIB-total);total+=m[6];need(total<=160*MIB);out[str(p)]=(m,pin)
    need(Path("/usr/lib/python3.14/urllib/__init__.py") in paths and sys.modules.get("urllib.parse")is urllib.parse)
    return out
class Held:
    def __init__(self,deadline):
        self.deadline=deadline;self.owner=(os.getuid(),os.getgid());self.fds={0,1,2}
        self.order=[];self.dirs={};self.files={};self.ids=set();self.unknown=False
    def add(self,fd):
        if fd<3 or fd in self.fds:self.unknown=True;raise Hold()
        self.fds.add(fd);self.order.append(fd)
        need(len(self.fds)<=64 and fcntl.fcntl(fd,fcntl.F_GETFD)==fcntl.FD_CLOEXEC)
        return fd
    def identity(self,m):
        k=tuple(m[:2]);need(k not in self.ids);self.ids.add(k)
    def directory(self,p):
        p=safe_path(str(p))
        if p in self.dirs:return self.dirs[p][0]
        if p==Path("/"):
            parent=None;need(len(self.fds)<64);fd=self.add(os.open("/",DIR))
        else:
            parent=self.directory(p.parent);need(len(self.fds)<64);fd=self.add(os.open(p.name,DIR,dir_fd=parent))
        m=mark(os.fstat(fd))
        need(stat.S_ISDIR(m[2])and tuple(m[3:5])in((0,0),self.owner)and not m[2]&0o7022
             and m[:6]==mark(p.lstat())[:6])
        if parent is not None:need(m[:6]==mark(os.stat(p.name,dir_fd=parent,follow_symlinks=False))[:6])
        self.identity(m);self.dirs[p]=(fd,m,parent)
        return fd
    def file(self,p,want,owner,mode):
        parent=self.directory(p.parent);need(p not in self.files and len(self.fds)<64)
        fd=self.add(os.open(p.name,READ,dir_fd=parent));m=mark(os.fstat(fd))
        need(stat.S_ISREG(m[2])and stat.S_IMODE(m[2])==mode and tuple(m[3:5])==owner
             and m[5]==1 and m[6]==want[0]and mark(p.lstat())==m
             and mark(os.stat(p.name,dir_fd=parent,follow_symlinks=False))==m)
        self.identity(m);pinned,raw=read_same(fd,m,self.deadline,True)
        need(pinned==want and mark(p.lstat())==m and mark(os.stat(p.name,dir_fd=parent,follow_symlinks=False))==m)
        self.files[p]=(fd,m,parent,want)
        return raw,m
    def active_extent(self):
        # The producer manifest's bytes field is the upstream compressed input,
        # not this distinct, SHA-pinned, active derived ZIP_STORED object.
        # Hold a read-only independent descriptor without a flock: the child owns
        # its existing exclusive flock. No body is collected or exported.
        p=TEMP/"semgrep-distribution"/ACTIVE
        parent=self.directory(p.parent);need(p not in self.files and len(self.fds)<64)
        need(bounded_names(parent,2)=={ACTIVE,"receipt.json"})
        prior=mark(os.stat(p.name,dir_fd=parent,follow_symlinks=False))
        fd=self.add(os.open(p.name,READ,dir_fd=parent));m=mark(os.fstat(fd))
        need(stat.S_ISREG(m[2])and tuple(m[3:5])==self.owner and m[5]==1 and not m[2]&0o7022
             and 0<m[6]<=ACTIVE_CAP and m==prior==mark(p.lstat())
             and mark(os.stat(p.name,dir_fd=parent,follow_symlinks=False))==m)
        self.identity(m);pinned,raw=read_same(fd,m,self.deadline)
        need(raw is None and pinned==(m[6],ACTIVE_SHA)and mark(p.lstat())==m
             and mark(os.stat(p.name,dir_fd=parent,follow_symlinks=False))==m
             and bounded_names(parent,2)=={ACTIVE,"receipt.json"})
        self.files[p]=(fd,m,parent,pinned)
        return pinned,parent
    def repeat(self):
        for p,(fd,m,parent)in self.dirs.items():
            need(mark(os.fstat(fd))[:6]==m[:6]==mark(p.lstat())[:6])
            if parent is not None:need(mark(os.stat(p.name,dir_fd=parent,follow_symlinks=False))[:6]==m[:6])
        for p,(fd,m,parent,want)in self.files.items():
            need(read_same(fd,m,self.deadline)[0]==want and mark(p.lstat())==m
                 and mark(os.stat(p.name,dir_fd=parent,follow_symlinks=False))==m)
        fd_roster(self.fds)
    def close(self):
        ok=not self.unknown
        for fd in reversed(self.order):
            self.fds.discard(fd)
            try:os.close(fd)
            except OSError:ok=False
            if not closed_fd(fd):ok=False
        self.order.clear()
        try:fd_roster({0,1,2})
        except(Hold,OSError):ok=False
        return ok and self.fds=={0,1,2}
def seal_source(held,body):
    need(os.MFD_CLOEXEC==1 and os.MFD_ALLOW_SEALING==2 and fcntl.F_SEAL_SEAL==1
         and fcntl.F_SEAL_SHRINK==2 and fcntl.F_SEAL_GROW==4 and fcntl.F_SEAL_WRITE==8 and len(held.fds)<64)
    fd=held.add(os.memfd_create(ANON_NAME,0xB));m=mark(os.fstat(fd))
    need(stat.S_ISREG(m[2])and not m[2]&0o111 and tuple(m[3:5])==held.owner and m[5]==0 and m[6]==0
         and fcntl.fcntl(fd,fcntl.F_GET_SEALS)==0x20)
    held.identity(m);at=0
    while at<len(body):
        n=os.write(fd,body[at:]);need(0<n<=len(body)-at);at+=n
    m=mark(os.fstat(fd))
    need(read_same(fd,m,held.deadline,True)[1]==body and fcntl.fcntl(fd,fcntl.F_ADD_SEALS,0xF)==0
         and fcntl.fcntl(fd,fcntl.F_GET_SEALS)==SEALS)
    m=mark(os.fstat(fd));path="/proc/self/fd/"+str(fd)
    need(os.readlink(path)=="/memfd:"+ANON_NAME+" (deleted)" and mark(os.stat(path))==m and len(held.fds)<64)
    reader=held.add(os.open(path,os.O_RDONLY|os.O_CLOEXEC|os.O_NONBLOCK))
    verify_seal(held,fd,reader,path,m,body)
    need(os.lseek(reader,0,os.SEEK_SET)==0)
    return fd,reader,path,m
def verify_seal(held,fd,reader,path,m,body):
    need(mark(os.fstat(fd))==m==mark(os.fstat(reader))==mark(os.stat(path))
         and stat.S_ISREG(m[2])and not m[2]&0o111 and tuple(m[3:5])==held.owner and m[5]==0 and m[6]==len(body)
         and os.readlink(path)=="/memfd:"+ANON_NAME+" (deleted)"
         and fcntl.fcntl(fd,fcntl.F_GET_SEALS)==fcntl.fcntl(reader,fcntl.F_GET_SEALS)==SEALS
         and fcntl.fcntl(reader,fcntl.F_GETFL)&os.O_ACCMODE==os.O_RDONLY
         and read_same(fd,m,held.deadline,True)[1]==body and read_same(reader,m,held.deadline,True)[1]==body)
    fd_roster(held.fds)
def group_absent(pid):
    try:os.killpg(pid,0)
    except ProcessLookupError:return True
    except PermissionError:return False
    return False
def direct(reader,stage,extent,deadline):
    global DIRECT
    DIRECT["knownClose"]=False
    child=None;pidfd=None;attempted=owned=retired=False;closed=True;cause="NATURAL";eof=set()
    streams={"stdout":bytearray(),"stderr":bytearray()}
    end=min(deadline,time.monotonic()+150)
    argv=[str(PYTHON),"-I","-S","-B","-",str(stage),str(ACTOR[0]),ACTOR[1]]
    input_complete=False
    with selectors.DefaultSelector()as mux:
        try:
            need(time.monotonic()<end)
            attempted=True
            DIRECT["attempted"]=True
            child=subprocess.Popen(argv,executable=str(PYTHON),cwd=str(WORK),env=dict(os.environ),stdin=reader,
                                   stdout=subprocess.PIPE,stderr=subprocess.PIPE,close_fds=True,start_new_session=True)
            DIRECT["created"]=True
            pidfd=os.pidfd_open(child.pid,0)
            need(fcntl.fcntl(pidfd,fcntl.F_GETFD)==fcntl.FD_CLOEXEC)
            need(os.getpgid(child.pid)==os.getsid(child.pid)==child.pid)
            owned=True
            DIRECT["owned"]=True
            for name in streams:
                pipe=getattr(child,name);os.set_blocking(pipe.fileno(),False);mux.register(pipe,selectors.EVENT_READ,name)
            while mux.get_map():
                remaining=end-time.monotonic()
                if remaining<=0:cause="WALL";break
                for key,_ in mux.select(min(remaining,0.1)):
                    name=key.data;block=os.read(key.fileobj.fileno(),min(4096,8193-len(streams[name])))
                    if block:
                        streams[name].extend(block)
                        if len(streams[name])>8192:cause="STREAM_LIMIT";break
                    else:eof.add(name);mux.unregister(key.fileobj)
                if cause!="NATURAL":break
            if cause=="NATURAL":
                remaining=end-time.monotonic()
                if remaining<=0:cause="WALL"
                else:
                    try:child.wait(timeout=remaining)
                    except subprocess.TimeoutExpired:cause="WALL"
            if cause=="NATURAL":
                input_complete=os.lseek(reader,0,os.SEEK_CUR)==extent
        except Exception:cause="DIRECT_CAPTURE"
        finally:
            # No signal, retry or claim about an unowned/unknown child.
            # Group retirement is checked while the exact successful pidfd is held.
            try:retired=owned and child.returncode is not None and group_absent(child.pid)
            except OSError:
                if cause=="NATURAL":cause="DIRECT_CAPTURE"
            if pidfd is not None:
                try:os.close(pidfd);need(closed_fd(pidfd))
                except(Hold,OSError):closed=False
            if child is not None:
                for pipe in(child.stdout,child.stderr):
                    if pipe is not None:
                        try:n=pipe.fileno();pipe.close();need(closed_fd(n))
                        except(Hold,OSError):closed=False
    if not closed and cause=="NATURAL":cause="DIRECT_CLOSE"
    rc=None if child is None else child.returncode
    known=(attempted and child is not None and owned and retired and eof==set(streams)
           and cause=="NATURAL" and type(rc)is int and rc in(0,78) and input_complete
           and 0<len(streams["stdout"])<=8192 and not streams["stderr"] and closed)
    DIRECT={"attempted":attempted,"created":child is not None,"owned":owned,"retired":retired,
            "dualEOF":eof==set(streams),"cause":cause,"rc":rc,"knownClose":known}
    need(known)
    raw=bytes(streams["stdout"])
    DIRECT|={"stdoutBytes":len(raw),"stdoutSHA256":digest(raw),"stderrBytes":0,"inputComplete":True}
    return raw,rc
def strict_pairs(pairs):
    out={}
    for k,v in pairs:
        need(type(k)is str and k not in out);out[k]=v
    return out
def reject_number(_):
    raise Hold()
def exact(r,expected):
    need(all(type(r[k])is type(v)and r[k]==v for k,v in expected.items()))
def child_result(raw,rc,active_pin):
    need(type(rc)is int and rc in(0,78))
    need(type(active_pin)is tuple and len(active_pin)==2 and type(active_pin[0])is int
         and active_pin[0]==286679378 and type(active_pin[1])is str and active_pin[1]==ACTIVE_SHA)
    prefix=b"FLITZ_SEMGREP_ACTIVE_MINIMAL_HELD_R4 "
    need(raw.startswith(prefix)and raw.endswith(b"\n")and raw.count(b"\n")==1)
    body=raw[len(prefix):-1]
    if rc==78:
        m=re.fullmatch(rb"HOLD phase=([a-z0-9-]+) successor=NO",body)
        diagnostic=(m is not None and (m[1]in(b"candidate-derivation-unentered",b"candidate-derivation-outer-guard",
            b"candidate-derivation-actor-observation",b"candidate-derivation-actor-hold",b"candidate-derivation-returned-sticky")
            or re.fullmatch(rb"candidate-derivation-q-(?:[0-9]|[1-4][0-9]|5[0-8])",m[1])is not None
            or re.fullmatch(rb"candidate-derivation-q-9-member-(?:input|output)-(?:0|[1-9][0-9]{0,2}|[1-3][0-9]{3}|40[0-8][0-9]|409[0-5])-field-(?:0(?:-class-(?:data-shape|data-scheme-(?:purelib-(?:semdep|semgrep|other)|platlib|headers|scripts|data|other)|data-root|direct-shape|info-shape|path-shape))?|[1-9]|1[0-3])",m[1])is not None
            or re.fullmatch(rb"candidate-derivation-q-17-notice-(?:input|output)-mask-[01][0-9a-f]-count-(?:0|[1-9][0-9]{0,2}|[1-3][0-9]{3}|40[0-8][0-9]|409[0-6])-expr-(?:lgpl21|legacy-lgpl21|absent|other|unassessed)-file-(?:license|absent|other|unassessed)",m[1])is not None))
        need(diagnostic or (m is not None and m[1]in(b"bootstrap",b"stock-before",b"source",b"archive",b"sealed-source",
             b"stage",b"audit-registration",b"import-preflight",b"producer-receipt",b"pure-controls",b"stock-pre-body",
             b"active-identity",b"candidate-derivation",b"held-repeat",b"stock-after",b"import-retire",b"sealed-close",
             b"known-close",b"complete",b"internal")))
        return raw
    r=json.loads(body.decode("ascii"),object_pairs_hook=strict_pairs,parse_float=reject_number,parse_constant=reject_number)
    want={"state":"INERT_DERIVATIVE_OBSERVED_ACTIVATION_HOLD","controls":19,"source_and_stock_repeat":True,
          "held_objects_repeated":True,"known_inner_close":True,"known_actor_close":True,"first_party_source_roles":6,
          "publisher_notice_roles":1,"held_source_roles":7,
          "sealed_source_bytes":71660,"sealed_source_sha256":"3b03adbf88040e83e2215d2e889f722d94877fead1e4d6aa4d2e9f20fc834791",
          "sealed_source_roles":3,"source_seals":47,"ordinary_static_imports":3,"audit_registration_probe":1,
          "known_sealed_close":True,"source_mutation_probe":"NO","active_body_read":"YES","candidate_actual_derived":"YES",
          "new_network":"NO","artifact_upload":"NO","scanner_change":"NO","policy_applied":"NO","distribution_rights":"UNASSESSED",
          "candidate_filename":"semgrep-1.185.0+flitzzip.security5-cp314-none-manylinux_2_34_x86_64.whl",
          "source_bytes":286679378,"source_sha256":ACTIVE_SHA,
          "candidate_bytes":286716565,"members":193,"unchanged_members":189,"engine_bytes":266890296,
          "candidate_sha256":"326b63955c896c86ff5f1eba80349c16f2cc2b71445c9bf2367c18711bb9cd4f",
          "edited_metadata_members":3,"added_notice_members":1,"publisher_notice_bytes":26526,
          "publisher_notice_sha256":"20c17d8b8c48a600800dfd14f95d5cb9ff47066a9641ddeab48dc54aec96e331","engine_mode":0o100755,"wcmatch":"13.0.2","bracex":"3.4","target_python":"3.14.8",
          "supplier_execution":"NO","install":"NO","activation":"NO","successor":"NO"}
    ints={"stock_roles":(1,122),"stock_bytes":(1,24777717),"producer_receipt_bytes":(1,4096)}
    hashes={"producer_receipt_sha256"}
    need(type(r)is dict and set(r)==set(want)|set(ints)|hashes|{"engine_record_digest"}
         and json.dumps(r,sort_keys=True,separators=(",",":"),ensure_ascii=True).encode("ascii")==body)
    exact(r,want)
    need(all(type(r[k])is int and lo<=r[k]<=hi for k,(lo,hi)in ints.items())
         and all(type(r[k])is str and re.fullmatch(r"[a-f0-9]{64}",r[k])for k in hashes)
         and type(r["engine_record_digest"])is str and re.fullmatch(r"sha256=[A-Za-z0-9_-]{43}",r["engine_record_digest"])
         and r["unchanged_members"]+4==r["members"])
    return raw
def main():
    global PHASE
    held=None;typed=None;rc=78;closed=False
    try:
        need(len(sys.argv)==3);stage=Path(sys.argv[1]);boundary(stage)
        PHASE="startup-fds";fd_roster({0,1,2})
        held=Held(time.monotonic()+180);PHASE="stock"
        stock=stock_snapshot(held.deadline);_,m=held.file(PYTHON,stock[str(PYTHON)][1],(0,0),0o755)
        need(m==stock[str(PYTHON)][0])
        PHASE="stage";need(0<len(sys.argv[2])<=1024);expected=json.loads(sys.argv[2])
        need(type(expected)is list and len(expected)==3)
        dirs=[held.directory(p)for p in(stage,stage/"home",stage/"tmp")]
        need(all(type(v)is list and len(v)==9 and all(type(n)is int for n in v)and mark(os.fstat(fd))==v
                 and stat.S_IMODE(v[2])==0o700 and tuple(v[3:5])==held.owner and v[5]>=2
                 for fd,v in zip(dirs,expected,strict=True))
             and bounded_names(dirs[0],3)=={"home","tmp"}and not bounded_names(dirs[1],1)and not bounded_names(dirs[2],1))
        PHASE="source";raw,_=held.file(WORK/BOOTSTRAP,SOURCE,held.owner,0o644)
        active_pin,distfd=held.active_extent()
        need(raw.endswith(b"\n")and b"\r" not in raw and b"\0" not in raw)
        held.repeat();PHASE="sealed";fd,reader,path,m=seal_source(held,raw)
        PHASE="direct";output,rc=direct(reader,stage,len(raw),held.deadline)
        PHASE="typed";typed=child_result(output,rc,active_pin)
        PHASE="repeat";verify_seal(held,fd,reader,path,m,raw);held.repeat()
        need(bounded_names(distfd,2)=={ACTIVE,"receipt.json"})
        names=bounded_names(dirs[0],4);want={"home","tmp"};candidate="semgrep-1.185.0+flitzzip.security5-cp314-none-manylinux_2_34_x86_64.whl"
        need(names==want|{candidate}if rc==0 else names in(want,want|{candidate}))
        need(all(mark(os.fstat(fd))==v and not bounded_names(fd,1)for fd,v in zip(dirs[1:],expected[1:],strict=True)))
        need(stock_snapshot(held.deadline)==stock and time.monotonic()<held.deadline)
    except Exception:typed=None
    finally:
        if held is not None:
            try:closed=held.close()and DIRECT["knownClose"]
            except Exception:closed=False
    if not closed:typed=None
    if typed is not None:print(typed.decode("ascii").rstrip("\n"),flush=True)
    ok=typed is not None and rc==0
    print("FLITZ_SEMGREP_R4_BOOTSTRAP_TRANSPORT "+json.dumps({"state":"OBSERVED_TYPED_CHILD" if ok else ("UNKNOWN" if (DIRECT["attempted"] and not DIRECT["knownClose"]) or (held is not None and not closed) else "HOLD"),
          "phase":"complete" if ok else PHASE,"direct":DIRECT,"knownLocalClose":closed,
          "fdPolicy":"ISOLATED_CLOSEFROM_REQUIRED",
          "sourceRepeat":typed is not None,"activation":"NO","successor":"NO"},sort_keys=True,separators=(",",":")),flush=True)
    return 0 if ok else 78
if __name__=="__main__":
    raise SystemExit(main())
FLITZ_R4_EXACT_FLITZ_R4_PARENT_SOURCE
[[ "$flitz_r4_read_rc" == 1 && "${#FLITZ_R4_PARENT_SOURCE}" == 43470 ]] || { printf 'FLITZ_R4_COMPACT HOLD phase=embedded-source successor=NO\n'; exit 78; }
export FLITZ_R4_PARENT_SOURCE
unset flitz_r4_read_rc
set -euo pipefail
set +x
umask 077
hold() { printf 'FLITZ_SEMGREP_ACTIVE_MINIMAL_HELD_R4_OUTER HOLD phase=%s successor=NO\n' "$1"; exit 78; }
[[ -z "${LD_LIBRARY_PATH:-}" && -z "${LD_PRELOAD:-}" && -z "${LD_AUDIT:-}" &&
   -z "${BASH_ENV:-}" && -z "${ENV:-}" && -z "${GLIBC_TUNABLES:-}" ]] || hold step-loader-environment
unset LD_LIBRARY_PATH LD_PRELOAD LD_AUDIT BASH_ENV ENV GLIBC_TUNABLES
ld_names=("${!LD_@}")
(( ${#ld_names[@]} == 0 )) || hold step-other-loader-environment
unset PYTHONPATH PYTHONHOME PYTHONUSERBASE SSLKEYLOGFILE
export PATH=/usr/bin:/bin
[[ "${LANG:-}" == C.UTF-8 && "${LC_ALL:-}" == C.UTF-8 ]] || hold step-locale
expected_workflow=strmt7/FlitzZip/.github/workflows/security-code-scanning.yml@refs/heads/main
[[ "${GITHUB_ACTIONS:-}" == true && "${RUNNER_ENVIRONMENT:-}" == github-hosted &&
   "${RUNNER_OS:-}" == Linux && "${RUNNER_ARCH:-}" == X64 &&
   "${GITHUB_REPOSITORY:-}" == strmt7/FlitzZip && "${GITHUB_REF:-}" == refs/heads/main &&
   "${GITHUB_EVENT_NAME:-}" == push && "${GITHUB_RUN_ATTEMPT:-}" == 1 &&
   "${GITHUB_ACTOR:-}" == strmt7 && "${GITHUB_TRIGGERING_ACTOR:-}" == strmt7 &&
   "${GITHUB_WORKFLOW_REF:-}" == "$expected_workflow" &&
   "${ImageOS:-}" == ubuntu26 && ( "${ImageVersion:-}" == 20261214.36.1 || "${ImageVersion:-}" == 20261220.41.1 ) &&
   "${EXPECTED_MAIN:-}" =~ ^[0-9a-f]{40}$ && "$EXPECTED_MAIN" != 0000000000000000000000000000000000000000 &&
   "${EXPECTED_PARENT:-}" == 3f5282f21dc0a5e305027e754b19db2cd79b6dd7 &&
   "${GITHUB_SHA:-}" == "$EXPECTED_MAIN" && "${GITHUB_WORKFLOW_SHA:-}" == "$EXPECTED_MAIN" ]] ||
  hold provider
[[ -f /usr/bin/gnustat && ! -L /usr/bin/gnustat && -x /usr/bin/gnustat ]] || hold stock-bootstrap-type
read -r uid mode links < <(/usr/bin/gnustat -c '%u %a %h' -- /usr/bin/gnustat) || hold stock-bootstrap-stat
[[ "$uid" == 0 && "$links" == 1 && "$mode" =~ ^[0-7]{3,4}$ ]] || hold stock-bootstrap-owner
(( (8#$mode & 8#7022) == 0 )) || hold stock-bootstrap-mode
protected_parent() {
  local directory="$1" puid pmode
  while :; do
    [[ -d "$directory" && ! -L "$directory" && ! -w "$directory" ]] || hold stock-directory-type
    read -r puid pmode < <(/usr/bin/gnustat -c '%u %a' -- "$directory") || hold stock-directory-stat
    [[ "$puid" == 0 && "$pmode" =~ ^[0-7]{3,4}$ ]] || hold stock-directory-owner
    (( (8#$pmode & 8#7022) == 0 )) || hold stock-directory-mode
    [[ "$directory" == / ]] && break
    directory="${directory%/*}"
    [[ -n "$directory" ]] || directory=/
  done
}
protected_regular() {
  local path="$1" ruid rmode rlinks
  [[ "$path" == /usr/* && -f "$path" && ! -L "$path" && ! -w "$path" ]] || hold stock-file-type
  protected_parent "${path%/*}"
  read -r ruid rmode rlinks < <(/usr/bin/gnustat -c '%u %a %h' -- "$path") || hold stock-file-stat
  [[ "$ruid" == 0 && "$rlinks" == 1 && "$rmode" =~ ^[0-7]{3,4}$ ]] || hold stock-file-owner
  (( (8#$rmode & 8#7022) == 0 )) || hold stock-file-mode
}
for role in bash gnustat gnureadlink gnusha256sum git gnumktemp gnuenv gnumkdir gnurealpath python3.14; do
  path="/usr/bin/$role"
  protected_regular "$path"
  [[ -x "$path" && ! -w "$path" ]] || hold stock-tool-executable
done
[[ "$(/usr/bin/gnureadlink -- "/proc/$$/exe")" == /usr/bin/bash ]] || hold stock-shell
# Shell startup has already occurred. Reject any observed mapped nonstock
# path before starting the inert actor. No installed loader implementation claim.
shell_maps() {
  local address perms offset device inode mapping resolved count=0
  local -A seen=()
  while IFS=' ' read -r address perms offset device inode mapping; do
    count=$((count + 1))
    (( count <= 256 )) || hold shell-map-cap
    [[ -z "$mapping" || "$mapping" == \[*\] ]] && continue
    [[ "$mapping" =~ ^/[A-Za-z0-9._+/-]+$ && ${#mapping} -le 1024 ]] || hold shell-map-shape
    resolved=$(/usr/bin/gnurealpath -- "$mapping") || hold shell-map-canonical
    [[ "$resolved" == /usr/* ]] || hold shell-map-stock
    if [[ -z "${seen[$resolved]+set}" ]]; then
      protected_regular "$resolved"
      seen["$resolved"]=1
    fi
  done < "/proc/$$/maps"
  (( ${#seen[@]} >= 2 && ${#seen[@]} <= 64 )) || hold shell-map-count
  [[ "${seen[/usr/bin/bash]:-}" == 1 ]] || hold shell-map-executable
}
stock_python() {
  local size digest
  protected_regular /usr/bin/python3.14
  [[ -x /usr/bin/python3.14 && ! -w /usr/bin/python3.14 ]] || hold stock-python-type
  read -r size < <(/usr/bin/gnustat -c '%s' -- /usr/bin/python3.14) || hold stock-python-stat
  read -r digest _ < <(/usr/bin/gnusha256sum -- /usr/bin/python3.14) || hold stock-python-digest
  [[ "$size" == 7468968 && "$digest" == be9a2a5eada8c89c1c399fdfb8397179e877c20d8db0739c802f726d4d0e69fd ]] || hold stock-python-digest
}
stock_python
shell_maps
[[ "$GITHUB_WORKSPACE" == /home/runner/work/FlitzZip/FlitzZip &&
   "$RUNNER_TEMP" == /home/runner/work/_temp && "$PWD" == "$GITHUB_WORKSPACE" &&
   "$(/usr/bin/gnurealpath -- "$GITHUB_WORKSPACE")" == "$GITHUB_WORKSPACE" &&
   "$(/usr/bin/gnurealpath -- "$RUNNER_TEMP")" == "$RUNNER_TEMP" ]] || hold workspace
actor_size=10161
actor_sha=85877197d46951a48fb960af074157b80af536e4f66d6de1e798a4bb08a1ab69
module_size=33093
module_sha=d414150e5c45d494873076ea2eb73ba9d2d6b881534cc4f5ca3c8f9f145b478d
test_size=27918
test_sha=65193acf1a06bac011690255271f30a2a8fc2a73b47ee1a9cb8b9baf745ba6db
git_stock=(/usr/bin/gnuenv -i PATH=/usr/bin:/bin HOME=/nonexistent GIT_CONFIG_NOSYSTEM=1
  GIT_CONFIG_GLOBAL=/dev/null GIT_NO_REPLACE_OBJECTS=1 GIT_OPTIONAL_LOCKS=0 GIT_NO_LAZY_FETCH=1
  GIT_TERMINAL_PROMPT=0 /usr/bin/git -C "$GITHUB_WORKSPACE" -c core.fsmonitor=false -c core.hooksPath=/dev/null)
verify_source() {
  local path="$GITHUB_WORKSPACE/$1" extent="$2" expected="$3" actual
  [[ -f "$path" && ! -L "$path" && "$(/usr/bin/gnurealpath -- "$path")" == "$path" &&
     "$(/usr/bin/gnustat -c '%s' -- "$path")" == "$extent" ]] || hold exact-source-role
  read -r actual _ < <(/usr/bin/gnusha256sum -- "$path") || hold exact-source-digest
  [[ "$actual" == "$expected" ]] || hold exact-source-digest
}
verify_sources() {
  local head dirty extent commit_text line parent_count=0
  head=$("${git_stock[@]}" rev-parse --verify HEAD) || hold exact-head
  [[ "$head" == "$EXPECTED_MAIN" && "$GITHUB_SHA" == "$EXPECTED_MAIN" &&
     "$GITHUB_WORKFLOW_SHA" == "$EXPECTED_MAIN" ]] || hold exact-head
  extent=$("${git_stock[@]}" cat-file -s "$head") || hold exact-parent-extent
  [[ "$extent" =~ ^[0-9]{1,4}$ ]] && (( 10#$extent <= 8192 )) || hold exact-parent-extent
  commit_text=$("${git_stock[@]}" cat-file -p "$head") || hold exact-parent
  while IFS= read -r line; do
    [[ -n "$line" ]] || break
    if [[ "$line" == parent\ * ]]; then
      parent_count=$((parent_count + 1))
      [[ "$line" == "parent $EXPECTED_PARENT" ]] || hold exact-parent
    fi
  done <<< "$commit_text"
  (( parent_count == 1 )) || hold exact-parent
  # The existing scan's SARIF is an intentionally untracked generated output.
  # Require tracked source unchanged; no untracked source participates.
  dirty=$("${git_stock[@]}" status --porcelain=v1 --untracked-files=no) || hold exact-tracked-source
  [[ -z "$dirty" ]] || hold exact-tracked-source
  verify_source tools/semgrep_active_wcmatch_held.py "$actor_size" "$actor_sha"
  verify_source tools/semgrep_active_wcmatch_qualification.py "$module_size" "$module_sha"
  verify_source tools/semgrep_active_wcmatch_qualification_pure_tests.py "$test_size" "$test_sha"
  verify_source .github/requirements/semgrep-distribution.json 1409 54e3dedb25d999ef4304ce27ba6b83f4253cb2c2e68064d79e03aa687b49fef3
  verify_source tools/semgrep_distribution.py 12625 6091fc7fa0c2355d46e186893aa3d74f80290fce371e3c90314f4675272fab2b
  verify_source .github/requirements/requirements-semgrep-linux.txt 80779 f119927e9e858449b64e57a7c002243a676c87655d4b7f8c704a4d2449cbbe49
  verify_source tools/semgrep_active_wcmatch_bootstrap_r4.py 73095 9ac26b4ea101c4847e57f012be1f1d659d57d3d9d0d53016dfb8c0775e97116f
  verify_source .github/requirements/semgrep-security3-upstream-LICENSE.txt 26526 20c17d8b8c48a600800dfd14f95d5cb9ff47066a9641ddeab48dc54aec96e331
}
verify_sources
verify_parent_literal() {
  local digest
  [[ "${#FLITZ_R4_PARENT_SOURCE}" == 43470 ]] || hold parent-extent
  read -r digest _ < <(builtin printf '%s' "$FLITZ_R4_PARENT_SOURCE" | /usr/bin/gnusha256sum) || hold parent-digest
  [[ "$digest" == ddd1fe17bf8dc5c48fc3721ce1212c4276903e5744dd57f95d5824adbc0287cb ]] || hold parent-digest
  [[ "${#FLITZ_R4_CLOSEFROM_SOURCE}" == 4063 ]] || hold closefrom-extent
  read -r digest _ < <(builtin printf '%s' "$FLITZ_R4_CLOSEFROM_SOURCE" | /usr/bin/gnusha256sum) || hold closefrom-digest
  [[ "$digest" == bd8b5c33a92a45d3a6fe40394f08afa88e291f434268ff0fdc0a3301fef2b51a ]] || hold closefrom-digest
}
verify_parent_literal
readonly FLITZ_R4_PARENT_SOURCE FLITZ_R4_CLOSEFROM_SOURCE
rc=0
builtin printf '%s' "$FLITZ_R4_PARENT_SOURCE" | /usr/bin/gnuenv -i PATH=/usr/bin:/bin "HOME=$STAGE/home" "TMPDIR=$STAGE/tmp" LANG=C.UTF-8 LC_ALL=C.UTF-8 /usr/bin/python3.14 -I -S -B -u -c "$FLITZ_R4_CLOSEFROM_SOURCE" "$STAGE" "$MARK" || rc=$?
verify_parent_literal
verify_sources
stock_python
shell_maps
[[ "$rc" == 0 ]] || hold transport
