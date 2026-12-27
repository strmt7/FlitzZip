"""Bounded retail SOURCE-map evidence only; no title, commercial or binary rights."""

from dataclasses import dataclass

import flitz_license_provenance as provenance

SCHEMA = "flitz-retail-source-map/1"
LIMIT = 4096
MAX_MAP = 2 * 1024**2
UNLINKED = frozenset(
    {
        "src/cli/main.cpp",
        "src/core/archive.cpp",
        "src/gpu/gpu_codec.cpp",
        "src/gpu/gpu_codec.hpp",
    }
)
VENDOR = {
    "strmt7/FlitzZip": {
        "third_party/miniz/": ("third_party/miniz/COMPONENT-NOTICES.txt", "third_party/miniz/LICENSE"),
        "third_party/bzip2/": ("third_party/bzip2/LICENSE",),
        "third_party/xz_embedded/": ("third_party/xz_embedded/COPYING",),
        "third_party/lzma_sdk/": ("third_party/lzma_sdk/LICENSE",),
        "third_party/lz4/": ("third_party/lz4/COMPONENT-NOTICES.txt", "third_party/lz4/LICENSE"),
        "third_party/zstd/": (
            "third_party/zstd/COMPONENT-NOTICES-1.txt",
            "third_party/zstd/COMPONENT-NOTICES-2.txt",
            "third_party/zstd/LICENSE",
        ),
        "third_party/lhasa/": ("third_party/lhasa/COMPONENT-NOTICES.txt", "third_party/lhasa/COPYING.md"),
    },
    "strmt7/FlitzFS": {
        "third_party/blake3/": (
            "third_party/blake3/LICENSE_A2",
            "third_party/blake3/LICENSE_A2LLVM",
            "third_party/blake3/LICENSE_CC0",
        ),
    },
    "strmt7/FlitzRAM": {},
}
PENDING_RUNTIME_NOTICES = {
    "strmt7/FlitzZip": (
        "third_party/zstd/COMPONENT-NOTICES-1.txt",
        "third_party/zstd/COMPONENT-NOTICES-2.txt",
        "third_party/zstd/LICENSE",
    ),
    "strmt7/FlitzFS": ("third_party/unicode-license.txt",),
    "strmt7/FlitzRAM": (),
}
ANCHOR_NOTICES = {
    "strmt7/FlitzZip": ("LICENSE", "LICENSES/Flitz-Noncommercial-1.0.txt", "LICENSING.md"),
    "strmt7/FlitzFS": ("LICENSE", "LICENSES/Flitz-Noncommercial-1.0.txt", "LICENSING.md"),
    "strmt7/FlitzRAM": ("LICENSE", "LICENSES/AGPL-3.0.txt", "LICENSING.md"),
}
PROFILE = {
    "strmt7/FlitzZip": "STAGE_A_WINDOWS_X64_CPU_WIM_DISABLED_LEXICAL",
    "strmt7/FlitzFS": "CFAPI_P1_CORE_DRIVER_FREE_LEXICAL",
    "strmt7/FlitzRAM": "PRIVATE_APP_OWNED_DATASET_LEXICAL",
}
GAPS = {
    "strmt7/FlitzZip": (
        "COMPILER_DEPENDENCIES",
        "EXTRACTED_SDK_MEMBERS",
        "FINAL_PE_IMPORTS",
        "GENERATED_HEADERS",
        "LINK_RETAINED_MEMBERS",
        "OWNER_TITLE",
        "PACKAGE_PAYLOAD",
        "RUNTIME_RIGHTS",
        "WIM_PARITY",
    ),
    "strmt7/FlitzFS": (
        "ACTUAL_CFAPI_PRODUCT_TARGET",
        "COMPILER_DEPENDENCIES",
        "FINAL_PE_IMPORTS",
        "LINK_RETAINED_MEMBERS",
        "OWNER_TITLE",
        "PACKAGE_PAYLOAD",
        "RUNTIME_RIGHTS",
        "UNINSTALL_RECOVERY",
    ),
    "strmt7/FlitzRAM": (
        "ACTUAL_WINDOWS_PRODUCT_TARGET",
        "COMPILER_DEPENDENCIES",
        "FINAL_PE_IMPORTS",
        "LINK_RETAINED_MEMBERS",
        "OWNER_TITLE",
        "PACKAGE_PAYLOAD",
        "RUNTIME_RIGHTS",
    ),
}


class Hold(ValueError):
    """Finite refusal label, never a caller-provided path."""


def need(ok, code):
    if not ok:
        raise Hold(code)


@dataclass(frozen=True)
class RetailMapApproval:
    source: provenance.SourceApproval
    map_pin: tuple[int, str]
    exact_roster: tuple[str, ...]


