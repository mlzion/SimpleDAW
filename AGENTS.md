# SimpleDAW repository instructions — Workflow 2.0

## Authority and roles
Read Project Status and the relevant Master Design sections before work. Current owner-approved decisions govern; stop for unresolved functional ambiguity. Owner sets goals, tests live builds and approves acceptance. ChatGPT owns specifications, documentation, GitHub administration, reviews, artifact retrieval and authorized closure. Codex owns scoped engineering, targeted tests, commits and concise results; do not assign routine administration to Codex. GitHub Actions owns authorized compilation, tests and packaging.

## Engineering
Start each phase from accepted main on a dedicated feature branch. Keep changes scoped; preserve approved behavior and historical work. Separate administrative commits from application changes. Assignments specify objective, scope, deliverable, restrictions and stop condition. Active-work targets: investigation 5–10 min, minor GUI 10–15, correction 10–20, integration 20–30; complex work separately authorized. Targets are not guaranteed limits. After one unsuccessful corrective attempt stop and report. Report actual tests, commit, blockers and remaining work; do not claim unrun tests passed. Prefer functional GUI tests and owner visual review.

## Verification and CI
Follow [three verification levels](docs/specifications/build-publication-standard.md). Linux x86-64 is the active platform; Windows support is preserved for future qualification. Compilation and workflow dispatch require separate owner authorization. PR creation, documentation edits and pushes are not build authorization. No automatic corrective cycles. ChatGPT reviews results independently.

## Compatibility and closure
Pre-v1.0 backward compatibility is not required; current-version save/load/restoration is mandatory. Identify breaking changes. Each major phase advances version; corrections retain version with CB designation. Owner approves scope changes. Formal closure requires exact accepted build, durable evidence and explicit merge authorization. Main represents latest accepted application; verify integration preserves accepted source and build inputs. Do not force-push or integrate unfinished work. Preserve accepted tags and packages. Start subsequent phases from updated main.
