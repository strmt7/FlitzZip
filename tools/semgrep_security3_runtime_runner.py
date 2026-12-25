"""Run the original ten runtime contracts only in the gated private venv."""

import os
import sys
import unittest
from pathlib import Path

STOCK = Path("/opt/hostedtoolcache/Python/3.14.11/x64")
NAMES = (
    "McpSessionTests.test_session_capacity_cleanup_and_reuse",
    "SemgrepRuntimeTests.test_distribution_identity",
    "SemgrepRuntimeTests.test_installed_metadata_edges_extras_and_markers_are_observed",
    "SemgrepRuntimeTests.test_jwt_controls",
    "SemgrepRuntimeTests.test_preverification_parser_failure",
    "SemgrepRuntimeTests.test_scanner_controls",
    "SemgrepRuntimeTests.test_scanner_versions_match_the_admitted_distribution",
    "SemgrepRuntimeTests.test_semgrep_mcp_consumer",
    "SemgrepRuntimeTests.test_semgrep_telemetry_exports_through_fixed_cohort",
    "SemgrepRuntimeTests.test_tracestate_rejects_hostile_headers_with_bounded_work",
)


def need(ok):
    if not ok:
        raise ValueError("fixed native runtime test admission")


def cases(suite):
    if isinstance(suite, unittest.TestSuite):
        for item in suite:
            yield from cases(item)
    else:
        yield suite


def main():
    need(
        len(sys.argv) == 1
        and sys.flags.isolated
        and sys.flags.no_site
        and sys.flags.dont_write_bytecode
        and not sys.flags.optimize
        and sys.version_info[:3] == (3, 14, 11)
        and Path(sys.base_prefix) == STOCK
        and sys.implementation.name == "cpython"
    )
    root = Path(__file__).resolve(strict=True).parents[1]
    venv = Path(sys.executable).parent.parent
    site = venv / "lib/python3.14/site-packages"
    need(
        root.name == "runtime"
        and root.parent.name.startswith("flitz-semgrep-security3-source-")
        and root.resolve(strict=True) == root
        and site.resolve(strict=True) == site
        and Path(sys.prefix) == venv
        and venv.parent.name.startswith("flitz-semgrep-security3-qualification-")
        and os.environ.get("HOME") == str(venv.parent / "home")
        and os.environ.get("TMPDIR") == str(venv.parent / "tmp")
        and os.environ.get("PYTHONDONTWRITEBYTECODE") == os.environ.get("PYTHONNOUSERSITE") == "1"
        and os.environ.get("LD_LIBRARY_PATH") == str(STOCK / "lib")
        and "PYTHONPATH" not in os.environ
        and "SEMGREP_APP_TOKEN" not in os.environ
    )
    sys.path[:0] = [str(root), str(site)]
    suite = unittest.defaultTestLoader.discover(
        str(root / "tools"), pattern="test_semgrep_runtime.py", top_level_dir=str(root)
    )
    prefix = "tools.test_semgrep_runtime."
    need(tuple(test.id().removeprefix(prefix) for test in cases(suite)) == NAMES)
    result = unittest.TextTestRunner(stream=sys.stdout, verbosity=2).run(suite)
    need(
        result.testsRun == len(NAMES)
        and result.wasSuccessful()
        and not result.skipped
        and not result.expectedFailures
        and not result.unexpectedSuccesses
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
