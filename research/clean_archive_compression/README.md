# Original clean archive compression planning contract

This isolated development root is a concrete archive-level bridge between the
existing original ordinary Raw FLZIP v1 facade and the existing original
common CPU block codec V1. It does not import the historical application or
change either retained Raw graph, archive version, method number, native
dispatch or default. The typed receipt and selected body vector are private
memory structures, not a serialized archive or a FLZIP wire identifier.

The planner admits 1 through 64 original Raw-grammar members, at most
65,536 bytes per member and 1,048,576 total logical bytes. Empty files have
no body. For every other member it quotes one exact complete common block,
including all 64 envelope bytes, and chooses it only when strictly smaller
than the Raw payload. Equal/larger offers preserve the Raw body. Each chosen
common block is independently decoded against its original input and
checked CRC before plan success. The ordinary index/footer price budget is
identical to that of the existing Raw facade; the reported candidate price
is a comparison under that budget, not actual serialized archive length.

Full cold restore checks the independently supplied typed receipt, ordered
roster, extents, every decoded body and CRC, and all output-span disjointness
before any caller output copy. Selected cold restore checks the global
receipt geometry and only the selected body; corruption of unselected bodies
does not authenticate them. The separately admitted common V1 block digest
and member CRC establish consistency, not authenticity. A monotonic stop
flag is checked during work and before final publication into borrowed
output. Its representation may not overlap caller data or metadata; output
may not overlap expected path bytes, the receipt, source bodies, descriptors
or other outputs.

The protected direct GNU strict and ASan/UBSan source test at the exact
original R0a roles passed six positive, 11 plan-refusal, 24 shape-refusal
and 27 restore-refusal cases, with 87 checks. One fixed invented 8,200-byte
logical mixed roster quoted 8,474 Raw complete-budget bytes and 468
chosen complete-budget bytes (194 retained body bytes). This is one
synthetic demonstration of exact cold restore and strict fallback, not
a natural-file corpus, actual archive ratio, GPU, timing or general
compression claim. Maximum 64 empty members and over-limit geometry
refusals were also exercised. Named body/codec workspace caps are
23,388,384 and 11,198,624 bytes for plan and restore, respectively; neither
is RSS or a physical memory-allocation guarantee.

The separate default-OFF C++20 standalone graph pins exactly 38 source roles:
three new planner/contract roles, two unchanged Raw roles and the 33 exact
common codec-core quoted closure roles. It requires separately admitted
canonical source and external build roots, exact GNU 14.2.0 x64 and Ninja
toolchain, and explicit opt-in. The common clean compatibility macro appears
only on the common codec implementation target. The configured graph and
native build are not yet qualified. There is no install, package, supplier
download, Windows launcher, native filesystem, default application or Store
dispatch. Path/byte checks are not independent physical custody.

Only the original source scope designated in [LICENSING.md](../../LICENSING.md)
is implicated. Earlier source, grants, provenance, third-party notices and
retained archive compatibility remain separate. A real archive writer/read
method and version requires a separately reviewed format specification,
compatibility and ownership decision. This prototype does not establish
commercial binary rights, Store/WACK eligibility, signing or release.

## Separate complete archive wire research (FZARCV01)

The explicit additional option `FLITZ_ENABLE_CLEAN_COMPLETE_ARCHIVE_DEV` is OFF
by default and is admitted only within the independently opted-in standalone
research root above. It adds the existing complete-frame contract, without
changing the planner-only graph, native FLZIP identifiers, legacy Raw/Fill
readers, default dispatch, or product/installation targets.

The complete development wire uses the distinct FZARCV01 / FZARIDX1 /
FZAREND1 identifiers, 64-byte header, 48-byte footer and checked member/chunk
index. It chooses Raw, Fill, or a strictly smaller complete common V1 block;
the whole frame includes the metadata price. Full restore verifies all members
before caller output publication; selected restore verifies global metadata
and all selected chunks/member bytes, not unselected payloads. CRC and SHA
are consistency checks, not authenticity. The library uses borrowed spans,
no filesystem ownership or native dispatch. The first private physical
cohort additionally refuses any all-Raw upper bound or selected complete
extent above 16 MiB; the larger in-memory bounds are not physical admission.

The independently protected direct GNU strict and ASan/UBSan neutral
contract on the original exact source passed 786 checks in each mode,
including 6 wire goldens, 36 malformed cases, 234 single-bit checks and
8 physical-boundary controls. Separate private strict writer and cold full
and selected restores matched all original bytes in three frozen 9 MiB
workloads (three 3 MiB members per family): DBLP XML 1,515,225 complete bytes;
T2T FASTA 2,000,884; NYC TLC Parquet 9,427,126 (already compressed input).
These are bounded source-lineage measurements, not an official benchmark,
speed, GPU, native or Store qualification. On the exact same DBLP bytes,
canonical USTAR plus Zstd 1.6.0 level 22 produced 1,086,429 complete bytes
and restored all members; it was smaller than this research frame. The
formats have different selected-access geometry. There is no superiority
claim or corpus redistribution. The new configured CMake graph requires
separate actual qualification.
