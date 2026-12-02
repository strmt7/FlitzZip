"""Validate and normalize measured Cobertura paths without changing line-hit evidence."""

from __future__ import annotations

import re
import xml.etree.ElementTree as ET
from pathlib import Path

MAX_REPORT_BYTES = 32 * 1024 * 1024


# Purpose: Read the collector's bounded UTF-8 XML without accepting entity declarations or alternate encodings.
# Inputs: Owned report path. Outputs: Parsed tree; oversized, encoded or entity-bearing documents fail closed.
def read_report(source: Path) -> ET.Element:
    with source.open("rb") as stream:
        return parse_report(stream.read(MAX_REPORT_BYTES + 1))


def parse_report(raw: bytes) -> ET.Element:
    """Read bounded XML from either a local collector or its retained artifact."""
    if len(raw) > MAX_REPORT_BYTES:
        raise ValueError("Coverage XML exceeds the report contract")
    text = raw.decode("utf-8-sig")
    if "\x00" in text or "<!ENTITY" in text.upper():
        raise ValueError("Coverage XML must be UTF-8 without entity declarations")
    return ET.fromstring(text)


# Purpose: Locate a reported source using Cobertura's sources roots and reject foreign or ambiguous files.
# Inputs: Class filename, declared roots and checkout. Outputs: Existing first-party repository-relative source path.
def source_path(filename: str, sources: list[str], root: Path) -> str:
    root = root.resolve(strict=True)
    name = Path(filename.replace("\\", "/"))
    # OpenCppCoverage exports a bare drive (for example D:) as a source root.
    # Cobertura joins that root to its relative filenames; Windows Path("D:")
    # instead means the drive's current directory. Make the document root explicit.
    roots = [base + "/" if re.fullmatch(r"[A-Za-z]:", base) else base for base in sources]
    candidates = [name] if name.is_absolute() else [Path(base.replace("\\", "/")) / name for base in roots]
    resolved = set()
    for candidate in candidates:
        if not candidate.is_absolute():
            candidate = root / candidate
        candidate = candidate.resolve()
        if candidate.is_relative_to(root / "src") and candidate.is_file():
            resolved.add(candidate.relative_to(root).as_posix())
    if len(resolved) != 1:
        raise ValueError("Coverage source is foreign, missing or ambiguous")
    return resolved.pop()


# Purpose: Normalize portable report paths while preserving every measured class, line and hit.
# Inputs: Collector XML, output path and checkout. Outputs: Cobertura and independently counted unique line coverage.
def normalize_report(source: Path, destination: Path, root: Path) -> dict:
    report = read_report(source)
    if report.tag != "coverage":
        raise ValueError("Expected a Cobertura coverage report")
    sources = [item.text for item in report.findall("./sources/source") if item.text] or [str(root)]
    measured: dict[tuple[str, int], bool] = {}
    source_lines: dict[str, int] = {}
    classes = report.findall("./packages/package/classes/class")
    if not classes:
        raise ValueError("Coverage contains no measured native classes")
    for item in classes:
        relative = source_path(item.attrib.get("filename", ""), sources, root)
        if relative not in source_lines:
            with (root / relative).open("rb") as stream:
                source_lines[relative] = sum(1 for _ in stream)
        item.set("filename", relative)
        lines = item.findall("./lines/line")
        if not lines:
            raise ValueError("Coverage class contains no executable line evidence")
        for line in lines:
            number, hits = line.attrib.get("number", ""), line.attrib.get("hits", "")
            if not re.fullmatch(r"[1-9][0-9]*", number) or not re.fullmatch(r"[0-9]+", hits):
                raise ValueError("Coverage line numbers and hits must be nonnegative integers")
            if int(number) > source_lines[relative]:
                raise ValueError("Coverage line exceeds its current source file")
            identity = (relative, int(number))
            measured[identity] = measured.get(identity, False) or int(hits) > 0
    covered = sum(measured.values())
    if not covered:
        raise ValueError("Coverage recorded no executed source lines")
    roots = report.find("sources")
    if roots is None:
        roots = ET.SubElement(report, "sources")
    roots.clear()
    ET.SubElement(roots, "source").text = "."
    ET.ElementTree(report).write(destination, encoding="utf-8", xml_declaration=True)
    uncovered: dict[str, list[int]] = {}
    for (path, line), hit in sorted(measured.items()):
        if not hit:
            uncovered.setdefault(path, []).append(line)
    return {
        "files": sorted({path for path, _ in measured}),
        "lines_valid": len(measured),
        "lines_covered": covered,
        "uncovered_lines": uncovered,
    }
