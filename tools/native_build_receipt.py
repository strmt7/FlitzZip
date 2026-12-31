"""Successful native invocation receipts; local consistency evidence, not authenticated attestation."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import sys
import tempfile
import uuid
from pathlib import Path, PurePosixPath

try:
    from tools.native_build_provenance import (
        INPUT_FILES,
        INPUT_ROOTS,
        ROOT,
        canonical,
        capture_inputs,
        file_digest,
        input_path,
    )
except ModuleNotFoundError:
    from native_build_provenance import (
        INPUT_FILES,
        INPUT_ROOTS,
        ROOT,
        canonical,
        capture_inputs,
        file_digest,
        input_path,
    )

MAX_METADATA = 5 * 1024**2
CONFIGURATIONS = ("Debug", "Release", "RelWithDebInfo")
RECEIPT = "native-build-receipt.json"
TRANSACTION = "native-build-transaction.json"
LOCK = "native-build.lock"
RECEIPT_SCHEMA_VERSION = 2
RECEIPT_KIND = "successful-native-invocation-v2"
SHA256 = r"[0-9a-f]{64}"
RECIPE_KEYS = (
    "CMAKE_GENERATOR",
    "CMAKE_GENERATOR_PLATFORM",
    "FLITZZIP_ENABLE_HIP",
    "FLITZZIP_HIP_ARCH",
    "FLITZZIP_VCVARS_VERSION",
    "FLITZZIP_PACKAGE_VERSION",
    "FLITZZIP_MSI_INSTALL_SCOPE",
    "FLITZZIP_BUILD_GUI",
    "FLITZZIP_BUILD_TESTS",
)


# Purpose: Validate portable digest maps without consulting a filesystem or accepting private/unsafe names.
# Inputs: Untrusted mapping, maximum count and optional required prefix. Outputs: Valid map or exception.
def validate_hash_map(value: object, maximum: int, prefix: str = "") -> dict:
    if not isinstance(value, dict) or not value or len(value) > maximum:
        raise ValueError("invalid native receipt hash inventory")
    for name, digest in value.items():
        if (
            not isinstance(name, str)
            or not name
            or name == "."
            or PurePosixPath(name).is_absolute()
            or PurePosixPath(name).as_posix() != name
            or "\\" in name
            or ":" in name
            or any(part in (".", "..", ".git") for part in PurePosixPath(name).parts)
            or prefix
            and not name.startswith(prefix)
            or not isinstance(digest, str)
            or not re.fullmatch(SHA256, digest)
        ):
            raise ValueError("native receipt contains an unsafe filename or digest")
    return value


# Purpose: Identify the exact product schema used by an immutable exported receipt.
# Inputs: Receipt and explicit historical-reading permission. Outputs: Current name or the known predecessor name.
def receipt_product_name(value: dict, *, allow_historical: bool = False) -> str:
    recipe = value.get("recipe") if isinstance(value, dict) else None
    if allow_historical and isinstance(recipe, dict) and "SUPERZIP_ENABLE_HIP" in recipe:
        return "SuperZip"
    return "FlitzZip"


# Purpose: Validate complete native build identities without modifying historical evidence.
# Inputs: Untrusted receipt and explicit permission for historical exported schemas.
# Outputs: Original canonical receipt digest; live build admission accepts only the current product schema.
def validate_receipt(value: dict, *, allow_historical_toolchain: bool = False) -> str:
    keys = {
        "schema_version",
        "kind",
        "transaction_id",
        "status",
        "inputs",
        "recipe",
        "toolchain",
        "clean_first",
        "outputs_sha256",
    }
    if isinstance(value, dict) and value.get("schema_version") == 2:
        keys.add("executable_targets")
    if not isinstance(value, dict) or set(value) != keys or type(value["schema_version"]) is not int:
        raise ValueError("invalid native receipt schema")
    if (
        value["schema_version"] not in (1, 2)
        or value["kind"] != f"successful-native-invocation-v{value['schema_version']}"
        or value["status"] != "successful"
    ):
        raise ValueError("unsupported native invocation receipt")
    if not isinstance(value["transaction_id"], str) or not re.fullmatch(r"[0-9a-f]{32}", value["transaction_id"]):
        raise ValueError("invalid native transaction identity")
    if type(value["clean_first"]) is not bool:
        raise ValueError("invalid native clean-first evidence")
    inputs = value["inputs"]
    if not isinstance(inputs, dict) or set(inputs) != {"schema_version", "projection", "files", "inputs_sha256"}:
        raise ValueError("invalid native input manifest schema")
    if (
        type(inputs["schema_version"]) is not int
        or inputs["schema_version"] != 1
        or inputs["projection"] != "native-invocation-inputs-v1"
    ):
        raise ValueError("unsupported native input manifest")
    files = validate_hash_map(inputs["files"], 20000)
    product = receipt_product_name(value, allow_historical=allow_historical_toolchain)
    current_names = [name.replace(product, "FlitzZip").replace(product.lower(), "flitzzip") for name in files]
    if any(
        name not in INPUT_FILES and not any(name.startswith(prefix + "/") for prefix in INPUT_ROOTS)
        for name in current_names
    ):
        raise ValueError("native input manifest exceeds its declared projection")
    if "CMakeLists.txt" not in files or hashlib.sha256(canonical(files)).hexdigest() != inputs["inputs_sha256"]:
        raise ValueError("native input manifest digest is inconsistent")
    if not isinstance(value["recipe"], dict) or any(not isinstance(key, str) for key in value["recipe"]):
        raise ValueError("invalid native configured recipe schema")
    recipe = {key.replace(product.upper(), "FLITZZIP"): item for key, item in value["recipe"].items()}
    if len(recipe) != len(value["recipe"]):
        raise ValueError("ambiguous native configured recipe schema")
    if not isinstance(recipe, dict) or set(recipe) != {*RECIPE_KEYS, "configuration", "configured_flags_sha256"}:
        raise ValueError("invalid native configured recipe schema")
    if any(not isinstance(item, str) or "/" in item or "\\" in item for item in recipe.values()):
        raise ValueError("native recipe contains invalid or private metadata")
    if (
        recipe["configuration"] not in CONFIGURATIONS
        or recipe["FLITZZIP_ENABLE_HIP"] not in ("ON", "OFF")
        or recipe["CMAKE_GENERATOR"] not in ("Visual Studio 17 2022", "Visual Studio 18 2026")
        or recipe["CMAKE_GENERATOR_PLATFORM"] != "x64"
        or recipe["FLITZZIP_BUILD_GUI"] != "ON"
        or recipe["FLITZZIP_BUILD_TESTS"] != "ON"
        or not re.fullmatch(r"gfx[0-9a-f]+(?:,gfx[0-9a-f]+)*", recipe["FLITZZIP_HIP_ARCH"])
        or not re.fullmatch(SHA256, recipe["configured_flags_sha256"])
    ):
        raise ValueError("invalid native recipe scope")
    validate_toolchain_schema(
        value["toolchain"], recipe["FLITZZIP_ENABLE_HIP"] == "ON", allow_historical=allow_historical_toolchain
    )
    outputs = validate_hash_map(value["outputs_sha256"], 256, "build/")
    manifest = f"build/{recipe['configuration']}/{product.lower()}-runtime-dependencies.json"
    historical_manifest = f"build/{product.lower()}-runtime-dependencies.json"
    if allow_historical_toolchain and historical_manifest in outputs:
        manifest = historical_manifest
    required = {
        f"build/{recipe['configuration']}/{product.lower()}_cli.exe",
        f"build/{recipe['configuration']}/{product}.exe",
        manifest,
    }
    if value["schema_version"] == 2:
        targets = validate_executable_targets(value["executable_targets"], recipe["configuration"])
        required.update(targets.values())
        required.add(f"build/{recipe['configuration']}/flitzzip-native-executables.json")
    if not required <= outputs.keys():
        raise ValueError("native receipt lacks required outputs")
    prefix = f"build/{recipe['configuration']}/"
    if any(
        name not in required and not re.fullmatch(re.escape(prefix) + r"[A-Za-z0-9_.-]+\.dll", name) for name in outputs
    ):
        raise ValueError("native receipt output exceeds the app-local artifact scope")
    return hashlib.sha256(canonical(value)).hexdigest()


# Bind named default-built targets, including future native tests, to portable
# configuration-specific executable paths. Distinct targets cannot alias a file.
def validate_executable_targets(value: object, configuration: str) -> dict:
    if not isinstance(value, dict) or not value or len(value) > 256:
        raise ValueError("invalid native executable target inventory")
    if any(not isinstance(path, str) for path in value.values()):
        raise ValueError("invalid native executable path")
    validate_hash_map({path: "0" * 64 for path in value.values()}, 256, "build/")
    paths = set()
    for target, path in value.items():
        if not isinstance(target, str) or not re.fullmatch(r"[A-Za-z0-9_.+-]{1,128}", target):
            raise ValueError("invalid native executable target name")
        if configuration not in PurePosixPath(path).parts[1:-1] or not path.endswith(".exe"):
            raise ValueError("native executable is outside its configuration")
        if path.casefold() in paths:
            raise ValueError("native executable targets alias the same artifact")
        paths.add(path.casefold())
    expected = {
        "FlitzZip": f"build/{configuration}/FlitzZip.exe",
        "flitzzip_cli": f"build/{configuration}/flitzzip_cli.exe",
    }
    if any(value.get(target) != path for target, path in expected.items()) or "flitzzip_tests" not in value:
        raise ValueError("native executable inventory lacks required product/test targets")
    return value


# Purpose: Reject unsupported or path-bearing observed toolchain fields in portable receipts.
# Inputs: Untrusted toolchain, required HIP flag and explicit historical-only mode.
# Outputs: Validates an exact current or admitted historical schema; rejects unknown fields and scopes.
def validate_toolchain_schema(value: object, hip: bool, *, allow_historical: bool = False) -> None:
    historical = (
        allow_historical
        and isinstance(value, dict)
        and value.get("scope") == "cmake-msvc-probe-and-critical-compiler-files-v1"
    )
    keys = {
        "scope",
        "cmake_version",
        "cmake_sha256",
        "cmake_abi_header_sha256",
        "host_compiler_id",
        "host_compiler_version",
        "host_compiler_files_sha256",
    }
    if hip:
        keys.add("hip_sdk")
    if historical:
        keys.remove("cmake_abi_header_sha256")
    if not isinstance(value, dict) or set(value) != keys:
        raise ValueError("invalid native toolchain schema")
    if (
        value["scope"]
        != (
            "cmake-msvc-probe-and-critical-compiler-files-v1"
            if historical
            else "cmake-msvc-abi-probe-and-critical-compiler-files-v2"
        )
        or value["host_compiler_id"] != "MSVC"
        or not isinstance(value["cmake_version"], str)
        or not re.fullmatch(r"\d+\.\d+\.\d+", value["cmake_version"])
        or not isinstance(value["host_compiler_version"], str)
        or not re.fullmatch(r"[0-9.]+", value["host_compiler_version"])
        or not isinstance(value["cmake_sha256"], str)
        or not re.fullmatch(SHA256, value["cmake_sha256"])
        or (
            not historical
            and (
                not isinstance(value["cmake_abi_header_sha256"], str)
                or not re.fullmatch(SHA256, value["cmake_abi_header_sha256"])
            )
        )
        or set(validate_hash_map(value["host_compiler_files_sha256"], 3)) != {"cl.exe", "c1xx.dll", "c2.dll"}
    ):
        raise ValueError("invalid observed native compiler scope")
    if hip:
        sdk = value["hip_sdk"]
        if not isinstance(sdk, dict) or set(sdk) != {"scope", "lock_sha256", "critical_files_sha256"}:
            raise ValueError("invalid HIP SDK scope")
        if (
            sdk["scope"] != "lock-plus-hipcc-clang-import-version-and-device-bitcode-v1"
            or not isinstance(sdk["lock_sha256"], str)
            or not re.fullmatch(SHA256, sdk["lock_sha256"])
        ):
            raise ValueError("invalid HIP SDK lock identity")
        required = {
            "bin/hipcc.exe",
            "lib/llvm/bin/clang.exe",
            "lib/amdhip64.lib",
            "include/hip/hip_version.h",
            "lib/llvm/amdgcn/bitcode/ocml.bc",
        }
        if not required <= validate_hash_map(sdk["critical_files_sha256"], 1000).keys():
            raise ValueError("native HIP receipt lacks critical SDK files")


# Purpose: Read bounded regular JSON without accepting duplicate properties or nonfinite numbers.
# Inputs: Trusted checkout root and relative metadata filename. Outputs: Dictionary or fail-closed exception.
def read_metadata(root: Path, name: str) -> dict:
    value, _ = _read_metadata_bytes(root, name)
    return value


# Return precisely the bytes parsed, without reserializing or accepting a different read as the same manifest.
def _read_metadata_bytes(root: Path, name: str) -> tuple[dict, bytes]:
    path = input_path(root, name)
    size = path.stat().st_size
    if size > MAX_METADATA:
        raise ValueError("native build metadata exceeds its bound")
    with path.open("rb") as stream:
        raw = stream.read(size + 1)
    if len(raw) != size:
        raise ValueError("native build metadata changed during read")

    # Purpose: Reject duplicate JSON fields. Inputs: Parsed pairs. Outputs: Unique dictionary or error.
    def unique(pairs: list) -> dict:
        result = {}
        for key, value in pairs:
            if key in result:
                raise ValueError("duplicate native build metadata property")
            result[key] = value
        return result

    value = json.loads(raw, object_pairs_hook=unique)
    if not isinstance(value, dict):
        raise ValueError("native build metadata must be an object")
    canonical(value)
    return value, raw


# Purpose: Atomically publish owned metadata while rejecting linked destinations and retaining replaced evidence.
# Inputs: Checkout, owned build-relative name and bounded JSON value.
# Outputs: Complete file or exception; replaced evidence remains immutable.
def publish(root: Path, name: str, value: dict) -> None:
    data = canonical(value) + b"\n"
    if len(data) > MAX_METADATA:
        raise ValueError("native build metadata exceeds its bound")
    build = root / "build"
    build.mkdir(exist_ok=True)
    reject_link(build)
    path = build / name
    if path.exists() or path.is_symlink():
        previous = input_path(root, f"build/{name}")
        if previous.stat().st_size > MAX_METADATA:
            raise ValueError("previous native build metadata exceeds its bound")
        old = previous.read_bytes()
        history = build / "native-build-history"
        history.mkdir(exist_ok=True)
        reject_link(history)
        archive = history / (hashlib.sha256(old).hexdigest() + ".json")
        try:
            with archive.open("xb") as stream:
                stream.write(old)
                stream.flush()
                os.fsync(stream.fileno())
        except FileExistsError:
            archived = input_path(root, archive.relative_to(root).as_posix())
            if archived.stat().st_size != len(old) or file_digest(archived) != hashlib.sha256(old).hexdigest():
                raise ValueError("native build history collision; previous evidence preserved") from None
    descriptor, temporary = tempfile.mkstemp(prefix=".native-build-", suffix=".tmp", dir=build)
    try:
        with os.fdopen(descriptor, "wb") as stream:
            stream.write(data)
            stream.flush()
            os.fsync(stream.fileno())
        os.replace(temporary, path)
    finally:
        Path(temporary).unlink(missing_ok=True)


# Purpose: Reject linked metadata directories. Inputs: Existing directory. Outputs: Exception on links/reparse points.
def reject_link(path: Path) -> None:
    info = path.lstat()
    if path.is_symlink() or getattr(info, "st_file_attributes", 0) & 0x400 or not path.is_dir():
        raise ValueError("native build directory must be an unlinked directory")


# Purpose: Invalidate acceptance before source capture or configure work can fail.
# Inputs: Checkout and requested configuration. Outputs: New incomplete transaction with frozen native inputs.
def begin(root: Path, configuration: str) -> dict:
    if configuration not in CONFIGURATIONS:
        raise ValueError("unsupported native build configuration")
    state = {
        "schema_version": 1,
        "transaction_id": uuid.uuid4().hex,
        "status": "incomplete",
        "configuration": configuration,
    }
    publish(root, TRANSACTION, state)
    state["inputs"] = capture_inputs(root)
    publish(root, TRANSACTION, state)
    return {"transaction_id": state["transaction_id"]}


# Purpose: Require the exact incomplete invocation before mutating its state.
# Inputs: Checkout and caller-owned transaction ID. Outputs: Matching transaction or exception.
def pending(root: Path, token: str) -> dict:
    state = read_metadata(root, f"build/{TRANSACTION}")
    if (
        not re.fullmatch(r"[0-9a-f]{32}", token)
        or state.get("transaction_id") != token
        or state.get("status") != "incomplete"
    ):
        raise ValueError("native build transaction is unavailable, replaced or no longer incomplete")
    return state


# Purpose: Observe the configured invocation without exporting installation paths.
# Inputs: Checkout CMake cache. Outputs: Portable recipe and private cache values for scoped tool inspection.
def configured_recipe(root: Path, configuration: str) -> tuple[dict, dict]:
    if configuration not in CONFIGURATIONS:
        raise ValueError("unsupported native build configuration")
    cache_path = input_path(root, "build/CMakeCache.txt")
    if cache_path.stat().st_size > MAX_METADATA:
        raise ValueError("CMake cache exceeds its metadata bound")
    cache = {}
    for line in cache_path.read_text(encoding="utf-8").splitlines():
        match = re.fullmatch(r"([^#/:][^:]*):[^=]+=(.*)", line)
        if match:
            if match[1] == "FLITZZIP_BUILD_CPU_RESEARCH" and match[1] in cache:
                raise ValueError("duplicate CPU research native build option")
            cache[match[1]] = match[2]
    if cache.get("FLITZZIP_HIP_COVERAGE_MANIFEST"):
        raise ValueError("development HIP coverage builds cannot qualify production packages")
    if cache.get("FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE") != "OFF":
        raise ValueError("classic WIM candidate or unbound builds cannot qualify production packages")
    if cache.get("FLITZZIP_BUILD_CPU_RESEARCH") != "OFF":
        raise ValueError("CPU research candidate or unbound builds cannot qualify production packages")
    if any(key not in cache for key in RECIPE_KEYS):
        raise ValueError("CMake cache lacks required native build options")
    recipe = {key: cache[key] for key in RECIPE_KEYS}
    recipe["configuration"] = configuration
    if recipe["CMAKE_GENERATOR"] not in ("Visual Studio 17 2022", "Visual Studio 18 2026"):
        raise ValueError("native receipt requires a supported Windows generator")
    if recipe["CMAKE_GENERATOR_PLATFORM"] != "x64" or recipe["FLITZZIP_ENABLE_HIP"] not in ("ON", "OFF"):
        raise ValueError("invalid native platform or HIP scope")
    if recipe["FLITZZIP_BUILD_GUI"] != "ON" or recipe["FLITZZIP_BUILD_TESTS"] != "ON":
        raise ValueError("native receipt requires the complete app and test build")
    if not re.fullmatch(r"gfx[0-9a-f]+(?:,gfx[0-9a-f]+)*", recipe["FLITZZIP_HIP_ARCH"]):
        raise ValueError("native receipt requires concrete HIP architecture targets")
    if any("/" in value or "\\" in value for value in recipe.values()):
        raise ValueError("configured recipe must not contain installation paths")
    flags = {
        key: value
        for key, value in cache.items()
        if key.startswith(("CMAKE_CXX_FLAGS", "CMAKE_C_FLAGS", "CMAKE_EXE_LINKER_FLAGS", "CMAKE_SHARED_LINKER_FLAGS"))
        or key
        in (
            "CMAKE_MSVC_RUNTIME_LIBRARY",
            "CMAKE_GENERATOR_TOOLSET",
            "CMAKE_CONFIGURATION_TYPES",
            "CMAKE_DISABLE_PRECOMPILE_HEADERS",
        )
    }
    recipe["configured_flags_sha256"] = hashlib.sha256(canonical(flags)).hexdigest()
    return recipe, cache


# Purpose: Hash a narrow, explicit compiler scope without claiming whole installation attestation.
# Inputs: Configured checkout, private cache and verified CMake executable.
# Outputs: Relative component hashes and compiler-probe metadata.
def observe_toolchain(root: Path, cache: dict, cmake: Path) -> dict:
    version = ".".join(cache[f"CMAKE_CACHE_{part}_VERSION"] for part in ("MAJOR", "MINOR", "PATCH"))
    if not re.fullmatch(r"\d+\.\d+\.\d+", version):
        raise ValueError("invalid CMake probe version")
    probe = input_path(root, f"build/CMakeFiles/{version}/CMakeCXXCompiler.cmake")
    if probe.stat().st_size > MAX_METADATA:
        raise ValueError("CMake compiler probe exceeds its bound")
    text = probe.read_text(encoding="utf-8")
    values = {}
    for field in ("CMAKE_CXX_COMPILER", "CMAKE_CXX_COMPILER_ID", "CMAKE_CXX_COMPILER_VERSION"):
        match = re.search(r"set\(" + field + r' "([^"\r\n]*)"\)', text)
        if not match:
            raise ValueError("CMake compiler probe lacks required metadata")
        values[field] = match[1]
    if values["CMAKE_CXX_COMPILER_ID"] != "MSVC" or not re.fullmatch(r"[0-9.]+", values["CMAKE_CXX_COMPILER_VERSION"]):
        raise ValueError("native receipt requires the observed MSVC compiler probe")
    compiler = Path(values["CMAKE_CXX_COMPILER"])
    host_files = {
        name: file_digest(input_path(compiler.parent, name)) for name in (compiler.name, "c1xx.dll", "c2.dll")
    }
    toolchain = {
        "scope": "cmake-msvc-abi-probe-and-critical-compiler-files-v2",
        "cmake_version": version,
        "cmake_sha256": file_digest(input_path(cmake.parent, cmake.name)),
        "cmake_abi_header_sha256": file_digest(
            input_path(
                cmake.parent.parent, f"share/cmake-{'.'.join(version.split('.')[:2])}/Modules/CMakeCompilerABI.h"
            )
        ),
        "host_compiler_id": values["CMAKE_CXX_COMPILER_ID"],
        "host_compiler_version": values["CMAKE_CXX_COMPILER_VERSION"],
        "host_compiler_files_sha256": host_files,
    }
    if cache["FLITZZIP_ENABLE_HIP"] == "ON":
        # input_path canonicalizes its root. Keep enumeration relative to that
        # same root when the installation uses a Windows short name or '..'.
        sdk = Path(cache["FLITZZIP_HIP_PATH"]).resolve(strict=True)
        names = ("bin/hipcc.exe", "lib/llvm/bin/clang.exe", "lib/amdhip64.lib", "include/hip/hip_version.h")
        bitcode = input_path(sdk, "lib/llvm/amdgcn/bitcode/ocml.bc").parent
        names = sorted(set(names) | {path.relative_to(sdk).as_posix() for path in bitcode.glob("*.bc")})
        if len(names) > 1000:
            raise ValueError("critical SDK inventory exceeds its bound")
        toolchain["hip_sdk"] = {
            "scope": "lock-plus-hipcc-clang-import-version-and-device-bitcode-v1",
            "lock_sha256": file_digest(input_path(root, "tools/rocm-sdk-lock.json")),
            "critical_files_sha256": {name: file_digest(input_path(sdk, name)) for name in names},
        }
    return toolchain


# Purpose: Detect source replacements that timestamp-based incremental compilers can silently miss.
# Inputs: Previous successful receipt, its owned filename and current frozen input manifest.
# Outputs: True when a clean build is required for that configuration's completed consumers.
def changed_inputs_need_clean(root: Path, previous: dict, current: dict, receipt_name: str = RECEIPT) -> bool:
    old_files = previous["inputs"]["files"]
    new_files = current["files"]
    if old_files.keys() - new_files.keys():
        return True
    changed = [name for name, digest in new_files.items() if old_files.get(name) != digest]
    if not changed:
        return False
    # A successful receipt is published after every consumer finishes, including
    # test/library targets that may rebuild without relinking the application.
    completed = input_path(root, f"build/{receipt_name}").stat().st_mtime_ns
    # Exclude generated manifests: configuration can rewrite them before compilation.
    newest_output = max(
        input_path(root, name).stat().st_mtime_ns
        for name in previous["outputs_sha256"]
        if Path(name).suffix.lower() in {".exe", ".dll"}
    )
    boundary = max(completed, newest_output)
    return any(input_path(root, name).stat().st_mtime_ns <= boundary for name in changed)


# Purpose: Name rebuild evidence without accepting it as current product qualification.
# Inputs: One supported CMake configuration. Outputs: A fixed build-relative metadata filename.
def rebuild_receipt_name(configuration: str) -> str:
    if configuration not in CONFIGURATIONS:
        raise ValueError("unsupported native rebuild configuration")
    return f"native-build-{configuration}-rebuild.json"


# Purpose: Freeze configured tool bytes and decide whether existing objects need a fresh build.
# Inputs: Owned pending transaction and selected CMake executable.
# Outputs: Required clean-first decision and stored observations.
def prepare(root: Path, token: str, cmake: Path) -> dict:
    state = pending(root, token)
    if state.get("inputs") != capture_inputs(root):
        raise ValueError("native inputs changed during configure")
    recipe, cache = configured_recipe(root, state["configuration"])
    toolchain = observe_toolchain(root, cache, cmake)
    fresh = True
    previous_name = RECEIPT
    previous = None
    previous_path = root / "build" / previous_name
    if previous_path.exists():
        previous = read_metadata(root, f"build/{previous_name}")
        # Exact historical schemas may inform rebuild decisions, never current
        # acceptance. Their narrower toolchain always requires clean-first.
        validate_receipt(previous, allow_historical_toolchain=True)
    if previous is None or previous["recipe"]["configuration"] != state["configuration"]:
        previous_name = rebuild_receipt_name(state["configuration"])
        previous_path = root / "build" / previous_name
        previous = read_metadata(root, f"build/{previous_name}") if previous_path.exists() else None
        if previous is not None:
            validate_receipt(previous, allow_historical_toolchain=True)
    if previous is not None:
        try:
            current_outputs = capture_outputs(root, state["configuration"])
        except (FileNotFoundError, _RuntimeIdentityChanged):
            current_outputs = None
        fresh = (
            previous.get("status") != "successful"
            or previous.get("kind") != RECEIPT_KIND
            or previous.get("recipe") != recipe
            or previous.get("toolchain") != toolchain
            or previous.get("outputs_sha256") != current_outputs
            or changed_inputs_need_clean(root, previous, state["inputs"], previous_name)
        )
    state.update(recipe=recipe, toolchain=toolchain, clean_first_required=fresh)
    publish(root, TRANSACTION, state)
    return {"clean_first_required": fresh}


# Read the generated CMake inventory without executing build tools or tests.
# Excluded targets remain declared but cannot qualify an old leftover executable.
def executable_inventory(root: Path, configuration: str) -> dict:
    name = f"build/{configuration}/flitzzip-native-executables.json"
    value = read_metadata(root, name)
    if (
        not isinstance(value, dict)
        or set(value) != {"schema_version", "configuration", "executables"}
        or type(value["schema_version"]) is not int
        or value["schema_version"] != 1
        or value["configuration"] != configuration
        or not isinstance(value["executables"], list)
        or not 1 <= len(value["executables"]) <= 256
    ):
        raise ValueError("invalid native executable declaration schema or configuration")
    targets = {}
    seen = set()
    for item in value["executables"]:
        if (
            not isinstance(item, dict)
            or set(item) != {"target", "path", "default_build"}
            or not isinstance(item["target"], str)
            or not re.fullmatch(r"[A-Za-z0-9_.+-]{1,128}", item["target"])
            or not isinstance(item["path"], str)
            or type(item["default_build"]) is not bool
        ):
            raise ValueError("invalid native executable declaration")
        relative = "build/" + item["path"]
        validate_hash_map({relative: "0" * 64}, 1, "build/")
        if item["target"] in seen:
            raise ValueError("duplicate native executable declaration")
        seen.add(item["target"])
        if item["default_build"]:
            targets[item["target"]] = relative
    return validate_executable_targets(targets, configuration)


class _RuntimeIdentityChanged(ValueError):
    """Replace stale build products on prepare; never publish or admit conflicting bytes."""


# Purpose: Read only the manifest's common identity fields, independently of client or installer policy.
# Inputs: Parsed native manifest. Outputs: Unique DLL names with claims for the bounded output inventory.
def _runtime_claims(runtime: dict, prefix: str) -> dict[str, object]:
    field = "packaged_runtime_files"
    dependencies = runtime.get(field)
    if not isinstance(dependencies, list) or not dependencies:
        raise ValueError("native runtime manifest lacks packaged dependencies")
    if len(dependencies) > 256:
        raise ValueError("native output inventory exceeds its bound")
    if any(key != field and key.casefold() == field for key in runtime):
        raise ValueError("ambiguous native runtime manifest")
    claims = {}
    seen = set()
    for item in dependencies:
        name = item.get("name") if isinstance(item, dict) else None
        if not isinstance(name, str) or not re.fullmatch(r"[A-Za-z0-9_.-]+\.dll", name):
            raise ValueError("invalid native runtime dependency filename")
        if name.casefold() in seen or any(
            key != key.casefold() and key.casefold() in ("name", "sha256") for key in item
        ):
            raise ValueError("duplicate or ambiguous native runtime dependency")
        seen.add(name.casefold())
        claims[f"{prefix}/{name}"] = item.get("sha256")
    return claims


# Purpose: Bind actual executables, their CMake declaration, runtime manifest and all app-local DLL contents.
# Inputs: Checkout and configuration. Outputs: Portable output hashes; missing, linked or inconsistent outputs fail.
def capture_outputs(root: Path, configuration: str) -> dict:
    if configuration not in CONFIGURATIONS:
        raise ValueError("unsupported native output configuration")
    prefix = f"build/{configuration}"
    manifest = f"{prefix}/flitzzip-runtime-dependencies.json"
    targets = executable_inventory(root, configuration)
    runtime, raw = _read_metadata_bytes(root, manifest)
    claims = _runtime_claims(runtime, prefix)
    names = {*targets.values(), manifest, f"{prefix}/flitzzip-native-executables.json", *claims}
    names.update(path.relative_to(root).as_posix() for path in (root / prefix).glob("*.dll"))
    if len(names) > 256:
        raise ValueError("native output inventory exceeds its bound")
    if len({name.casefold() for name in names}) != len(names):
        raise ValueError("ambiguous native output identity")
    if any(not isinstance(digest, str) or not re.fullmatch(SHA256, digest) for digest in claims.values()):
        raise ValueError("invalid native runtime dependency digest")
    outputs = {name: file_digest(input_path(root, name)) for name in sorted(names)}
    if outputs[manifest] != hashlib.sha256(raw).hexdigest() or any(
        outputs[name] != digest for name, digest in claims.items()
    ):
        raise _RuntimeIdentityChanged("native runtime manifest or DLL contents changed")
    return outputs


# Purpose: Publish success only after a successful caller build and unchanged configured inputs/toolchain.
# Inputs: Owned token, selected CMake and whether clean-first was requested.
# Outputs: Atomic receipt and completed state, or fail-closed exception.
def finish(root: Path, token: str, cmake: Path, clean_first: bool) -> dict:
    state = pending(root, token)
    if "recipe" not in state or state.get("clean_first_required") and not clean_first:
        raise ValueError("native build lacks preparation or its required fresh build")
    recipe, cache = configured_recipe(root, state["configuration"])
    if recipe != state["recipe"] or observe_toolchain(root, cache, cmake) != state["toolchain"]:
        raise ValueError("native build configuration or observed toolchain changed")
    outputs = capture_outputs(root, state["configuration"])
    if capture_inputs(root) != state["inputs"]:
        raise ValueError("native inputs changed during build; no successful receipt published")
    receipt = {
        "schema_version": RECEIPT_SCHEMA_VERSION,
        "kind": RECEIPT_KIND,
        "transaction_id": token,
        "status": "successful",
        "inputs": state["inputs"],
        "recipe": recipe,
        "toolchain": state["toolchain"],
        "clean_first": clean_first,
        "outputs_sha256": outputs,
        "executable_targets": executable_inventory(root, state["configuration"]),
    }
    validate_receipt(receipt)
    publish(root, rebuild_receipt_name(state["configuration"]), receipt)
    publish(root, RECEIPT, receipt)
    state.update(status="successful", receipt_sha256=hashlib.sha256(canonical(receipt)).hexdigest())
    publish(root, TRANSACTION, state)
    return {"receipt_sha256": state["receipt_sha256"], "inputs_sha256": receipt["inputs"]["inputs_sha256"]}


# Purpose: Record failure or configure-only status without accepting a previous successful build.
# Inputs: Owned token and explicit terminal status. Outputs: Atomic nonaccepted transaction; preserves previous receipt.
def end_incomplete(root: Path, token: str, status: str) -> None:
    if status not in ("failed", "configure-only"):
        raise ValueError("unsupported incomplete build terminal status")
    state = pending(root, token)
    state["status"] = status
    publish(root, TRANSACTION, state)


# Purpose: Verify current source/output/configuration against one completed native build.
# Inputs: Checkout, configuration (None selects the completed receipt), HIP requirement
# and optional exact target/path requests. Explicit configuration mismatches fail.
# Outputs: Portable receipt summary; rejects active or stale evidence.
def validate_current(root: Path, configuration: str | None, require_hip: bool, executables=None) -> dict:
    # Windows FileShare.None held by build.ps1 rejects this open throughout configure/build/publication.
    with input_path(root, f"build/{LOCK}").open("rb"):
        state = read_metadata(root, f"build/{TRANSACTION}")
        receipt = read_metadata(root, f"build/{RECEIPT}")
        digest = validate_receipt(receipt)
        if receipt["schema_version"] != RECEIPT_SCHEMA_VERSION:
            raise ValueError("current execution requires a rebuilt executable-binding receipt")
        if state.get("status") != "successful" or receipt.get("status") != "successful":
            raise ValueError("native build is active, failed or incomplete")
        if state.get("transaction_id") != receipt.get("transaction_id") or state.get("receipt_sha256") != digest:
            raise ValueError("native build receipt does not match the completed transaction")
        if configuration is None:
            configuration = receipt["recipe"]["configuration"]
        recipe, _ = configured_recipe(root, configuration)
        if recipe != receipt.get("recipe"):
            raise ValueError("native build receipt configuration is stale")
        if require_hip and recipe["FLITZZIP_ENABLE_HIP"] != "ON":
            raise ValueError("required-HIP execution cannot use a CPU-only build receipt")
        if (
            capture_inputs(root) != receipt.get("inputs")
            or capture_outputs(root, configuration) != receipt.get("outputs_sha256")
            or executable_inventory(root, configuration) != receipt["executable_targets"]
        ):
            raise ValueError("native build inputs or outputs changed; rebuild before execution")
        result = {
            "receipt_sha256": digest,
            "inputs_sha256": receipt["inputs"]["inputs_sha256"],
            "recipe": recipe,
            "receipt": receipt,
        }
        if executables is not None:
            result["executables"] = admit_executables(root, receipt, executables)
        return result


# Admit exact caller requests against already checked build-declared targets.
# Accept the checkout's supplied or resolved spelling and check artifact paths
# below that root without following links. Callers execute the returned receipt names.
def admit_executables(root: Path, receipt: dict, requests) -> list[dict]:
    if not isinstance(requests, (tuple, list)) or not 1 <= len(requests) <= 256:
        raise ValueError("a bounded nonempty executable selection is required")
    checkout = Path(os.path.abspath(root))
    resolved_checkout = checkout.resolve(strict=True)
    declared = receipt["executable_targets"]
    seen = set()
    admitted = []
    for expected, supplied in requests:
        if expected is not None and expected not in declared:
            raise ValueError("requested executable target is not part of the successful build")
        absolute = Path(os.path.abspath(checkout / supplied))
        # A Windows checkout may be addressed by a short path or a junction.
        # Resolve only the root so artifact validation can inspect each link itself.
        base = checkout if absolute.is_relative_to(checkout) else resolved_checkout
        try:
            relative = absolute.relative_to(base).as_posix()
        except ValueError:
            raise ValueError("requested executable is outside the successful build") from None
        selected = input_path(resolved_checkout, relative)
        matches = [
            (target, path)
            for target, path in declared.items()
            if path.casefold() == relative.casefold() and (expected is None or expected == target)
        ]
        if len(matches) != 1 or relative.casefold() in seen:
            raise ValueError("requested executable does not match a unique declared target")
        target, name = matches[0]
        digest = file_digest(selected)
        if digest != receipt["outputs_sha256"][name]:
            raise ValueError("requested executable changed after build validation")
        seen.add(relative.casefold())
        admitted.append({"target": target, "path": name, "sha256": digest})
    return admitted


# Purpose: Bridge Windows build/benchmark tools to one receipt implementation.
# Inputs: Explicit operation/root/configuration/token/CMake options.
# Outputs: Bounded JSON summary or nonzero actionable failure.
def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "operation",
        choices=("begin", "prepare", "finish", "failed", "configure-only", "validate", "validate-execution"),
    )
    parser.add_argument("--root", type=Path, default=ROOT)
    parser.add_argument("--configuration", choices=CONFIGURATIONS)
    parser.add_argument("--token", default="")
    parser.add_argument("--cmake", type=Path)
    parser.add_argument("--clean-first", action="store_true")
    parser.add_argument("--require-hip", action="store_true")
    parser.add_argument("--artifact", action="append", default=[])
    parser.add_argument("--target", action="append", default=[])
    args = parser.parse_args()
    if args.operation in ("prepare", "finish") and args.cmake is None:
        parser.error("configured receipt operations require --cmake")
    if args.operation == "begin":
        result = begin(args.root, args.configuration or "Release")
    elif args.operation == "prepare":
        result = prepare(args.root, args.token, args.cmake)
    elif args.operation == "finish":
        result = finish(args.root, args.token, args.cmake, args.clean_first)
    elif args.operation == "validate":
        result = validate_current(args.root, args.configuration or "Release", args.require_hip)
    elif args.operation == "validate-execution":
        if not args.artifact or args.target and len(args.target) != len(args.artifact):
            parser.error("execution requires artifacts and matching optional target names")
        targets = args.target or [None] * len(args.artifact)
        result = validate_current(
            args.root, args.configuration, args.require_hip, list(zip(targets, args.artifact, strict=True))
        )
    else:
        end_incomplete(args.root, args.token, args.operation)
        result = {"status": args.operation}
    print(canonical(result).decode("ascii"))
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (ValueError, OSError, KeyError) as error:
        cause = type(error).__name__ if isinstance(error, OSError) else str(error)
        print(f"native_build_receipt failed: {cause}", file=sys.stderr)
        raise SystemExit(1) from None