def expected_role(repo, path):
    need(repo in PROFILE and provenance.valid_path(path), "SOURCE_PATH")
    if repo == "strmt7/FlitzZip" and path in UNLINKED:
        return "UNLINKED_AUTOMATION_REVIEW_REQUIRED", ()
    if path.startswith("third_party/"):
        matches = [refs for prefix, refs in VENDOR[repo].items() if path.startswith(prefix)]
        need(len(matches) == 1, "VENDOR_SCOPE")
        return "PERMISSIVE_VENDOR_OR_ADAPTATION_REVIEW_REQUIRED", matches[0]
    return "OWNER_ALTERNATIVE_GRANT_REQUIRED", ()


def candidate_pin(row, width):
    need(
        type(row) is dict
        and row.get("mode") == "100644"
        and provenance.number(row.get("bytes"), 2 * 1024**2)
        and provenance.hex_id(row.get("sha256"), 64)
        and provenance.hex_id(row.get("native"), width),
        "SOURCE_PIN",
    )
    return (row["mode"], row["bytes"], row["sha256"], row["native"])


def anchor_notices(repo, source_rows):
    """Select exact history/owner notice anchors from the same provenance boundary."""
    need(repo in PROFILE and type(source_rows) is dict, "NOTICE_BOUNDARY")
    try:
        selected = provenance.boundary_profile(repo, source_rows)
    except provenance.Hold as error:
        reason = {
            "LEGACY_ROOT_PIN": "LEGACY_NOTICE_ROOT_PIN",
            "LEGACY_ARCHIVE_PIN": "LEGACY_NOTICE_ARCHIVE_PIN",
            "MIXED_LICENSE_ROSTER": "MIXED_NOTICE_ROSTER",
            "MIXED_LICENSE_PIN": "MIXED_NOTICE_PIN",
        }.get(str(error), "NOTICE_BOUNDARY")
        raise Hold(reason) from None
    if selected == provenance.PROFILE:
        return ANCHOR_NOTICES[repo]
    fixed = provenance.MIXED_BOUNDARY_PINS[repo]
    return tuple(sorted(set(ANCHOR_NOTICES[repo]) | set(fixed)))


def validate_map(doc, repo, head, tree, source_rows, roster):
    need(
        repo in PROFILE
        and type(roster) is tuple
        and 0 < len(roster) <= LIMIT
        and tuple(sorted(set(roster))) == roster
        and all(provenance.valid_path(p) for p in roster),
        "APPROVED_ROSTER",
    )
    width = 64 if repo == "strmt7/FlitzRAM" else 40
    need(provenance.hex_id(head, width) and provenance.hex_id(tree, width), "NATIVE_CONTEXT")
    need(
        type(doc) is dict
        and set(doc)
        == {
            "schema",
            "repository",
            "head",
            "tree",
            "profile",
            "sourceRows",
            "notices",
            "pendingRuntimeNotices",
            "closureGaps",
            "authority",
        }
        and doc["schema"] == SCHEMA
        and doc["repository"] == repo
        and doc["head"] == head
        and doc["tree"] == tree
        and doc["profile"] == PROFILE[repo]
        and doc["closureGaps"] == list(GAPS[repo])
        and doc["pendingRuntimeNotices"] == list(PENDING_RUNTIME_NOTICES[repo]),
        "MAP_CONTEXT",
    )
    need(
        doc["authority"]
        == {
            "ownerTitle": "UNASSESSED",
            "feeClearance": "UNASSESSED",
            "commercialization": "UNASSESSED",
            "distribution": "HOLD_UNASSESSED",
            "coverage": "LEXICAL_ONLY",
            "historicalGrantsPreserved": True,
            "productActivation": False,
        },
        "MAP_AUTHORITY",
    )
    need(
        type(doc["authority"]["historicalGrantsPreserved"]) is bool
        and type(doc["authority"]["productActivation"]) is bool,
        "MAP_AUTHORITY",
    )
    need(
        type(source_rows) is dict
        and type(doc["sourceRows"]) is list
        and len(doc["sourceRows"]) == len(roster)
        and type(doc["notices"]) is list
        and len(doc["notices"]) <= 32,
        "MAP_ROSTER",
    )
    anchors = anchor_notices(repo, source_rows)
    expected_notices = set(PENDING_RUNTIME_NOTICES[repo]) | set(anchors)
    counts = {}
    total = 0
    for p, row in zip(roster, doc["sourceRows"], strict=True):
        need(
            type(row) is dict
            and set(row) == {"path", "mode", "bytes", "sha256", "native", "role", "noticeRefs"}
            and row["path"] == p
            and p in source_rows,
            "SOURCE_ROW",
        )
        expected, notices = expected_role(repo, p)
        need(row["role"] == expected and row["noticeRefs"] == list(notices), "SOURCE_ROLE")
        need(candidate_pin(row, width) == candidate_pin(source_rows[p], width), "CURRENT_PIN")
        total += row["bytes"]
        need(total <= 64 * 1024**2, "SOURCE_TOTAL")
        counts[expected] = counts.get(expected, 0) + 1
        expected_notices.update(notices)
    notice_paths = []
    for row in doc["notices"]:
        need(
            type(row) is dict
            and set(row) == {"path", "mode", "bytes", "sha256", "native", "review"}
            and row["path"] in expected_notices
            and row["path"] in source_rows
            and row["review"]
            == ("SOURCE_GRANT_HISTORY_ONLY" if row["path"] in anchors else "TEXT_ONLY_TERMS_REVIEW_REQUIRED"),
            "NOTICE_ROW",
        )
        need(candidate_pin(row, width) == candidate_pin(source_rows[row["path"]], width), "NOTICE_PIN")
        notice_paths.append(row["path"])
    need(notice_paths == sorted(expected_notices), "NOTICE_ROSTER")
    return {"sourceRoles": len(roster), "sourceBytes": total, "noticeRoles": len(notice_paths), "roleCounts": counts}


