"use strict";

const fs = require("node:fs/promises");

const MAX_RESPONSE_BYTES = 64 * 1024;
const SCAN_SCOPE = "greenbone-scan-only-v1";
const SCAN_KEYS = new Set([
    "configuration_scope", "greenbone_host", "greenbone_username", "greenbone_password", "greenbone_target",
    "greenbone_port", "greenbone_max_minutes", "greenbone_delete_task", "greenbone_scan_config_id",
    "greenbone_scanner_id", "greenbone_port_list_id",
]);

// Purpose: Identify diagnostics that contain only fixed field names, never broker values.
// Inputs: A locally constructed diagnostic. Outputs: A safe configuration error.
class ConfigurationError extends Error {}

// Purpose: Decode bounded broker configuration without coercing compound objects or control characters.
// Inputs: A parsed, untrusted JSON value. Outputs: Validated single-line fields or a value-free error.
function parseConfiguration(config) {
    if (config === null || typeof config !== "object" || Array.isArray(config)) {
        throw new ConfigurationError("Greenbone broker response must be a JSON object");
    }
    const get = (name, fallback = "") => {
        const raw = config[name] ?? fallback;
        if (!["string", "number", "boolean"].includes(typeof raw)) {
            throw new ConfigurationError(`Greenbone broker field ${name} must be scalar`);
        }
        const value = String(raw);
        if (value.length > 4096 || /[\0\r\n]/u.test(value)) {
            throw new ConfigurationError(`Greenbone broker field ${name} must be bounded and single-line`);
        }
        return value;
    };
    const values = {
        host: get("greenbone_host"),
        username: get("greenbone_username"),
        password: get("greenbone_password"),
        target: get("greenbone_target"),
        port: get("greenbone_port", "9390"),
        max_minutes: get("greenbone_max_minutes", "180"),
        delete_task: get("greenbone_delete_task", "true"),
        scan_config_id: get("greenbone_scan_config_id", "daba56c8-73ec-11df-a475-002264764cea"),
        scanner_id: get("greenbone_scanner_id", "08b69003-5fc2-4037-a479-93b440211c73"),
        port_list_id: get("greenbone_port_list_id"),
        vulnetix_org_id: get("vulnetix_org_id"),
        vulnetix_api_key: get("vulnetix_api_key"),
    };
    const missing = ["host", "username", "password", "target", "vulnetix_org_id", "vulnetix_api_key"]
        .filter((key) => !values[key]);
    if (missing.length !== 0) {
        throw new ConfigurationError(`Greenbone broker omitted required fields: ${missing.join(", ")}`);
    }
    if (!/^[0-9a-f]{8}(?:-[0-9a-f]{4}){3}-[0-9a-f]{12}$/iu.test(values.vulnetix_org_id)) {
        throw new ConfigurationError("Greenbone broker field vulnetix_org_id must be a UUID");
    }
    if (typeof config.vulnetix_api_key !== "string" || !/^[0-9a-f]+$/iu.test(values.vulnetix_api_key) ||
        values.vulnetix_api_key.length % 2 !== 0) {
        throw new ConfigurationError("Greenbone broker field vulnetix_api_key must be a hexadecimal digest");
    }
    return values;
}

