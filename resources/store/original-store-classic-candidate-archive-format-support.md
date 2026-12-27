# Archive-format support: original-classic private candidate

This exact Windows x64 Release CPU profile differs from both the historical
engineering build and the WIM-disabled original Store baseline. It is an
explicit engineering candidate, not format parity, an installer or a
commercial release.

| Feature | Private candidate boundary |
| --- | --- |
| Ordinary standalone .wim | Bounded inspect, verify and extract only |
| WIM source cap | 32 MiB |
| Resource chunks | Checked raw, LZX and XPRESS profiles |
| WIM create or individual member | Unsupported |
| ESD / SWM / alternate WIM suffix | Refused by the ordinary candidate |
| Arbitrary multi-image restoration | Not supported |
| Integrity tables, link streams | Not supported by this ordinary profile |
| Owner, SID, descriptor or ACL application | Not supported |
| HIP / required-GPU paths | Disabled |
| wimlib fallback | None |

Extension admission does not substitute for strict data admission. The
ordinary reader checks source/resource geometry and the existing output
rules before admitting data. Existing explicit verification-only research
profiles remain distinct from restoration. A read or verification refusal
does not authorize output, ACL application or a legacy runtime fallback.

Other formats retain their own build capability rows; use the actual
`formats --operations` or `formats --json` output and command help. This
document does not assert universal format, variant or resource support.

The private candidate retains exact applicable historical and component
license notices. Its root LICENSE is the private historical test role, not
an approved customer license. Native graph and PE import observations do
not determine external DLL resolution, patent scope, commercial title,
certification, signing, Store approval or distribution rights.
