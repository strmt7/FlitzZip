# Developer Guide

Start with [CONTRIBUTING.md](../../CONTRIBUTING.md), then load the guide for the
affected component. End-user documentation is indexed [one level up](../README.md).

| Work | Canonical guide |
| --- | --- |
| Set up, build and run | [Building FlitzZip](building.md), [ROCm configuration](../rocm-toolchain.md) |
| Select and run checks | [Targeted verification](../targeted-verification.md), [test investigation](../debugging-strategy.md) |
| Design tests and review gaps | [Coverage acceptance and meaningful tests](../code-coverage.md), [HIP device measurement](hip-device-coverage.md) |
| Change archive behavior | [Format support](../archive-format-support.md), [native specification](../native-flzip-format.md), [stream contracts](../compatibility-stream-contracts.md) |
| Find current release status and implement the next step | [Published evidence, ordered work and acceptance checks](release-implementation-plan.md) |
| Plan and qualify archive workflows | [Archive workflow roadmap](archive-workflow-roadmap.md), [archive qualification records](archive-qualification.md) |
| Change GUI behavior | [Design](../design.md), [product behavior](../product-behavior-audit.md) |
| Refactor or learn from a defect | [Refactoring governance](../refactoring-governance.md), [engineering learning loop](../engineering-learning-loop.md) |
| Measure performance | [Benchmark index](../benchmarks/README.md), [comparison methodology](../comparative-benchmark-methodology.md), [CPU recovery and compression results](competitive-performance.md), [CPU architecture experiments](cpu-candidate-research.md), [literal and structure-aware peers](literal-column-research.md), [palette research](palette-candidate-research.md), [actual research archives](scratch-archive-research.md), [unified portfolio](portfolio-candidate-research.md), [digit-marker research](marker-candidate-research.md), [general text trials](text-candidate-research.md), [maximum-ratio research](maximum-ratio-research.md), [structured profile promotion](structured-profile-promotion.md), [packed-member research and native results](grouped-member-research.md), [compact-index research](compact-index-research.md), [bounded history research](versioned-member-research.md), [research results](../benchmark-research.md) |
| Review source and dependencies | [Security scanning](../security-code-scanning.md), [source remediation](../security-source-remediation-redesign.md) |
| Qualify a release | [Release process](../release.md), [candidate scope](../beta-readiness.md), [implementation plan](https://github.com/strmt7/FlitzZip/blob/main/IMPLEMENTATION_PLAN.md), [work package criteria](work-package-criteria.md) |
| Change saved preferences or upgrade behavior | [Persistence and upgrade compatibility](persistence-and-upgrades.md) |
| Use development research tools | [Crawl4AI](../crawl4ai.md), [context and code search](../development-context.md), [MCP](https://github.com/strmt7/FlitzZip/blob/main/mcp/README.md) |
| Check provenance and obligations | [Third-party software](../third-party.md), [benchmark permissions](../benchmark-permissions.md) |

AI agents follow [AGENTS.md](https://github.com/strmt7/FlitzZip/blob/main/AGENTS.md) and its scoped reading map. The
[operating guide](../agent-operating-guide.md) owns repository rules; domain
guides own the procedures linked above. Keep each command or requirement in
its canonical guide and link to it from entry points.

Current guidance, specifications and maintained benchmark evidence belong in
the published tree. Chronological progress reports, abandoned experiments and
raw host logs belong in ignored local artifacts; Git retains earlier published
revisions. Active security review evidence, license notices and regression
fixtures remain available to their consumers.
