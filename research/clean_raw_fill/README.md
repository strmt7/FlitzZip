# Original ordinary FLZIP Raw and Fill development facade

This standalone original development root serializes a closed ordinary
FLZIP version-one subset, using only existing documented method zero (Raw)
and method one (Fill). One nonempty constant member consumes zero stored
payload bytes through the existing 18-byte block descriptor and strictly
beats its Raw body even for one decoded byte. Empty members have no block.
Nonconstant members retain exact Raw bytes; a roster with no winning Fill
member yields the unchanged original ordinary Raw v1 producer result.
No new archive extension, version, method number or product default is
introduced.

The original C++20 facade admits 1 through 64 regular members, at most
65,536 bytes each and 1,048,576 total logical bytes, using the existing
original Raw path grammar, order and conflict admission. Its bounded
ordinary reader accepts the same Raw/Fill subset under exact version-one
or version-three SUZP/SUZF framing, with one block per nonempty member,
contiguous canonical stored windows, zero relative block offset, no
deduplicated or shared payload windows and no directory records. It is not
a general version-three reader or implementation of other legacy methods.
Metadata inspection checks shape, not CRC of unselected bodies.

Selected cold restore checks global metadata and the selected CRC; full
restore checks every CRC and the entire independent output roster before
any copy or fill. Output spans may not alias the archive, descriptor,
expected path bytes, stop flag or one another. The monotonic stop flag is
checked during bounded work, including logical Fill CRC computation, and
before the final nonthrowing copy/fill phase. No refusal changes caller
output. A late stop after that final check is not a retroactive failure.
CRC is consistency, not authenticity.

The exact protected direct GNU strict and ASan/UBSan source contract
passed both three-TU compile/link/run profiles, with nine positive,
28 malformed, 11 writer-refusal and 47 restore-refusal controls (269
checks). Its independent append-only table CRC oracle and fixed wire
goldens exercised actual serialized in-memory v1 and ordinary v3 narrow
restoration. The invented small mixed fixture is 182 bytes rather than
185 Raw bytes; the separate maximum 64-member, 1 MiB logical fixture
(16 constant 64 KiB members and 48 empty members) serializes to 2,756
bytes and cold-restores exactly. These are synthetic data and a scoped
existing-method wire observation, not natural compression ratios,
performance, general legacy compatibility, physical file publication,
Windows native behavior or LeakSanitizer coverage.

The standalone graph is off by default, pins exactly five original source
roles (three new + the two unchanged Raw roles), uses separately admitted
GNU 14.2.0 x64/Ninja and an independently admitted external build directory;
its configured CMake and native Windows paths remain unqualified. The graph
does not link the historical application, the common block codec or the
separate clean archive compression-plan graph. No package, installation,
signing, supplier acquisition, default, WACK or Store dispatch is included.

Only the original source scope in [LICENSING.md](../../LICENSING.md) is
implicated; prior grants, authorship, notices, pre-existing native FLZIP
format facts and separately applicable licenses remain unchanged. The
mature reader and writer still require separate exact reciprocal native
interchange qualification of this subset. This development contract is not
a retail archive application or commercial distribution authorization.
