# Exact local Semgrep review: native Git object addressing

Review provenance: FlitzZip analyzed commit `85abc07261283b70ca3ffe606e427fdae9bc7eb8`, Semgrep OSS 1.185.0, CI job 163295771901, exact sanitized locator receipt SHA256 `b503604cd8daf49271c256f9c50cab94888f4943e89bc75fff864d2e1f46bebc`. The actual scan reported ten identical-rule matches; each locator is reviewed separately below. The local SHA256 identifiers are **not GitHub alert numbers**. Four earlier numbered reviews are listed only as historical coordinate associations, not as current authorization; the remaining six have no verified GitHub alert number. The original reports and SARIF upload remain unchanged, and no alert is dismissed or hidden. A future gate must independently join current same-run scanner reports and the exact reviewed raw source, checkout, callers, scanner configuration, gate and evidence context; stale or different rows must fail. This review concerns the exact use at the named source locators, not all SHA1 uses, other findings, rule-pack identity, or repository security.

## Individual locator reviews

### Local locator 0ee6a18db5c2280a1a260fc8a758ae9ea1d3c0ed0a501edc36a155450eb69c15

- Rule: `python.lang.security.insecure-hash-algorithms.insecure-hash-algorithm-sha1`
- Exact path and range: `tools/ci/flitz_clean_shipping_closure.py:1395:9-1395:58`
- Reviewed raw source SHA256: `43e3be509377ae6d4eae8771a81733b1a5bd17cb47238ad01eb39a02b843cb57`; native Git object: `6dadc080ce771d9ac8bf2a1a04ac02836e94fee8`.
- Historical numbered review: None verified; local scan locator only.
- Disposition: intentional native Git object addressing, not a cryptographic security use in this exact source operation. _source_pin uses length+raw SHA256+Git native SHA1+GitSHA256; single validated body comparison L1581–1588 requires all four and primitive byte/extent/LF scope, not security SHA1. The actual call explicitly sets `usedforsecurity=False`. Preserve the exact source and current context checks.

### Local locator b44fd64552364a1a66a7d59f8e51241e980c8a85c4058e95e6322f71e239a8bd

- Rule: `python.lang.security.insecure-hash-algorithms.insecure-hash-algorithm-sha1`
- Exact path and range: `tools/ci/flitz_store_preflight.py:449:38-449:73`
- Reviewed raw source SHA256: `b763f8a4ce3315ced518fc7458a0b319e3888300f0df81e446bde9e6b1b9f576`; native Git object: `88c0c099a2c8497b61ae584aa687af17291a3e9b`.
- Historical numbered review: Existing historical ledger reference 18973; not a new dashboard observation.
- Disposition: intentional native Git object addressing, not a cryptographic security use in this exact source operation. blob_pins constructs Git object frame and returns raw SHA256/native SHA1/GitSHA256; current shared role check L471 requires all three and independently tracked mode/extent. The actual call explicitly sets `usedforsecurity=False`. Preserve the exact source and current context checks.

### Local locator fa6d135e3c7f267332658a682503d29c298e394c6db47a588dcbedbece65839a

- Rule: `python.lang.security.insecure-hash-algorithms.insecure-hash-algorithm-sha1`
- Exact path and range: `tools/ci/flitzzip_clean_user_root_hosted.py:946:38-946:80`
- Reviewed raw source SHA256: `835b087f5d351e42ecee49a5550714b0a5965976a60880345072fcaf490fc924`; native Git object: `018627438db505dd6afb8b0c5b02137c938f167d`.
- Historical numbered review: None verified; local scan locator only.
- Disposition: intentional native Git object addressing, not a cryptographic security use in this exact source operation. blob_pins computes length/raw SHA256/native SHA1/GitSHA256 on privately held source. Exact expected full pin check L1064 and held file mark/EOF lifecycle; SHA1 only native address. The actual call explicitly sets `usedforsecurity=False`. Preserve the exact source and current context checks.

### Local locator 644920a6cb17a8ae14ac37541817000e9f8c1e64d2dbfd07d533be59c2f0ab3b

- Rule: `python.lang.security.insecure-hash-algorithms.insecure-hash-algorithm-sha1`
- Exact path and range: `tools/ci/flitzzip_lean_real_workload_fixture.py:80:35-80:85`
- Reviewed raw source SHA256: `83de555ba1f434a46d09ff1cb9fa2a49da804bc4177914609d070370a211c055`; native Git object: `876d4332a429d3efd8720cc22f4c08c6eaddd001`.
- Historical numbered review: None verified; local scan locator only.
- Disposition: intentional native Git object addressing, not a cryptographic security use in this exact source operation. fourpins computes raw SHA256/native Git SHA1/GitSHA256 together; exact source/output role matching uses full tuple. The actual call explicitly sets `usedforsecurity=False`. Preserve the exact source and current context checks.