def outcome(state, reason):
    return {
        "schema": "flitz-retail-source-map-result/1",
        "state": state,
        "reason": reason,
        "coverage": "LEXICAL_ONLY",
        "ownerTitle": "UNASSESSED",
        "feeClearance": "UNASSESSED",
        "commercialization": "UNASSESSED",
        "sourceDistribution": "HOLD_UNASSESSED",
        "binaryDistribution": "HOLD_UNASSESSED",
        "productActivation": False,
        "historicalGrantsPreserved": True,
        "invocationAuthorized": False,
        "uploadAuthorized": False,
    }


ROUTE_SCHEMA = "flitz-retail-route-evidence/1"
ROUTE_COMMON = {
    "distributionPath": "MICROSOFT_STORE_MSIX_ONLY",
    "baseApp": "FREE",
    "premiumPath": "OFFICIAL_STORE_DURABLE_ADDON_ONLY",
    "storeRegistration": "CURRENT_PRIMARY_NEW_ONBOARDING_NO_REGISTRATION_FEE",
    "publisherAccount": "TRUTHFUL_INDIVIDUAL_OR_COMPANY_AS_REQUIRED",
    "businessTradeProfessionAccount": "COMPANY_REQUIRED",
    "statutoryBusinessTaxAndDomainCosts": "UNASSESSED",
    "salesShare": "OWNER_ACCEPTS_15_PERCENT_FROM_SALES_ONLY",
    "allowedPaidPrerequisites": "NONE",
    "acceptedMSIXSigning": "STORE_SERVICE_ONLY",
    "detachedSigning": "NOT_AUTHORIZED",
    "customKernelDriver": "EXCLUDED",
    "wixBinaryRetailDependency": "EXCLUDED_REVENUE_THRESHOLD_TERMS",
    "historicalSourceGrants": "PRESERVED",
    "retailCustomerTerms": "DISTINCT_FROM_PUBLIC_NONCOMMERCIAL_SOURCE_TERMS",
    "storeDefaultCustomerTerms": "SALT_IF_NO_SEPARATE_VALID_TERMS",
    "customCustomerTermsMinimum": "NO_MORE_RESTRICTIVE_THAN_MICROSOFT_USAGE_RULES",
    "actualCustomerTermsAndTitle": "UNASSESSED",
    "actualFees": "UNASSESSED",
    "actualPublisherVerification": "UNASSESSED",
    "actualCommercialRights": "UNASSESSED",
    "actualPackageStoreAcceptance": "UNASSESSED",
    "submission": False,
    "primaryEvidence": (
        "https://learn.microsoft.com/en-us/windows/apps/publish/partner-center/open-a-developer-account",
        "https://learn.microsoft.com/en-us/windows/apps/publish/get-started",
        "https://learn.microsoft.com/en-us/windows/apps/publish/publish-your-app/add-on/what-are-add-ons",
        "https://docs.firegiant.com/wix/osmf/",
        "https://learn.microsoft.com/en-us/legal/windows/agreements/app-developer-agreement",
        "https://learn.microsoft.com/en-us/windows/apps/publish/publish-your-app/msix/app-package-requirements",
    ),
}
ROUTE_PRODUCT = {
    "strmt7/FlitzZip": {
        "runtime": "ORIGINAL_CANDIDATE_CLOSURE_NOT_ESTABLISHED",
        "freeAccess": "READ_VERIFY_RECOVERY_CANCEL_UNRESTRICTED",
    },
    "strmt7/FlitzFS": {
        "runtime": "INBOX_CFAPI_USER_MODE_NO_CUSTOM_DRIVER",
        "freeAccess": "READ_EXPORT_HYDRATE_RECOVERY_CANCEL_UNRESTRICTED",
        "vault": "USER_CONTROLLED_DURABLE_OUTSIDE_PACKAGE_CACHE_REQUIRED",
        "uninstall": "UNHYDRATED_PLACEHOLDERS_MAY_BE_PERMANENTLY_DELETED",
        "forcedRemovalRecovery": "INDEPENDENT_COLD_VAULT_INDEX_RECOVERY_REQUIRED",
        "disableDisconnect": "EXACT_DRAIN_EXPORT_AND_KNOWN_RETIREMENT_REQUIRED",
        "actualRecovery": "UNASSESSED",
        "primaryEvidence": (
            "https://learn.microsoft.com/en-us/windows/win32/api/cfapi/nf-cfapi-cfunregistersyncroot",
            "https://learn.microsoft.com/en-us/uwp/api/windows.storage.provider.storageprovidersyncrootmanager.unregister",
        ),
    },
    "strmt7/FlitzRAM": {
        "runtime": "APP_OWNED_DATASET_NO_GLOBAL_MEMORY_DRIVER",
        "freeAccess": "READ_EXPORT_RECOVERY_CANCEL_UNRESTRICTED",
    },
}


