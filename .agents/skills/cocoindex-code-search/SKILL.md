---
name: cocoindex-code-search
description: Optional conceptual code search with a pinned local index and exact source verification.
metadata:
  origin: adapted from strmt7/VulnerabilityScreener .agents/skills/cocoindex-code-search/SKILL.md
---

# CocoIndex Code Search

CocoIndex is optional. Use direct source reads, `git grep` or `rg` at any
scope. An index can suggest matches for broad or fuzzy queries; it is a
development aid, never scanner runtime or training data.

1. If choosing CocoIndex, follow the `AGENTS.md` reading map. Set up with
   `<python> tools/cocoindex_agent_search.py install`; create or refresh the
   index with `index` when its inputs change. First indexing may download the
   local embedding model and take minutes.
2. Run `<python> tools/cocoindex_agent_search.py search --limit 5 "question"`.
   Stale source/configuration is refused; refresh before searching. Success
   records a per-checkout source/config/query-hash receipt. Installation and an
   index marker never prove actual use or complete review.
3. Confirm candidates with exact `rg -n` and source reads. Rankings are hints,
   not proof of correctness or completeness. For a miss, use bounded `rg -l`
   and refine once. Never edit from a semantic hit alone.
4. Use exact `--path` filters; wildcard filters are rejected by this wrapper's
   exact-path contract.
5. Report failures. Continue with exact search and direct reads if the index
   is unavailable; do not report those as a semantic search.

State stays in a computed external user cache; `AGENT_CODE_HOME` may specify an
absolute override. The wrapper disables telemetry and uses CPU embeddings,
preserving HIP capacity. Do not rebuild a large index without relevant changes.

Never overwrite another repository's `cocoindex-code` MCP registration or
interfere with its state. The portable CLI is independent of shared registration.
To read only this skill and its policy, use
`tools/agent_context.py startup --only cocoindex-code-search`. Verify matches in source.
