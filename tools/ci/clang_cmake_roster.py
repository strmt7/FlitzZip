"""First-party inert CMake FileAPI -> selected analyzer roster join.
Only a fresh ordinary Linux Unix Makefiles Release CPU configuration.
Input JSON and exact actor/source profile are already read by a separate holder.
No OS access, process, scanner, remote operation, or complete repository claim.
"""

import re
from pathlib import PurePosixPath

CAP = 4096
MAX = 16 * 1024 * 1024
TYPES = {
    "EXECUTABLE",
    "STATIC_LIBRARY",
    "SHARED_LIBRARY",
    "MODULE_LIBRARY",
    "OBJECT_LIBRARY",
    "INTERFACE_LIBRARY",
    "UTILITY",
}
LANG = {"C": "c", "CXX": "cxx"}


def need(ok, reason):
    if not ok:
        raise ValueError(reason)


def items(value, cap=CAP):
    need(type(value) is list and len(value) <= cap, "array extent")
    return value


def clean_name(value, pattern):
    need(type(value) is str and re.fullmatch(pattern, value) is not None, "name")
    return value


def subpath(value, root, guard):
    if value == ".":
        return root
    need(type(value) is str and value and not value.startswith("/"), "relative CMake role")
    return guard.resolve(value, root)


def entry_path(value, root, guard):
    need(type(value) is str and value and value != ".", "CMake path")
    return guard.absolute(value) if value.startswith("/") else guard.resolve(value, root)


def read_json(raw, guard):
    need(type(raw) is bytes and 0 < len(raw) <= MAX, "exact JSON extent")
    return guard.decode(raw)


def version(obj, kind, major):
    need(
        type(obj) is dict
        and obj.get("kind") == kind
        and type(obj.get("version")) is dict
        and type(obj["version"].get("major")) is int
        and obj["version"]["major"] == major
        and type(obj["version"].get("minor")) is int
        and obj["version"]["minor"] >= 0,
        "FileAPI schema",
    )