@dataclass(frozen=True)
class RetailRouteApproval:
    source_map: RetailMapApproval
    route_pin: tuple[int, str]


def route_record(repo, head, tree, map_sha):
    need(repo in PROFILE, "ROUTE_CONTEXT")
    width = 64 if repo == "strmt7/FlitzRAM" else 40
    need(
        provenance.hex_id(head, width) and provenance.hex_id(tree, width) and provenance.hex_id(map_sha, 64),
        "ROUTE_CONTEXT",
    )

    def record(values):
        return {key: list(value) if type(value) is tuple else value for key, value in values.items()}

    return {
        "schema": ROUTE_SCHEMA,
        "repository": repo,
        "head": head,
        "tree": tree,
        "sourceMapSHA256": map_sha,
        "common": record(ROUTE_COMMON),
        "product": record(ROUTE_PRODUCT[repo]),
    }


def evaluate_route(map_raw, approved, relation_raw, census_raw, route_raw):
    # A primary-source route description is not a joined commercial permission,
    # publisher account, verified current fee statement or accepted package.
    # Deliberately never accept a wider route or promote observed source status.
    try:
        need(type(approved) is RetailRouteApproval and type(approved.source_map) is RetailMapApproval, "ROUTE_APPROVAL")
        a = approved.source_map
        mapped = evaluate(map_raw, a, relation_raw, census_raw)
        if mapped["state"] != "SOURCE_MAP_COHERENT":
            return mapped
        route = provenance.decoded(route_raw, approved.route_pin, 16384)
        expected = route_record(a.source.repository, a.source.head, a.source.tree, a.map_pin[1])
        need(type(route) is dict and route == expected and type(route["common"]["submission"]) is bool, "ROUTE_CONTEXT")
        return mapped | {
            "routeState": "SOURCE_POLICY_ONLY_UNASSESSED",
            "routeSHA256": approved.route_pin[1],
            "actualRouteFees": "UNASSESSED",
            "actualStoreAcceptance": "UNASSESSED",
            "actualRemovalRecovery": "UNASSESSED",
            "actualRetailCustomerTerms": "UNASSESSED",
            "submissionAuthorized": False,
        }
    except (Hold, provenance.Hold) as err:
        return outcome("HOLD", str(err))
    except (TypeError, ValueError, KeyError, OverflowError, UnicodeError, RecursionError):
        return outcome("HOLD", "FIXED_REFUSAL")


def evaluate(map_raw, approved, relation_raw, census_raw):
    """External exact native source receipt remains mandatory; no source execution."""
    try:
        need(type(approved) is RetailMapApproval, "MAP_APPROVAL")
        a = approved.source
        width = provenance._admission(a)
        relation = provenance.decoded(relation_raw, a.relation_pin)
        provenance._relation(a, relation)
        census = provenance.decoded(census_raw, a.census_pin)
        rows = provenance._census(a, relation, census, width)
        doc = provenance.decoded(map_raw, approved.map_pin, MAX_MAP)
        counts = validate_map(doc, a.repository, a.head, a.tree, rows, approved.exact_roster)
        return (
            outcome("SOURCE_MAP_COHERENT", "SOURCE_ONLY_UNASSESSED")
            | counts
            | {
                "kind": a.kind,
                "repository": a.repository,
                "head": a.head,
                "tree": a.tree,
                "censusSHA256": census["censusSHA256"],
                "mapSHA256": approved.map_pin[1],
            }
        )
    except (Hold, provenance.Hold) as err:
        return outcome("HOLD", str(err))
    except (TypeError, ValueError, KeyError, OverflowError, UnicodeError, RecursionError):
        return outcome("HOLD", "FIXED_REFUSAL")
