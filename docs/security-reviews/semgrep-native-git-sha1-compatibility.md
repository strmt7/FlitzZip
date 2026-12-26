# Exact Semgrep native Git SHA-1 compatibility reviews

These three individual source reviews are limited to the exact Git native object representation, full source/caller-context digests, Semgrep OSS 1.185.0 category semgrep, and original analyzed coordinates below. They do not approve SHA-1 for passwords, signatures, authenticity, cryptographic integrity, encryption or arbitrary data. SHA-256 independent body and context pins remain required. Raw Semgrep SARIF and all GitHub alerts remain retained; there is no scan rule, scope, severity, suppression or dismissal change. A different finding or changed source/caller/configuration requires a separate exact review. Source rights, current trust and all other security gates are unaffected.

Observed at commit 673759672cf088952e26ab87219f4eb89780239f: open alert identities #18973, #18976 and #18977 with the exact rule/path/line metadata. At commit 04fbe096762b7e378567095ca1ce23262f8e1284, normal GitHub Actions run 52013416713 job 160821027423 executed 493 rules over 1674 files, producing the three exact joined JSON/SARIF coordinates below. The unreviewed finding gate failed; coverage and raw SARIF upload succeeded. The unrelated previous nonliteral-import finding had already been corrected in tracked source; no claim about dashboard closure is made here.

## Individual reviews

### Alert 18973

Path: tools/ci/flitz_store_preflight.py, start 449:38, end 449:73. The operation in blob_pins is strictly native Git object addressing of a framed blob, explicitly not a security use. It returns independent SHA-256 over the actual body and over its Git framing as well as native SHA-1. The check_roles caller independently joins exact selected role/path/extent, native census by repository object format, externally fixed SHA-256 body and framed digest, and aggregate role accounting. The corresponding selected tests and hosted caller, fixed source role roster, audit policy and workflow remain in the exact review context. Replacing the SHA-1 coordinate with another digest would break compatibility with the actual SHA-1 repository's native Git object identity; it would not strengthen the independent SHA-256 integrity gates. No externally supplied native identity alone is treated as trust.

### Alert 18976

Path: tools/lz4_git_source_receipt.py, start 175:12, end 175:85. The native helper computes only the SHA-1 Git name of an exact typed, length-framed Git object in the fixed SHA-1 profile; the explicit non-security argument documents this limitation. Official mode compares the complete externally fixed authority record before admission. Independent SHA-256 pins check complete raw commit and inventory bodies and each selected source body, while canonical complete-tree native geometry and selected role/path/extent are checked separately. The ledger records strong selected body pins and is itself SHA-256 sealed. Native SHA-1 compatibility does not authenticate a publisher, vendor archive, signature, rights or execution. The original source, exact test oracle and verification/caller paths are pinned in this review.

### Alert 18977

Path: tools/test_lz4_git_source_receipt.py, start 21:12, end 23:6. This is the independent synthetic Git fixture's object-ID oracle. It deliberately does not call the production native helper, and it computes the native name of the independently framed synthetic object. Independent SHA-256 fixture body pins and the exact negative controls remain required. No test fixture digest is used for trust, secret generation or production security. Using a different algorithm would cease testing the SHA-1 Git-format boundary. This review is paired with the production source context, but its exact test coordinate is separate.

No other findings are covered. Keep the actual scanner enabled, preserve its full reports, and fail the existing review gate on an unexpected or changed finding.
