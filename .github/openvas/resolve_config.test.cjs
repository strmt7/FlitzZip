"use strict";

const assert = require("node:assert/strict");
const { test } = require("node:test");
const { parseConfiguration, readConfiguration, resolveConfig } = require("./resolve_config.cjs");

// The action and installed binary are a single reviewed release. Keep signature
// verification explicit; an action-only dependency bump must fail this contract.
function validateVulnetixRelease(workflow) {
    const steps = workflow.split(/^      - name: /m).filter((step) => step.includes("uses: Vulnetix/cli@"));
    assert.equal(steps.length, 1, "Exactly one canonical Vulnetix upload step is required");
    const step = steps[0];
    const action = step.match(/^        uses: Vulnetix\/cli@([a-f0-9]{40}) # v(\d+\.\d+\.\d+)\s*$/m);
    assert.ok(action, "Vulnetix needs an immutable action pin and release identity");
    const binary = step.match(/^          version: "(\d+\.\d+\.\d+)"\s*$/m);
    assert.ok(binary, "The installed CLI must have an exact release pin");
    assert.equal(binary[1], action[2], "Action and CLI releases must match");
    assert.ok(Number(action[2].split(".")[0]) >= 4, "Use the signed-release action contract");
    assert.match(step, /^          verify-provenance: "true"\s*$/m);
    assert.match(step, /^          task: upload\s*$/m);
    return { version: action[2], commit: action[1], step };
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

test("Vulnetix live signed release contract and retired offline HOLD remain paired", () => {
    const { readFileSync } = require("node:fs");
    const { join } = require("node:path");
    const workflow = readFileSync(join(__dirname, "../workflows/greenbone-openvas-live.yml"), "utf8");
    const live = validateVulnetixRelease(workflow);
    const offline = readFileSync(join(__dirname, "../workflows/greenbone-openvas-vulnetix.yml"), "utf8");
    validateRetiredOfflineGate(offline, live);
    const mutations = [
        workflow.replace(/(Vulnetix\/cli@[a-f0-9]{40} # v)\d+\.\d+\.\d+/, (_match, prefix) => prefix + "9.9.9"),
        workflow.replace(/^          version: "\d+\.\d+\.\d+"/m, '          version: "9.9.9"'),
        workflow.replace('verify-provenance: "true"', 'verify-provenance: "false"'),
        workflow.replace(/^          verify-provenance: "true"\r?\n/m, ""),
    ];
    for (const changed of mutations) {
        assert.notEqual(changed, workflow, "The negative control must change its boundary");
        assert.throws(() => validateVulnetixRelease(changed));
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
        request = { url, ...options };
        return new Response(JSON.stringify(config));
    });
    const writer = { mkdir: async () => {}, writeFile: async (_path, value) => reports.push(value), ...overrides.writer };
    await resolveConfig(core, env, fetcher, writer);
    return { calls, reports, request };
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