### Local locator c6af7867ac061926e51bb9c05f427d4380ded774ef1f6a1cc0d098d7ff888125

- Rule: `python.lang.security.insecure-hash-algorithms.insecure-hash-algorithm-sha1`
- Exact path and range: `tools/ci/flitzzip_lean_real_workload_fixture.py:145:10-145:76`
- Reviewed raw source SHA256: `83de555ba1f434a46d09ff1cb9fa2a49da804bc4177914609d070370a211c055`; native Git object: `876d4332a429d3efd8720cc22f4c08c6eaddd001`.
- Historical numbered review: None verified; local scan locator only.
- Disposition: intentional native Git object addressing, not a cryptographic security use in this exact source operation. Streaming owner computes raw SHA256 plus framed GitSHA1 and GitSHA256 simultaneously; all bounded bytes and exact EOF/identity; SHA1 native address only. The actual call explicitly sets `usedforsecurity=False`. Preserve the exact source and current context checks.

### Local locator 740ba958e2c0ffdbe377b99eb1d90458e7b9b02ddf35a0c1806a7e8643569c66

- Rule: `python.lang.security.insecure-hash-algorithms.insecure-hash-algorithm-sha1`
- Exact path and range: `tools/ci/test_flitz_clean_shipping_closure.py:2167:14-2167:55`
- Reviewed raw source SHA256: `7c4e2a1a452882c3e039e7a86f6a5052f9ee27473cf1dd6caa5c37f9203cb465`; native Git object: `c56dabb722598f5cde2c3c2e7278b6d51c70e999`.
- Historical numbered review: None verified; local scan locator only.
- Disposition: intentional native Git object addressing, not a cryptographic security use in this exact source operation. source_pin generates synthetic same-schema test rows incl strong(raw), git1, strong(blob), not trust derived from SHA1. The actual call explicitly sets `usedforsecurity=False`. Preserve the exact source and current context checks.

### Local locator d85e21d213c357a41bcd066154ea4c86b383afcdde75dcf4d377a68fc77a0c32

- Rule: `python.lang.security.insecure-hash-algorithms.insecure-hash-algorithm-sha1`
- Exact path and range: `tools/ci/test_flitz_store_preflight_hosted.py:335:9-335:51`
- Reviewed raw source SHA256: `ea46ce9ab849a324eeff77a7024d8683105296d7bfe28e8e5762d12621f203ba`; native Git object: `63be01226bd2a347ad216468df2669da86817a36`.
- Historical numbered review: None verified; local scan locator only.
- Disposition: intentional native Git object addressing, not a cryptographic security use in this exact source operation. shipping_replace builds synthetic fixture full fourpin from held body and strong SHA256; tests selection/refusal, not cryptographic security. The actual call explicitly sets `usedforsecurity=False`. Preserve the exact source and current context checks.

### Local locator f20efc15589537a5a657c6be66a007d8d39f62dca3ef3d02c97c6d2ef4d310a3

- Rule: `python.lang.security.insecure-hash-algorithms.insecure-hash-algorithm-sha1`
- Exact path and range: `tools/flitz_semgrep_private_wheel_body_parent.py:491:12-491:103`
- Reviewed raw source SHA256: `3bf3f40f4e55a1447afba0cfa34ef08438b8ffc417f869386a89c0f42b58ed66`; native Git object: `b6ca3620828c32781fbe7218186eda7aab51a389`.
- Historical numbered review: Existing historical ledger reference 18983; not a new dashboard observation.
- Disposition: intentional native Git object addressing, not a cryptographic security use in this exact source operation. native_blob L490–491 computes Git SHA1 native addressing only; tracked child/parent role inventory independently exact size+SHA256 pin, named/held body and current caller/loader relation; L547/568 native equality is additional. The actual call explicitly sets `usedforsecurity=False`. Preserve the exact source and current context checks.

### Local locator 4898234abe5292116477604ee6cfc52441e9c8c9ecbb6c723e3b89d34d92a070

- Rule: `python.lang.security.insecure-hash-algorithms.insecure-hash-algorithm-sha1`
- Exact path and range: `tools/lz4_git_source_receipt.py:175:12-175:85`
- Reviewed raw source SHA256: `77b018c2f0dc24bba8a1c5713522544f0f8f7ac78e2f8f79f5b9fb535eee69ff`; native Git object: `f1d1e3650b6ba24c2cf023f4c97c8414cf91bade`.
- Historical numbered review: Existing historical ledger reference 18976; not a new dashboard observation.
- Disposition: intentional native Git object addressing, not a cryptographic security use in this exact source operation. native(kind,raw) explicitly nonsecurity Git object addressing. commit_check pins exact raw commit SHA256 and Git tree; reconstruct pins root strong SHA256 and produces canonical SHA256 tree ledger; selected bodies independently exact raw size/SHA256 then native address. No reliance on SHA1 for authorization. The actual call explicitly sets `usedforsecurity=False`. Preserve the exact source and current context checks.

