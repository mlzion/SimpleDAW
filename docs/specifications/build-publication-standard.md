# Build publication standard — Workflow 2.0

Owner-authorized recovery, 8 December 2026. Supersedes the universal intermediate-build publication gate; historical evidence remains intact.

## Level 1 — Development
Scoped changes, static checks and targeted tests. Compilation only with separate authorization. Screenshots when useful. Report commit, actual checks and blockers. No permanent package or formal release documentation required.

## Level 2 — Owner evaluation
Authorized Linux AppImage build from a clean exact committed checkout. Record full source SHA, relevant functional tests, outstanding checks and concise owner criteria. Provide downloadable CI artifact and verify availability; temporary artifacts are acceptable. Retain required licenses and corresponding-source access for any distribution; do not relax legal obligations. No mandatory permanent publication, exhaustive regression or independent archive-tree audit at this level. Report unavailable artifacts as blocked delivery, not accepted.

## Level 3 — Formal release
Full regression and owner acceptance of exact build. Publish durable application and corresponding-source archives with required notices and SHA-256 checksums. Independently resolve remote source ref, verify provenance and archive tree including pinned dependencies, download published artifacts and verify checksums. Record version, platform, full SHA, ref, links, tests and outstanding qualification. Tag exact accepted source and independently verify tag. Preserve all accepted history and artifacts. Missing required evidence blocks formal release. Merge only with explicit owner authorization and verify accepted source/build inputs remain unchanged.

## All levels
No compilation or CI dispatch without separate owner authorization. Documentation-only changes do not trigger builds. ChatGPT handles publication review and records; Codex reports engineering results. Linux is active; Windows qualification deferred. Legal distribution obligations apply at every level.

## Approved stabilization transition — 2026-12-18
Feature work uses v0.xx.0, mandatory delta audit v0.xx.1, and approved corrections or resumed work v0.xx.2 onward. Z remains incidental cleanup. v0.33.0 external hosting is suspended; B3-A02-R1 accepted at f7b6968ec7b3d24f9140dbb220326d0dd3b2cc14 (owner 13/13, targeted 5/5). v0.33.1 audit approved and closed for bounded corrections; v0.33.2-stabilization starts from that accepted source, not main. Follow the approved audit at docs/audits/v0.33.1-stabilization.md (repository-relative path). C01 first, C02 next, C07 constraints immediately. Targeted development verification; complete active suite and owner acceptance for release. Existing explicit build and merge authorization, provenance and current-version integrity requirements remain. Historical development project compatibility not required; do not delete user files or presets. This transition supersedes conflicting historical version/status statements.

The [C06 framework patch inventory and verification](../audits/v0.33.2-c06.md) records the pinned build inputs and retained behavior for v0.33.2.