def join(codemodel_raw, targets_raw, toolchains_raw, commands_raw, profile, guard):
    """Independently join codemodel's compileGroup/source roster to every DB output.
    codemodel does not contain object file paths. Derive ownership from actual
    selected target build directory + explicit CMakeFiles/<target>.dir object
    prefix and exact compile working directory. CMake 4.5.2 Unix Makefiles
    exports the database output relative to the top build directory, while the
    command's -o operand is relative to that target's working directory.
    """
    need(
        type(profile) is dict
        and set(profile)
        == {"source_root", "build_root", "report_root", "compiler", "include_roots", "generator", "configuration"}
        and profile["generator"] == "Unix Makefiles"
        and profile["configuration"] == "Release",
        "configuration profile",
    )
    need(type(profile["compiler"]) is dict and set(profile["compiler"]) == {"c", "cxx"}, "compiler profile")
    src = guard.absolute(profile["source_root"])
    build = guard.absolute(profile["build_root"])
    cm = read_json(codemodel_raw, guard)
    tc = read_json(toolchains_raw, guard)
    version(cm, "codemodel", 2)
    version(tc, "toolchains", 1)
    need(cm.get("paths") == {"build": build, "source": src}, "codemodel roots")
    confs = items(cm.get("configurations"), 8)
    need(len(confs) == 1 and type(confs[0]) is dict and confs[0].get("name") == "Release", "one actual configuration")
    conf = confs[0]
    compilers = {}
    for t in items(tc.get("toolchains"), 8):
        need(
            type(t) is dict
            and type(t.get("language")) is str
            and t["language"] in LANG
            and type(t.get("compiler")) is dict,
            "compiler language",
        )
        lang = LANG[t["language"]]
        c = t["compiler"]
        need(
            lang not in compilers
            and c.get("id") == "Clang"
            and c.get("version") == "23.1.8"
            and type(c.get("path")) is str
            and guard.absolute(c["path"]) == profile["compiler"].get(lang),
            "exact staged compiler",
        )
        compilers[lang] = c["path"]
    need(compilers == profile["compiler"] and set(compilers) == {"c", "cxx"}, "closed compiler roster")
    descriptors = items(conf.get("targets"))
    need(type(targets_raw) is dict and 0 < len(descriptors) == len(targets_raw) <= CAP, "complete target reply roster")
    keyset = set()
    names = set()
    ids = set()
    roster = {}
    for descriptor in descriptors:
        need(type(descriptor) is dict, "target descriptor")
        name = clean_name(descriptor.get("name"), r"[A-Za-z0-9_.+-]{1,128}")
        key = clean_name(descriptor.get("jsonFile"), r"target-[A-Za-z0-9_.+-]{1,240}\.json")
        tid = clean_name(descriptor.get("id"), r"[A-Za-z0-9_.+@:-]{1,256}")
        need(key not in keyset and name not in names and tid not in ids and key in targets_raw, "unique target")
        keyset.add(key)
        names.add(name)
        ids.add(tid)
        target = read_json(targets_raw[key], guard)
        need(
            type(target) is dict
            and (target.get("name"), target.get("id")) == (name, tid)
            and type(target.get("type")) is str
            and target["type"] in TYPES,
            "target identity",
        )
        paths = target.get("paths")
        need(type(paths) is dict and set(paths) == {"source", "build"}, "target path roles")
        pbuild = subpath(paths["build"], build, guard)
        psrc = subpath(paths["source"], src, guard)
        need(guard.within(pbuild, build) and guard.within(psrc, src), "target root")
        sources = items(target.get("sources", []))
        groups = items(target.get("compileGroups", []))
        expected_indexes = {}
        for gi, g in enumerate(groups):
            need(
                type(g) is dict and type(g.get("language")) is str and g["language"] in LANG,
                "unsupported compile language",
            )
            indices = items(g.get("sourceIndexes"))
            need(indices, "empty compile group")
            for si in indices:
                need(type(si) is int and 0 <= si < len(sources) and si not in expected_indexes, "compile source index")
                expected_indexes[si] = (gi, LANG[g["language"]])
        for si, source in enumerate(sources):
            need(type(source) is dict and type(source.get("path")) is str, "source role")
            if si not in expected_indexes:
                need("compileGroupIndex" not in source, "unmatched compile group")
                continue  # Header/resource-only target member, not a configured TU.
            gi, lang = expected_indexes[si]
            need(
                type(source.get("compileGroupIndex")) is int
                and source["compileGroupIndex"] == gi
                and type(source.get("isGenerated", False)) is bool,
                "matched source group",
            )
            filename = entry_path(source["path"], src, guard)
            generated = {
                build + "/lzma-sdk-26.06-encoder/C/" + leaf
                for leaf in ("Lzma2Enc.c", "LzmaEnc.c", "LzFind.c", "LzFindOpt.c", "Ppmd7Enc-flitz-r1.c")
            }
            if guard.within(filename, build):
                need(
                    name == "flitzzip_native_sdk_encoders" and filename in generated,
                    "exact ZIP separately admitted generated encoder source",
                )
            else:
                need(
                    guard.within(filename, src) and not source.get("isGenerated", False), "compiled checked-out source"
                )
            ext = PurePosixPath(filename).suffix
            need((lang == "c" and ext == ".c") or (lang == "cxx" and ext in (".cc", ".cpp", ".cxx")), "source language")
            role = (name, filename)
            need(role not in roster, "duplicate target/source role")
            roster[role] = (lang, pbuild, pbuild + "/CMakeFiles/" + name + ".dir/")
    need(keyset == set(targets_raw) and 0 < len(roster) <= CAP, "complete target/source census")
    rows = read_json(commands_raw, guard)
    need(type(rows) is list and len(rows) == len(roster), "compile row census")
    output_seen = set()
    selected = {}
    for row in rows:
        guard.arguments(row)
        directory = guard.absolute(row["directory"])
        source = guard.resolve(row["file"], directory)
        need(
            guard.within(directory, build) and type(row.get("output")) is str and not row["output"].startswith("/"),
            "actual output field",
        )
        output = guard.resolve(row["output"], build)
        need(
            output not in output_seen and output.endswith("/" + PurePosixPath(source).name + ".o"),
            "unique object identity",
        )
        output_seen.add(output)
        found = [
            (role, lang)
            for role, (lang, target_directory, prefix) in roster.items()
            if role[1] == source and directory == target_directory and output.startswith(prefix)
        ]
        need(len(found) == 1 and found[0][0] not in selected, "object target ownership")
        role, lang = found[0]
        selected[role] = {"source": source, "output": output, "language": lang, "target": role[0]}
    need(set(selected) == set(roster), "no missing CMake compiled role")
    subject = {
        name: profile[name] for name in ("source_root", "build_root", "report_root", "compiler", "include_roots")
    }
    subject["expected"] = [selected[key] for key in sorted(selected)]
    admitted = guard.admit(commands_raw, subject, cmake_makefile_output=True)
    need(admitted["selected_units"] == len(roster), "argv closure")
    return {
        "selected_targets": len({k[0] for k in roster}),
        "selected_units": len(roster),
        "all_configured_targets": len(descriptors),
        "subject": subject,
        "admission": admitted,
        "state": "SELECTED_CMAKE_CONFIGURATION_CONSISTENCY_ONLY",
        "complete_repository_coverage": "UNASSESSED",
    }