### Local locator 36660a73226a17f143a009af23d6a1af55fbb980b7ff8862cc379ceda2e760d2

- Rule: `python.lang.security.insecure-hash-algorithms.insecure-hash-algorithm-sha1`
- Exact path and range: `tools/test_lz4_git_source_receipt.py:21:12-23:6`
- Reviewed raw source SHA256: `5096c6e4889b80cc99cb4b8348c11b02321ed4c366e915a3c86f31d0b35dc0d6`; native Git object: `6014a1d8f03dbebc844ef72d92ed7220ebf04fdc`.
- Historical numbered review: Existing historical ledger reference 18977; not a new dashboard observation.
- Disposition: intentional native Git object addressing, not a cryptographic security use in this exact source operation. object_id constructs synthetic Git commit/tree/blob object identifiers for exact fixtures. Test evidence only, not a crypto security boundary. The actual call explicitly sets `usedforsecurity=False`. Preserve the exact source and current context checks.

## Current exact raw locator relation after the private transport correction

The genuine Semgrep OSS 1.185.0 scan of `c71e1983cf920f94fdaedce31c9d8095204f0658`
(run 52898334425, job 163766757994) completed with nine raw blocking locators.
The previous local exact-ten gate refused this changed roster, and the original
scanner reports and SARIF upload remain intact. Current sanitized locator receipt
SHA256: `c559c87b4ba545c0bd68aae3e078f1458ff86326c303b1a75f3dab24e85326c9`.
The exact prior ten raw locators from
`2e4c81a15047e3b48b3b3be2d10291df39a5394d` have sanitized locator SHA256
`8e95c40950c8abc9a96db96602693ebb7845da50f16b6769a8700d899eaf59cf`.
This observed difference removes only the private generated-file transport
locator on `tools/ci/flitzzip_lean_real_workload_fixture.py:145:10-145:76`
(old local ID `c6af7867ac061926e51bb9c05f427d4380ded774ef1f6a1cc0d098d7ff888125`).
The source correction retains SHA256 extent and framed integrity checks;
there is no scanner rule suppression, output filtering or alert dismissal.
If that retired raw locator returns, the current exact local gate refuses it.
The original ten historical reviews and their four numbered historical
associations above are preserved; they are not current scan authorization.

Eight surviving raw locators retain their original local IDs. The ninth is
the unchanged raw coordinate of the tracked Git native-address operation
at line 80; its source body changed, so its derived local identity changes.
This is not a new raw scanner row or a GitHub alert number. The new active
relation checks only this exact nine-row set, after independently joining
the current scanner reports and exit code and rechecking the current checkout,
native object metadata, strong source hashes, exact caller context and
historical associations. This observation
does not prove a future scan result, overall security or release readiness.

### Local locator 1a8cf21b968680658fc2287bb1aa0565027fab6f6ca16bcc16c6a769b91189e2

- Rule: `python.lang.security.insecure-hash-algorithms.insecure-hash-algorithm-sha1`
- Exact path and range: `tools/ci/flitzzip_lean_real_workload_fixture.py:80:35-80:85`
- Reviewed current raw source SHA256: `168609daf2b5198437a7faaba8a6fbb1dcb622c434091ac5bf22225ac8975d7e`; native Git object:
  `e272187be7e4908b2789e09fdb053a374eb0b467`.
- Replaces prior source-local ID `644920a6cb17a8ae14ac37541817000e9f8c1e64d2dbfd07d533be59c2f0ab3b`; no numbered historical
  association verified; current raw locator is unchanged.
- Disposition: intentional native Git object addressing for the tracked checkout
  donor, not SHA1 as a cryptographic security use. The call explicitly sets
  `usedforsecurity=False` and remains paired with independent SHA256 source
  and framed integrity checks. The removed private generated-file transport
  role no longer uses this native address. Only the exact current context,
  source and independently joined scan can admit this local relation.

## Forward exact current raw locator relation after the shared SHA1 migration

Genuine Semgrep OSS 1.185.0 scanned `880bfa6ec6fb77cbc3df3b808ff7289f6896c8a2`
(run 53080343599, job 164368367478). The complete joined locator receipt
contained nine raw SHA1-rule rows (2033 bytes, SHA256
`031d83b4cf7e3b7f22b2530a62dfc87d74de5199a64f7c4ff32c7c65beb5119d`).
The previous local review gate refused, while actual coverage and SARIF upload
succeeded. No raw job log is retained or asserted here. Five local IDs remain
unchanged. Four independently checked source-local IDs change, and one of
the four exact raw coordinates shifts. No SARIF result is deleted, no rule
is suppressed, and no GitHub alert is dismissed. These exact source-local
nonsecurity decisions require the complete newly joined current report and
exact current native/strong source and caller-context pins to admit a later
scan. They do not prove a future result or overall security, distribution
rights, Store approval, or release readiness. The complete prior v2 policy
and its earlier observations and historical ten rows are frozen separately
from current admission.

