# Pillow 13.0.0 local ImageMath source backport

The upstream security fix is [Pillow commit f1d7ae17507a9131ee5f7599dd045a6ef4d40e08](https://github.com/python-pillow/Pillow/commit/f1d7ae17507a9131ee5f7599dd045a6ef4d40e08).
The original source release is [Pillow 13.0.0](https://pypi.org/project/pillow/13.0.0/).
The publisher advisory is [GHSA-rr9w-vmjp-9cg9](https://github.com/advisories/GHSA-rr9w-vmjp-9cg9)
(CVE-2026-137940).

The upstream fix avoids signed integer divide and remainder overflow on
32-bit image samples. The exact upstream C and regression-test changes are
applied to the matching release source. The local source version
`13.0.0+flitzzip.security1` is distinct from an upstream release.
The recipe records the exact original archive, old and new source identities,
upstream fix provenance and preserved [publisher license](LICENSE.txt).

For an explicitly acquired, verified source archive, apply the overlay
to a new private directory using the source-only tool:

```text
python tools/pillow_security_backport.py --archive <absolute-pillow-13.0.0.tar.gz> --output <new-private-directory>
```

The tool does not acquire or install a package, run the publisher's source,
or change the current dependency lock. It verifies the complete immutable
archive and emits four source roles plus a completion receipt; it does not
extract the whole archive. Receipt schema 2 checks every content extent and
SHA-256 and records the immutable recipe\'s expected Git native IDs as
provenance, rather than recalculating a Git object hash. A later full, separately qualified wheel build
must preserve the full Pillow feature set, its compiled runtime version
agreement, all applicable license notices, and existing Crawl4AI functionality.

The [arithmetic fixture](../../../../tools/research/pillow_backport_arithmetic.c)
uses the two exact patched operator definitions and an independent wider
integer reference. On 2026-12-25, the same source passed strict and ASan/UBSan
native C execution for 81 directed and 65,536 generated operand pairs,
including the originally overflowing pair. This is a narrow arithmetic
kernel test, not a loaded Pillow extension, a complete package qualification,
or an advisory disposition. No old vulnerable arithmetic was executed.

The current upstream package lock, advisory visibility, and scanner
reporting are unchanged until an actually verified package is adopted.
