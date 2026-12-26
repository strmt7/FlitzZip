"use strict";

const assert = require("node:assert/strict");
const { test } = require("node:test");
const { parseConfiguration, parseScanConfiguration, readConfiguration, resolveConfig, resolveScanConfig } =
    require("./resolve_config.cjs");

// The previously audited action and release are inert metadata. The
// independently authorized scan-only route must never invoke either alias.
function validateRetiredLiveGate(workflow) {
    const live = { version: "4.24.6", commit: "397ab8905b860c351d75a8fea222de8413989fbc" };
    const gateName = "      - name: Hold retired live supplier upload";
    const uploadName = "      - name: Upload OpenVAS artifact";
    const sections = workflow.split(gateName + "\n");
    assert.equal(sections.length, 2, "Exactly one mandatory live supplier HOLD is required");
    const tail = sections[1].split(uploadName + "\n");
    assert.equal(tail.length, 2, "Independent artifact upload must remain after the supplier HOLD");
    assert.doesNotMatch(workflow, /^[ \t]*uses\s*:\s*['"]?(?:Vulnetix|Vulnesis)\/cli@/im,
        "No active unqualified supplier action");
    assert.doesNotMatch(workflow, /steps\.config\.outputs\.vulnetix_(?:org_id|api_key)/u,
        "No consumption of retired supplier credentials");
    assert.match(sections[0], /const \{ resolveScanConfig \} = require\('\.\/\.github\/openvas\/resolve_config\.cjs'\);/u);
    assert.match(sections[0], /await resolveScanConfig\(core\);/u);
    assert.match(sections[0], /^      - name: Run Greenbone\/OpenVAS scan$/m);
    assert.match(sections[0], /^      - name: Enforce Greenbone vulnerability gate$/m);
    const expected = [
        "        if: ${{ !cancelled() && steps.scan.conclusion == 'success' }}",
        "        # Prior audited action: Vulnetix/cli@397ab8905b860c351d75a8fea222de8413989fbc (v4.24.6).",
        "        # Prior interface: org-id, api-key, version 4.24.6, verify-provenance true, task upload.",
        "        # Prior upload-file: reports/openvas/openvas-report.sarif.",
        "        # A scan-only broker must not provide retired supplier credentials.",
        "        # Retain this mandatory failure until exact supplier provenance and zero-fee rights qualify.",
        "        shell: bash",
        "        run: |",
        "          set -euo pipefail",
        "          printf '%s\\n' 'FLITZ_VULNETIX_LIVE state=HOLD reason=retired-publisher-release legacy_version=4.24.6 supplier_execution=NO service_request=NO supplier_credential_consumption=NO successor=NO'",
        "          exit 78",
        "",
    ].join("\n");
    assert.equal(tail[0], expected, "Exact mandatory live supplier HOLD and audited prior interface required");
    assert.equal(tail[1], [
        "        if: always()",
        "        uses: actions/upload-artifact@cf430e030ddbb5b0abf93d22962f4752f3646cd9 # v7.0.2",
        "        with:",
        "          name: greenbone-openvas-reports",
        "          path: reports/openvas",
        "          if-no-files-found: error",
        "",
    ].join("\n"), "Independent Greenbone artifact upload remains exact");
    return live;
}

// The retired offline gate must remain required and independent. Its exact
// reviewed action/release provenance is inert metadata, not an invocation.
function validateRetiredOfflineGate(workflow, live) {
    const gateName = "  vulnetix-signed-interface-qualification:";
    const sections = workflow.split("\n" + gateName + "\n");
    assert.equal(sections.length, 2, "Exactly one independent required supplier HOLD is required");
    assert.doesNotMatch(sections[0], /^[ \t]*uses\s*:\s*['"]?(?:Vulnetix|Vulnesis)\/cli@/im,
        "The first-party audit must not invoke the unqualified supplier");
    const expected = [
        "    name: Vulnetix signed installation and upload interface qualification",
        "    runs-on: ubuntu-latest",
        "    timeout-minutes: 2",
        "    permissions: {}",
        "    steps:",
        `      # The publisher retired v${live.version} when it renamed the CLI to Vulnesis.`,
        `      # Prior audited action: Vulnetix/cli@${live.commit} (v${live.version}).`,
        `      # Prior interface: version ${live.version}, verify-provenance true, task upload, args --help.`,
        "      # Retain this independent required gate until the new exact supplier",
        "      # identity, provenance, containment and zero-fee rights are qualified.",
        "      # No unqualified action, service request, credentials or automatic fallback.",
        "      - name: Hold retired supplier interface qualification",
        "        shell: bash",
        "        run: |",
        `          printf '%s\\n' 'FLITZ_VULNETIX_INTERFACE state=HOLD reason=retired-publisher-release legacy_version=${live.version} supplier_execution=NO service_request=NO credentials=NO successor=NO'`,
        "          exit 78",
        "",
    ].join("\n");
    assert.equal(sections[1], expected, "The exact required HOLD and audited live-release metadata must remain");
}

test("Retired live and offline supplier HOLDs retain the same audited release and independent scan", () => {
    const { readFileSync } = require("node:fs");
    const { join } = require("node:path");
    const workflow = readFileSync(join(__dirname, "../workflows/greenbone-openvas-live.yml"), "utf8");
    const live = validateRetiredLiveGate(workflow);
    const offline = readFileSync(join(__dirname, "../workflows/greenbone-openvas-vulnetix.yml"), "utf8");
    validateRetiredOfflineGate(offline, live);
    const gateStartLive = workflow.indexOf("      - name: Hold retired live supplier upload\n");
    const uploadStart = workflow.indexOf("      - name: Upload OpenVAS artifact\n");
    assert.ok(gateStartLive >= 0 && uploadStart > gateStartLive);
    const mutations = [
        workflow.replace("(v4.24.6).", "(v9.9.9)."),
        workflow.replace("version 4.24.6, verify-provenance true", "version 9.9.9, verify-provenance true"),
        workflow.replace("verify-provenance true", "verify-provenance false"),
        workflow.replace(/^        # Prior interface:.*\n/m, ""),
        workflow.slice(0, gateStartLive) + workflow.slice(uploadStart),
        workflow.slice(0, uploadStart) + workflow.slice(gateStartLive),
        workflow.replace("        if: ${{ !cancelled() && steps.scan.conclusion == 'success' }}", "        if: false"),
        workflow.replace("      - name: Hold retired live supplier upload",
            "      - name: Hold retired live supplier upload\n        continue-on-error: true"),
        workflow.replace("          exit 78", "          exit 0"),
        workflow.replace("FLITZ_VULNETIX_LIVE state=HOLD", "FLITZ_VULNETIX_LIVE state=PASS"),
        workflow.slice(0, gateStartLive) + "        uses: Vulnetix/cli@" + live.commit + "\n" + workflow.slice(gateStartLive),
        workflow.slice(0, gateStartLive) + "        uses: Vulnesis/cli@" + live.commit + "\n" + workflow.slice(gateStartLive),
        workflow.replace("        shell: bash\n        run: |\n          set -euo pipefail\n          printf",
            "        env:\n          SUPPLIER: ${{ steps.config.outputs.vulnetix_api_key }}\n        shell: bash\n        run: |\n          set -euo pipefail\n          printf"),
        workflow.replace("await resolveScanConfig(core);", "await resolveConfig(core);"),
        workflow.replace("      - name: Run Greenbone/OpenVAS scan", "      - name: Omitted scan"),
        workflow.replace("        if: always()", "        if: false"),
    ];
    for (const changed of mutations) {
        assert.notEqual(changed, workflow, "The negative control must change its boundary");
        assert.throws(() => validateRetiredLiveGate(changed));
    }
    const gateStart = offline.indexOf("\n  vulnetix-signed-interface-qualification:\n");
    assert.ok(gateStart >= 0);
    const offlineMutations = [
        offline.slice(0, gateStart),
        offline + offline.slice(gateStart),
        offline.replace("    timeout-minutes: 2\n    permissions: {}",
            "    timeout-minutes: 2\n    permissions: write-all"),
        offline.replace("    timeout-minutes: 2\n    permissions: {}",
            "    timeout-minutes: 2\n    if: false\n    permissions: {}"),
        offline.replace("    timeout-minutes: 2\n    permissions: {}",
            "    timeout-minutes: 2\n    continue-on-error: true\n    permissions: {}"),
        offline.replace("      - name: Hold retired supplier interface qualification",
            "      - name: Hold retired supplier interface qualification\n        continue-on-error: true"),
        offline.replace("          exit 78", "          exit 0"),
        offline.replace("state=HOLD reason=retired-publisher-release", "state=PASS reason=retired-publisher-release"),
        offline.replace(`# Prior audited action: Vulnetix/cli@${live.commit}`, "# Prior audited action: missing"),
        offline.replace(`# Prior interface: version ${live.version}, verify-provenance true`,
            `# Prior interface: version ${live.version}, verify-provenance false`),
        offline.slice(0, gateStart) + `\n        uses: Vulnetix/cli@${live.commit}\n` + offline.slice(gateStart),
        offline.slice(0, gateStart) + `\n        uses: Vulnesis/cli@${live.commit}\n` + offline.slice(gateStart),
    ];
    for (const changed of offlineMutations) {
        assert.notEqual(changed, offline, "The negative control must change its boundary");
        assert.throws(() => validateRetiredOfflineGate(changed, live));
    }
});

const valid = {
    greenbone_host: "scanner.example",
    greenbone_username: "test-user",
    greenbone_password: "fixture%0Avalue%25with::markers",
    greenbone_target: "authorized.example",
    vulnetix_org_id: "00000000-0000-4000-8000-000000000001",
    vulnetix_api_key: "a1".repeat(32),
};

// Purpose: Capture resolver effects without real credentials, files, or network traffic.
// Inputs: A broker fixture or injected failure. Outputs: Recorded core calls, request, and failure reports.
async function exercise(config = valid, overrides = {}) {
    const calls = [];
    const reports = [];
    let request;
    let requestCount = 0;
    const core = {
        getIDToken: async (audience) => { calls.push(["token", audience]); return "synthetic-oidc-fixture"; },
        setSecret: (value) => calls.push(["mask", value]),
        setOutput: (key, value) => calls.push(["output", key, value]),
        setFailed: (message) => calls.push(["failed", message]),
        ...overrides.core,
    };
    const env = { GREENBONE_SECRET_PROVIDER_URL: "https://broker.example/config",
        GREENBONE_TARGET_INPUT: "requested.example", ...overrides.env };
    const fetcher = overrides.fetcher || (async (url, options) => {
        requestCount++;
        request = { url, ...options };
        return new Response(overrides.responseText ?? JSON.stringify(config));
    });
    const writer = { mkdir: async () => {}, writeFile: async (_path, value) => reports.push(value), ...overrides.writer };
    await (overrides.resolve || resolveConfig)(core, env, fetcher, writer);
    return { calls, reports, request, requestCount };
}

test("official masking receives exact values before any outputs and target stays broker-authorized", async () => {
    const result = await exercise();
    const outputs = result.calls.filter(([kind]) => kind === "output");
    assert.equal(outputs.find(([, key]) => key === "target")[2], "authorized.example");
    assert.equal(outputs.find(([, key]) => key === "password")[2], valid.greenbone_password);
    assert.equal(outputs.find(([, key]) => key === "vulnetix_api_key")[2], valid.vulnetix_api_key);
    assert.ok(result.calls.some(([kind, value]) => kind === "mask" && value === valid.greenbone_password));
    const firstOutput = result.calls.findIndex(([kind]) => kind === "output");
    assert.ok(result.calls.slice(firstOutput).every(([kind]) => kind === "output"));
    assert.equal(JSON.parse(result.request.body).target_input, "requested.example");
    assert.equal(result.request.redirect, "error");
    assert.ok(result.request.signal instanceof AbortSignal);
    assert.equal(result.reports.length, 0);
});

test("Vulnetix credentials reject shell syntax, nonhex keys and missing authentication before outputs", async () => {
    const cases = [
        { ...valid, vulnetix_org_id: "invalid-organization" },
        { ...valid, vulnetix_org_id: valid.vulnetix_org_id + "'" },
        { ...valid, vulnetix_api_key: "" },
        { ...valid, vulnetix_api_key: undefined },
        { ...valid, vulnetix_api_key: true },
        { ...valid, vulnetix_api_key: "a" },
        { ...valid, vulnetix_api_key: "gh" },
        { ...valid, vulnetix_api_key: valid.vulnetix_api_key + "'" },
    ];
    for (const config of cases) {
        const result = await exercise(config);
        assert.ok(result.calls.some(([kind]) => kind === "failed"));
        assert.ok(!result.calls.some(([kind]) => kind === "output" || kind === "mask"));
        assert.ok(!JSON.stringify(result.reports).includes(valid.vulnetix_api_key));
    }
});

test("invalid, missing, and compound fields fail before any output", async () => {
    for (const config of [null, [], {}, { ...valid, greenbone_password: {} },
        { ...valid, greenbone_target: "" }, { ...valid, greenbone_password: "x\r\ny" },
        { ...valid, greenbone_host: "x\0y" }, { ...valid, greenbone_password: "x".repeat(4097) }]) {
        const result = await exercise(config);
        assert.ok(result.calls.some(([kind]) => kind === "failed"));
        assert.ok(!result.calls.some(([kind]) => kind === "output" || kind === "mask"));
        assert.equal(result.reports.length, 1);
    }
});

test("unsafe routing is rejected before requesting an OIDC token", async () => {
    const credentialed = new URL("https://broker.example/");
    credentialed.username = "fixture-user";
    credentialed.password = "fixture-password";
    for (const url of ["", "http://broker.example/", credentialed.href, "https://broker.example/#secret",
        "https://broker.example/\n"]) {
        const result = await exercise(valid, { env: { GREENBONE_SECRET_PROVIDER_URL: url } });
        assert.ok(!result.calls.some(([kind]) => kind === "token" || kind === "output"));
        assert.ok(result.calls.some(([kind]) => kind === "failed"));
    }
});

test("network and token errors never echo private error details", async () => {
    for (const overrides of [
        { fetcher: async () => { throw new Error(valid.greenbone_password); } },
        { core: { getIDToken: async () => { throw new Error(valid.greenbone_password); } } },
    ]) {
        const result = await exercise(valid, overrides);
        assert.ok(result.calls.some(([kind]) => kind === "failed"));
        assert.ok(!JSON.stringify(result).includes(valid.greenbone_password));
    }
});

test("report writer failures cannot expose private exception text or prevent a failed step", async () => {
    for (const method of ["mkdir", "writeFile"]) {
        const writer = { [method]: async () => { throw new Error("private-filesystem-detail"); } };
        const result = await exercise(null, { writer });
        assert.ok(result.calls.some(([kind]) => kind === "failed"));
        assert.ok(!JSON.stringify(result).includes("private-filesystem-detail"));
    }
});

test("masking failures stop before any step output", async () => {
    const result = await exercise(valid, {
        core: { setSecret: () => { throw new Error(valid.greenbone_password); } },
    });
    assert.ok(result.calls.some(([kind]) => kind === "failed"));
    assert.ok(!result.calls.some(([kind]) => kind === "output"));
    assert.ok(!JSON.stringify(result).includes(valid.greenbone_password));
});

test("unreadable broker responses produce value-free errors", async () => {
    for (const response of [new Response(valid.greenbone_password), new Response(new Uint8Array([255])),
        new Response(valid.greenbone_password, { status: 403 }), new Response("x".repeat(65537))]) {
        await assert.rejects(readConfiguration(response), (error) => !error.message.includes(valid.greenbone_password));
    }
});

test("exact response ceiling and legacy scalar defaults remain accepted", async () => {
    const text = JSON.stringify(valid);
    const padded = text + " ".repeat(65536 - Buffer.byteLength(text));
    assert.deepEqual(await readConfiguration(new Response(padded)), valid);
    const fields = parseConfiguration({ ...valid, greenbone_port: 9390, greenbone_delete_task: true });
    assert.equal(fields.port, "9390");
    assert.equal(fields.delete_task, "true");
    assert.equal(fields.max_minutes, "180");
});


// The new scan-only broker contract is explicit. No synthetic tests touch
// any real broker, credential, service, scanner or real report file.
const scanValid = {
    configuration_scope: "greenbone-scan-only-v1",
    greenbone_host: valid.greenbone_host,
    greenbone_username: valid.greenbone_username,
    greenbone_password: valid.greenbone_password,
    greenbone_target: valid.greenbone_target,
};

test("scan-only broker requests exact scope and outputs only authorized Greenbone fields", async () => {
    const result = await exercise(scanValid, { resolve: resolveScanConfig });
    const output = result.calls.filter(([kind]) => kind === "output");
    assert.deepEqual(output.map(([, key]) => key), [
        "host", "username", "password", "target", "port", "max_minutes",
        "delete_task", "scan_config_id", "scanner_id", "port_list_id",
    ]);
    assert.equal(output.find(([, key]) => key === "target")[2], "authorized.example");
    assert.equal(output.find(([, key]) => key === "password")[2], valid.greenbone_password);
    assert.ok(!result.calls.some(([, value]) => value === valid.vulnetix_api_key || value === valid.vulnetix_org_id));
    const firstOutput = result.calls.findIndex(([kind]) => kind === "output");
    assert.ok(result.calls.slice(firstOutput).every(([kind]) => kind === "output"));
    assert.deepEqual(JSON.parse(result.request.body), {
        target_input: "requested.example", configuration_scope: "greenbone-scan-only-v1",
    });
    assert.equal(result.request.redirect, "error");
    assert.equal(result.requestCount, 1);
    assert.equal(result.reports.length, 0);
    const escaped = JSON.stringify({ ...scanValid, greenbone_port: 9390, greenbone_delete_task: true })
        .replace('"greenbone_host":', '"\\u0067reenbone_host":');
    const exact = await exercise(scanValid, { resolve: resolveScanConfig, responseText: escaped });
    const exactOutputs = exact.calls.filter(([kind]) => kind === "output");
    assert.equal(exactOutputs.find(([, key]) => key === "host")[2], valid.greenbone_host);
    assert.equal(exactOutputs.find(([, key]) => key === "port")[2], "9390");
    assert.equal(exactOutputs.find(([, key]) => key === "delete_task")[2], "true");
    assert.equal(exact.requestCount, 1);
    assert.equal(exact.reports.length, 0);
    const fields = parseScanConfiguration({ ...scanValid, greenbone_port: 9390, greenbone_delete_task: true });
    assert.equal(fields.port, "9390");
    assert.equal(fields.delete_task, "true");
    assert.equal(fields.max_minutes, "180");
});

test("scan-only broker refuses legacy or ambiguous responses without output or fallback", async () => {
    const validText = JSON.stringify(scanValid);
    const cases = [
        JSON.stringify(valid),
        JSON.stringify({ ...scanValid, configuration_scope: undefined }),
        JSON.stringify({ ...scanValid, configuration_scope: "other" }),
        JSON.stringify({ ...scanValid, vulnetix_api_key: valid.vulnetix_api_key }),
        JSON.stringify({ ...scanValid, vulnetix_org_id: valid.vulnetix_org_id }),
        JSON.stringify({ ...scanValid, unknown: "fixture" }),
        JSON.stringify({ ...scanValid, greenbone_target: "" }),
        JSON.stringify({ ...scanValid, greenbone_password: {} }),
        JSON.stringify({ ...scanValid, greenbone_password: "x\r\ny" }),
        JSON.stringify({ ...scanValid, greenbone_password: "\ud800" }),
        validText.slice(0, -1) + ',"greenbone_port":1e309}',
        validText.slice(0, -1) + ',"greenbone_port":-01}',
        validText.replace('"greenbone_host":', '"greenbone_host":"duplicate","greenbone_host":'),
        validText.replace('"greenbone_host":', '"\\u0067reenbone_host":"duplicate","greenbone_host":'),
        validText.slice(0, -1) + ",}",
        validText + "x",
    ];
    for (const responseText of cases) {
        assert.notEqual(responseText, validText);
        const result = await exercise(scanValid, { resolve: resolveScanConfig, responseText });
        assert.ok(result.calls.some(([kind]) => kind === "failed"));
        assert.ok(!result.calls.some(([kind]) => kind === "output" || kind === "mask"));
        assert.equal(result.requestCount, 1);
        assert.equal(result.reports.length, 1);
        assert.ok(!JSON.stringify(result.reports).includes(valid.vulnetix_api_key));
        assert.ok(!JSON.stringify(result.reports).includes(valid.greenbone_password));
    }
});