### Local locator d276985bef91f23f3a9752ab88e843011634ad73390ac2a568480ff1e73757bc

- Rule: `python.lang.security.insecure-hash-algorithms.insecure-hash-algorithm-sha1`
- Exact path and range: `tools/ci/flitz_clean_shipping_closure.py:1395:9-1395:58`
- Reviewed current raw source SHA256: `0f1e2ba5016e3930902d1b85e94d89100d491adf921e1d7056c6bd70f4555bba`; native Git object: `78947299da7271b71c0d506540cd930537b71b9d`.
- Replaces prior source-local ID `0ee6a18db5c2280a1a260fc8a758ae9ea1d3c0ed0a501edc36a155450eb69c15`.
- Disposition: intentional native Git object addressing. _source_pin frames a Git blob and returns raw SHA256 plus native SHA1 and framed SHA256. The current native-width relation uses these exact independent source pins; SHA1 is Git addressing, not a cryptographic authorization hash.
  This exact call explicitly sets `usedforsecurity=False`. All exact current context
  and independent strong-integrity checks remain required.

### Local locator 42dfc573f239bdcb5dd0170dd0aaefc01ace01843ff52a3cb7dca8d1ee90b2cb

- Rule: `python.lang.security.insecure-hash-algorithms.insecure-hash-algorithm-sha1`
- Exact path and range: `tools/ci/test_flitz_clean_shipping_closure.py:2167:14-2167:55`
- Reviewed current raw source SHA256: `2989e55664782f6823d931458ba1958a107acea905fa4074bb7564b560021769`; native Git object: `7e0041747eb7a9110a0d6c46cd33710ec4c5f7b3`.
- Replaces prior source-local ID `740ba958e2c0ffdbe377b99eb1d90458e7b9b02ddf35a0c1806a7e8643569c66`.
- Disposition: intentional native Git object addressing. source_pin constructs invented fixture raw SHA256, framed Git SHA1 and framed SHA256. This is a test-only source-pin helper, not a shipping or runtime trust decision.
  This exact call explicitly sets `usedforsecurity=False`. All exact current context
  and independent strong-integrity checks remain required.

### Local locator 84b30d5143c3390e6c4ad3938ef63b2ee139ff2db00c5556fe2d6c5916d76fdf

- Rule: `python.lang.security.insecure-hash-algorithms.insecure-hash-algorithm-sha1`
- Exact path and range: `tools/ci/flitz_store_preflight.py:449:38-449:73`
- Reviewed current raw source SHA256: `6c3596069834323d0efa0fa8de23a1aa2df74adfe86526ea17e0258eaae82ef3`; native Git object: `1152e97ab36891b2e62b0f3d716b79bcc4d873f5`.
- Replaces prior source-local ID `b44fd64552364a1a66a7d59f8e51241e980c8a85c4058e95e6322f71e239a8bd`.
- Disposition: intentional native Git object addressing. blob_pins returns raw SHA256, framed native SHA1 and framed SHA256; the shared-source relation independently checks exact role bytes, strong hashes and current native Git object addressing. Prior numbered historical association 18973 is explanatory, not a new dashboard decision.
  This exact call explicitly sets `usedforsecurity=False`. All exact current context
  and independent strong-integrity checks remain required.

### Local locator 9bbcfed601cd2e1adcb9b9c752822504a966d83b9fb23a0c294ba3a9ab75114b

- Rule: `python.lang.security.insecure-hash-algorithms.insecure-hash-algorithm-sha1`
- Exact path and range: `tools/ci/test_flitz_store_preflight_hosted.py:340:9-340:51`
- Reviewed current raw source SHA256: `ebecc7b9fbdf1a283bad885a0a3ef79011cae01a4422a7ee82318efe308a060b`; native Git object: `8f1673d2ace61f196c4e0ca44af5949170af9e53`.
- Replaces prior source-local ID `d85e21d213c357a41bcd066154ea4c86b383afcdde75dcf4d377a68fc77a0c32`.
- Disposition: intentional native Git object addressing. shipping_replace constructs independent invented shipping-role fixture pins (raw SHA256, Git SHA1, framed SHA256) and selects native width only for its fixture census. The exact coordinate shifted from 335 to 340; this test-only helper does not grant deployed commercial rights or authorize release.
  This exact call explicitly sets `usedforsecurity=False`. All exact current context
  and independent strong-integrity checks remain required.
