# Original clean archive-create development contract

This sibling standalone graph exercises the bounded ordinary Raw FLZIP v1
archive-create transaction controller without changing the existing
`clean_product` graph or linking the historical application. It has exactly
three C++ targets: the unchanged original Raw multi facade, the original
archive-create controller, and its fixed in-memory contract. There is no
native provider, install rule, external package, runtime loader, default
application path, or assertion of retail/Store readiness.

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

Use only an independently admitted physical source and external build root.
The standalone CMake guard is a string/realpath check, not authority to
traverse or create in an arbitrary directory. Windows CMake REALPATH does not
establish physical identity across junctions, substitutions, aliases or held
handles; this graph deliberately refuses Windows host configuration until a
separate qualified launcher exists. The maintained clean Windows native root
graph remains separate and unchanged. No OS mutation, native archive creation
with user data, package, Store submission or historical license change is
authorized by this development contract.