// The distinct scan-only contract does not read or require retired supplier
// fields. A legacy or ambiguous response is refused, never retried or adapted.
function parseScanConfiguration(config) {
    if (config === null || typeof config !== "object" || Array.isArray(config) ||
        !Object.hasOwn(config, "configuration_scope") || config.configuration_scope !== SCAN_SCOPE ||
        Object.keys(config).some((key) => !SCAN_KEYS.has(key))) {
        throw new ConfigurationError("Greenbone scan-only broker response has an invalid field roster or scope");
    }
    const get = (name, fallback = "") => {
        const raw = Object.hasOwn(config, name) ? config[name] ?? fallback : fallback;
        if (!["string", "number", "boolean"].includes(typeof raw) ||
            typeof raw === "number" && !Number.isFinite(raw)) {
            throw new ConfigurationError(`Greenbone broker field ${name} must be scalar`);
        }
        const value = String(raw);
        if (value.length > 4096 || /[\0\r\n\uD800-\uDFFF]/u.test(value)) {
            throw new ConfigurationError(`Greenbone broker field ${name} must be bounded and single-line`);
        }
        return value;
    };
    const values = {
        host: get("greenbone_host"),
        username: get("greenbone_username"),
        password: get("greenbone_password"),
        target: get("greenbone_target"),
        port: get("greenbone_port", "9390"),
        max_minutes: get("greenbone_max_minutes", "180"),
        delete_task: get("greenbone_delete_task", "true"),
        scan_config_id: get("greenbone_scan_config_id", "daba56c8-73ec-11df-a475-002264764cea"),
        scanner_id: get("greenbone_scanner_id", "08b69003-5fc2-4037-a479-93b440211c73"),
        port_list_id: get("greenbone_port_list_id"),
    };
    const missing = ["host", "username", "password", "target"].filter((key) => !values[key]);
    if (missing.length !== 0) {
        throw new ConfigurationError(`Greenbone broker omitted required fields: ${missing.join(", ")}`);
    }
    return values;
}

// Strict flat JSON subset for the scan-only response, no duplicate keys or
// compound values. Reject any unknown key before decoding its value. The
// fixed readConfiguration byte ceiling bounds all input and token storage.
function parseFlatScanJSON(text) {
    let cursor = 0;
    const out = Object.create(null);
    const invalid = () => { throw new ConfigurationError("Greenbone scan-only broker returned invalid flat JSON"); };
    const space = () => { while (/[ \t\r\n]/u.test(text[cursor] || "")) cursor++; };
    const take = (char) => { space(); if (text[cursor++] !== char) invalid(); };
    const stringToken = (cap) => {
        space();
        const begin = cursor;
        if (text[cursor++] !== '"') invalid();
        while (cursor < text.length && cursor - begin < cap) {
            const char = text[cursor++];
            if (char === '"') return JSON.parse(text.slice(begin, cursor));
            if (char === "\\") {
                if (cursor >= text.length) invalid();
                cursor++;
            }
        }
        invalid();
    };
    take("{");
    space();
    if (text[cursor] === "}") cursor++;
    else for (;;) {
        const key = stringToken(128);
        if (!SCAN_KEYS.has(key) || Object.hasOwn(out, key)) invalid();
        take(":");
        space();
        if (text[cursor] === '"') out[key] = stringToken(6 * 4096 + 2);
        else {
            const begin = cursor;
            while (cursor < text.length && !/[ \t\r\n,}]/u.test(text[cursor]) && cursor - begin <= 64) cursor++;
            const token = text.slice(begin, cursor);
            if (token.length > 64 || !/^(?:true|false|null|-?(?:0|[1-9][0-9]*)(?:\.[0-9]+)?(?:[eE][+-]?[0-9]+)?)$/u.test(token)) {
                invalid();
            }
            const value = JSON.parse(token);
            if (typeof value === "number" && !Number.isFinite(value)) invalid();
            out[key] = value;
        }
        space();
        if (text[cursor] === "}") { cursor++; break; }
        take(",");
    }
    space();
    if (cursor !== text.length) invalid();
    return out;
}

