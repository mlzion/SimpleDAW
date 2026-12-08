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
