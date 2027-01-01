"""Toy qualification for coverage.py's all-file, branch, explicit child-process and zero coverage.

No intentional network, package install, repository module, or supplier startup .pth.
The outer environment and verified tool are trusted; this is not a network sandbox. The
outer authorized actor must already have verified exact tool signature and bytes.
This is not a real project-coverage result.
"""

from __future__ import annotations

import hashlib
import os
import runpy
import subprocess
import sys
from pathlib import Path

from flitz_python_coverage_observe import observe_complete, physical_line_count
from flitz_python_coverage_projection import canonical_wire, need, project

SOURCES = {
    "branch.py": b"def select(x):\n    if x:\n        return 10\n    return 20\n\nassert select(True) == 10\n",
    "never.py": b"def never_called():\n    return 42\n",
    "worker.py": b"def child(x):\n    if x:\n        return 3\n    return 4\n\nassert child(False) == 4\n",
}


def main() -> int:
    need(len(sys.argv) == 3, "arguments")
    tool = Path(sys.argv[1]).resolve(strict=True)
    root = Path(sys.argv[2]).resolve(strict=True)
    data = root / ".coverage"
    need(root.is_dir() and not any(root.iterdir()), "fresh-private-root")
    need(
        tool.is_file()
        and tool.stat().st_size == 222806
        and hashlib.sha256(tool.read_bytes()).hexdigest()
        == "486a562b751ef2c6126841d18bfdea0b74ad499ddebf2ed9b0ed229102f85610",
        "wheel-pin",
    )
    # Explicit zip import, never site.addsitedir or installing the wheel .pth.
    sys.path.insert(0, str(tool))
    import coverage

    need(coverage.__version__ == "7.18.1" and str(coverage.__file__).startswith(str(tool) + os.sep), "tool-version")
    files = []
    for name, raw in sorted(SOURCES.items()):
        p = root / name
        with p.open("xb") as stream:
            stream.write(raw)
        files.append(
            {
                "path": name,
                "sha256": hashlib.sha256(raw).hexdigest(),
                "physical_lines": physical_line_count(raw),
                "reviewed_exclusions": [],
            }
        )
    inv = canonical_wire(
        {
            "schema": "flitz-python-source-universe-v1",
            "repo": "FlitzFS",
            "head": "a" * 40,
            "run": 1,
            "attempt": 1,
            "job": "python-neutral",
            "files": files,
        }
    )
    cov = coverage.Coverage(data_file=str(data), config_file=False, branch=True, timid=True, source_dirs=[str(root)])
    cov.clear_exclude()
    cov.clear_exclude("partial")
    cov.start()
    try:
        runpy.run_path(str(root / "branch.py"), run_name="__main__")
    finally:
        cov.stop()
        cov.save()
    obs = observe_complete(cov, root, inv, sorted(SOURCES))
    lcov, receipt = project(inv, obs)
    need(receipt["files"]["never.py"]["unexecuted"] and receipt["files"]["worker.py"]["unexecuted"], "zero-files")
    need(
        receipt["files"]["branch.py"]["hits"] == 4
        and receipt["files"]["branch.py"]["branch_hit"] == 1
        and receipt["files"]["branch.py"]["branch_total"] == 2,
        "branch-control",
    )
    need(b"SF:never.py\nDA:1,0\nDA:2,0\nLF:2\nLH:0\n" in lcov, "zero-wire")
    # Explicit child launcher rather than an implicit site-packages .pth. It
    # uses the same admitted interpreter/wheel and the fixed toy worker only.
    child_code = (
        "import sys,runpy,hashlib,os;from pathlib import Path;"
        "tool=Path(sys.argv[1]);root=Path(sys.argv[2]);sys.path.insert(0,str(tool));"
        "assert hashlib.sha256(tool.read_bytes()).hexdigest()=="
        "'486a562b751ef2c6126841d18bfdea0b74ad499ddebf2ed9b0ed229102f85610';"
        "import coverage;assert coverage.__version__=='7.18.1' and str(coverage.__file__).startswith(str(tool)+os.sep);"
        "cov=coverage.Coverage(data_file=str(root/'.coverage.child'),config_file=False,"
        "branch=True,timid=True,source_dirs=[str(root)]);cov.clear_exclude();cov.clear_exclude('partial');cov.start();"
        "runpy.run_path(str(root/'worker.py'),run_name='__main__');cov.stop();cov.save()"
    )
    child_out = root / "child.stdout"
    child_err = root / "child.stderr"
    # The child inherits the owned process group and limits of its outer actor.
    # No captured pipe growth and no detached session. On a timeout retire only
    # the exact child known to this process; the outer group must also close.
    with child_out.open("x+b") as stdout, child_err.open("x+b") as stderr:
        captures = [(child_out, stdout), (child_err, stderr)]
        marks = [(os.fstat(stream.fileno()).st_dev, os.fstat(stream.fileno()).st_ino) for _, stream in captures]
        child = subprocess.Popen(
            [sys.executable, "-I", "-S", "-B", "-c", child_code, str(tool), str(root)],
            cwd=root,
            env={"PATH": "/usr/bin:/bin", "HOME": str(root), "LANG": "C", "LC_ALL": "C"},
            stdin=subprocess.DEVNULL,
            stdout=stdout,
            stderr=stderr,
        )
        try:
            rc = child.wait(timeout=30)
        except subprocess.TimeoutExpired:
            child.kill()
            child.wait(timeout=5)
            raise
        need(rc == 0, "child-terminal")
        for (path, stream), mark in zip(captures, marks, strict=True):
            first = os.fstat(stream.fileno())
            named = path.lstat()
            need(
                (first.st_dev, first.st_ino) == mark == (named.st_dev, named.st_ino)
                and first.st_size == named.st_size == 0,
                "child-capture",
            )
            stream.seek(0)
            need(stream.read(1) == b"", "child-capture")
            stream.seek(0)
            need(stream.read(1) == b"", "child-capture")
            final = os.fstat(stream.fileno())
            final_name = path.lstat()
            need(
                (final.st_dev, final.st_ino, final.st_mode, final.st_nlink, final.st_size)
                == (first.st_dev, first.st_ino, first.st_mode, first.st_nlink, first.st_size)
                == (final_name.st_dev, final_name.st_ino, final_name.st_mode, final_name.st_nlink, final_name.st_size),
                "child-capture-close",
            )
    child_data = root / ".coverage.child"
    need(
        child_data.is_file() and not child_data.is_symlink() and 0 < child_data.stat().st_size <= 1024 * 1024,
        "child-data",
    )
    second = coverage.Coverage(
        data_file=str(child_data), config_file=False, branch=True, timid=True, source_dirs=[str(root)]
    )
    second.clear_exclude()
    second.clear_exclude("partial")
    second.load()
    _, receipt2 = project(inv, observe_complete(second, root, inv, sorted(SOURCES)))
    need(
        receipt2["files"]["branch.py"]["unexecuted"]
        and receipt2["files"]["worker.py"]["branch_hit"] == 1
        and receipt2["files"]["never.py"]["unexecuted"],
        "separate-child",
    )
    combined = coverage.Coverage(
        data_file=str(root / ".coverage.combined"), config_file=False, branch=True, timid=True, source_dirs=[str(root)]
    )
    combined.clear_exclude()
    combined.clear_exclude("partial")
    combined.combine(data_paths=[str(data), str(child_data)], strict=True, keep=True)
    combined.save()
    _, receipt3 = project(inv, observe_complete(combined, root, inv, sorted(SOURCES)))
    need(
        data.is_file()
        and child_data.is_file()
        and receipt3["files"]["never.py"]["unexecuted"]
        and receipt3["files"]["branch.py"]["hits"] == 4
        and receipt3["files"]["worker.py"]["hits"] == 4
        and receipt3["python_branches_hit"] == 2,
        "combine-exact",
    )
    print(
        "PYTHON_COVERAGE_WHOLE_NEUTRAL PASS files=3 first_zero=2 child_zero=2 "
        "combined_zero=1 branch_exact=YES provider=NO"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