// Purpose: Bound response allocation before parsing private broker data.
// Inputs: A successful Fetch response. Outputs: Parsed JSON or a value-free diagnostic; cancels excess input.
async function readConfiguration(response, scanOnly = false) {
    if (!response.ok || response.body === null) {
        throw new ConfigurationError("Greenbone broker rejected the configuration request");
    }
    const reader = response.body.getReader();
    const chunks = [];
    let size = 0;
    try {
        for (;;) {
            const next = await reader.read();
            if (next.done) break;
            size += next.value.byteLength;
            if (size > MAX_RESPONSE_BYTES) {
                throw new ConfigurationError("Greenbone broker response exceeds the configuration limit");
            }
            chunks.push(next.value);
        }
        const text = new TextDecoder("utf-8", { fatal: true }).decode(Buffer.concat(chunks));
        return scanOnly ? parseFlatScanJSON(text) : JSON.parse(text);
    } catch (error) {
        if (error instanceof ConfigurationError) throw error;
        throw new ConfigurationError("Greenbone broker returned unreadable configuration JSON");
    } finally {
        await reader.cancel().catch(() => {});
        reader.releaseLock();
    }
}

// Purpose: Resolve broker-authorized settings using official Actions token, masking, and output APIs.
// Inputs: Actions core plus injectable environment/Fetch/report writer for offline tests.
// Outputs: Masks all values before exposing step outputs; reports fixed diagnostics and fails closed on errors.
async function resolveConfigForScope(core, environment, fetcher, writer, scanOnly) {
    try {
        const providerText = environment.GREENBONE_SECRET_PROVIDER_URL || "";
        if (!providerText) {
            throw new ConfigurationError("GREENBONE_SECRET_PROVIDER_URL repository variable is required");
        }
        const provider = new URL(providerText);
        const audience = environment.GREENBONE_SECRET_PROVIDER_AUDIENCE || "flitzzip-openvas";
        const targetRequest = environment.GREENBONE_TARGET_INPUT || "";
        if (provider.protocol !== "https:" || provider.username || provider.password || provider.hash ||
            [providerText, audience, targetRequest].some((value) => value.length > 4096 || /[\0\r\n]/u.test(value))) {
            throw new ConfigurationError("Greenbone broker routing must use HTTPS and bounded single-line values");
        }
        const token = await core.getIDToken(audience);
        const response = await fetcher(provider, {
            method: "POST",
            redirect: "error",
            signal: AbortSignal.timeout(30000),
            headers: { Authorization: `Bearer ${token}`, "Content-Type": "application/json" },
            body: JSON.stringify({
                repository: environment.GITHUB_REPOSITORY,
                workflow: environment.GITHUB_WORKFLOW,
                ref: environment.GITHUB_REF,
                sha: environment.GITHUB_SHA,
                run_id: environment.GITHUB_RUN_ID,
                event_name: environment.GITHUB_EVENT_NAME,
                target_input: targetRequest,
                ...(scanOnly ? { configuration_scope: SCAN_SCOPE } : {}),
            }),
        });
        const config = await readConfiguration(response, scanOnly);
        const values = scanOnly ? parseScanConfiguration(config) : parseConfiguration(config);
        for (const value of Object.values(values)) {
            if (value) core.setSecret(value);
        }
        for (const [key, value] of Object.entries(values)) core.setOutput(key, value);
    } catch (error) {
        const message = error instanceof ConfigurationError ? error.message : "Greenbone configuration request failed";
        try {
            await writer.mkdir("reports/openvas", { recursive: true });
            await writer.writeFile("reports/openvas/openvas-configuration-missing.json", JSON.stringify({
                tool: "Greenbone/OpenVAS", status: "configuration-invalid", message,
            }, null, 2), { encoding: "utf-8" });
        } catch {
            // Filesystem exceptions can contain private host paths; the original failure remains authoritative.
        }
        core.setFailed(message);
    }
}

// Preserve the historic full broker contract for existing inert controls.
// The maintained live workflow selects only the separately scoped request.
async function resolveConfig(core, environment = process.env, fetcher = globalThis.fetch, writer = fs) {
    return resolveConfigForScope(core, environment, fetcher, writer, false);
}

async function resolveScanConfig(core, environment = process.env, fetcher = globalThis.fetch, writer = fs) {
    return resolveConfigForScope(core, environment, fetcher, writer, true);
}

module.exports = { parseConfiguration, parseScanConfiguration, readConfiguration, resolveConfig, resolveScanConfig };
