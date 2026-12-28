# Original clean archive-create development contract

This sibling standalone graph exercises the bounded ordinary Raw FLZIP v1
archive-create transaction controller without changing the existing
`clean_product` graph or linking the historical application. It has exactly
four C++ targets: the unchanged original Raw multi facade, the original
archive-create controller, its fixed in-memory contract, and the original
native-shaped ownership contract over an injected synthetic transport.
There is no native provider, install rule, external package, runtime loader,
default application path, or assertion of retail/Store readiness.

The controller admits a complete independently supplied source roster before
backend calls: at most 64 members, 64 KiB each, 1 MiB logical total, closed
relative path/identity/extent geometry, and a single destination leaf.
It reads exact held source bodies, verifies same-held reads, retires known
source owners in reverse, produces the existing v1 archive, and independently
checks full and every member restore against retained input bytes before
creating staging. The backend must enforce exclusive-new staging, held
identity and body verification, atomic no-replace publication, and exact
post-publication readback. A known pre-publication failure can remove only
the still-held owned staging identity. Unknown acquisition, effect, close,
or publication is terminal: no retry, later cleanup, or final overwrite.
CRC is a consistency check, not authentication or physical durability.

The fixed operation caps are 265 backend operations and 262 cooperative stop
polls, including at most three identity-owned rollback operations. The named
body cap is 3,230,052 bytes, distinct from implementation allocator overhead,
codec workspace or process RSS. The original portable contract uses only
authored synthetic memory; the genuine C++ strict and ASan/UBSan tests do not
establish native filesystem behavior or leak-sanitizer coverage.

The separate native-shaped contract admits the exact directory-prefix
identity roster (at most 448) before transport. It retains up to 512 source
chain owner slots plus one staging slot and gives each controller owner a
distinct logical token, never a borrowed root or reused raw handle. Source
bytes and staging bytes are read in bounded 4 KiB chunks with exact held
identity and EOF; the expected archive copy allows known no-effect rename
refusal and final body rechecks without relying on a checksum. The one
no-replace rename is publication authority, not name absence or a later
probe. Any unknown custody or effect fences every successor and cleanup;
foreign final names are never erased. Source double-read bytes are not an
atomic live-tree snapshot. Synthetic fixed maximum success/rollback yielded
4,845/4,848 injected transport calls, below the conservative 8,192 cap.
The combined named body cap is 4,301,512 bytes, not process RSS or total
allocator use. A future native composition must allocate and retain Plan,
Backend (including its fixed archive arena), controller State and transport
owner storage on bounded owned heap storage before any effects, with explicit
allocation-failure status. It must not place these objects on the default
Windows stack or assume native ACL, share, path or physical durability from
the synthetic transport.

Use only an independently admitted physical source and external build root.
The standalone CMake guard is a string/realpath check, not authority to
traverse or create in an arbitrary directory. Windows CMake REALPATH does not
establish physical identity across junctions, substitutions, aliases or held
handles; this graph deliberately refuses Windows host configuration until a
separate qualified launcher exists. The maintained clean Windows native root
graph remains separate and unchanged. No OS mutation, native archive creation
with user data, package, Store submission or historical license change is
authorized by this development contract.
