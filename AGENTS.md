# SimpleDAW repository instructions

## Start of every task

- Read `AGENTS.md`, [Project Status](PROJECT_STATUS.md), and the relevant [Master Design](docs/specifications/README.md) sections. Use the status document to locate the current implementation branch and its technical documentation.
- Review recent commits and relevant pull requests when more context is needed. Check which changes are merged, open for review, or present only on a branch. Use repository evidence and current task instructions as the source of truth.

## Development and review

- Follow the existing architecture, approved design decisions, and development conventions. Get authorization before changing previously approved functionality.
- Work on a feature branch and submit a pull request for review. Use a dedicated branch for documentation-only work. Keep changes scoped to the assignment, and respect active development branches.
- Keep project documentation current. Clearly distinguish completed and merged work, work in progress, planned work, and functionality awaiting verification. Claim a test result only when the test actually ran. Identify the build or environment and link the result when available.

## Mandatory clarification and CI gate

- **Before implementation and before requesting CI**, read all relevant specifications and task sheets, inspect affected code, and identify missing, conflicting, or ambiguous user-visible behavior, units, increments, edge cases, and acceptance criteria. Present a concise consolidated set of questions to the user; do not invent decisions. If there are no questions, explicitly report "Clarification checkpoint: clear" with a short summary of assumptions.
- Wait for the user's decisions when questions exist. Update the authoritative specification/task sheet on the appropriate branch and incorporate the decisions **before** requesting the Windows CI build. If an ambiguity appears during coding, stop and ask before proceeding with that affected behavior.
- Perform available local/static/automated checks first. The Windows CI build is a **deliberate, separately authorized step**, after the clarification gate and code readiness review. Do not trigger workflow_dispatch without the user's approval. Opening a PR is not approval to run CI.
- Documentation-only changes should not trigger Windows compilation. Record skipped/not-run tests accurately; never describe a test as passed unless it ran.
- When ready, ask the user to approve a CI run on the intended branch, then invoke the manually dispatched Windows x64 workflow. Report the exact run and artifact. A new run after minor changes should be justified rather than automatic.
- Keep implementation PRs unmerged until the user completes live acceptance and explicitly approves merging.
- Always publish owner acceptance bundles and checksums on GitHub and provide direct, verified download links in the handoff and acceptance record. Use a dedicated downloads branch or another durable GitHub location. Follow the [Mandatory Build Publication Standard](docs/specifications/build-publication-standard.md) for exact source verification, delivery contents and acceptance tags.

## End of every development assignment

1. Update `PROJECT_STATUS.md` with relevant changes and record important architecture or design decisions.
2. Record tests that actually ran and their outcomes. Update outstanding issues, untested functionality, and remaining work.
3. Include the status update and any relevant documentation changes in the assignment's pull request. Keep the status concise and link to specifications for technical detail.

## Pre-v1.0 project compatibility

Backward compatibility between pre-v1.0 development versions is not required. Obsolete compatibility layers and unnecessary migrations should not constrain development. Current-version saving, loading and restoration remain mandatory. Identify breaking changes in delivery notes. Formal compatibility requirements begin with the published v1.0.

## Phase versioning and closure

Each major development phase advances the application version. Corrections retain that version and receive a CB designation. Record phase scope, dependencies and acceptance criteria in the [Master Development Roadmap](docs/MASTER_DEVELOPMENT_ROADMAP.md). Put proposed features in the backlog and obtain approval before expanding a phase. Close a phase only after the owner accepts the exact delivered build and the status, registers and acceptance record reflect the result. Preserve accepted source, packages, checksums and evidence on GitHub.

## Mandatory mainline integration at phase closure

Effective with v0.26.4 (owner decision 2026-12-06), `main` must represent the latest formally accepted application and its authoritative documentation. Owner acceptance and explicit closure/merge authorization require integration of the accepted implementation and documentation into `main` before starting the next development phase. Audit ancestry and outstanding PR dependencies; preserve accepted commits, artifacts, tags and historical evidence. Use reviewed PRs, verify the resulting application tree against the exact accepted source, and record the mainline commit and release tag. If integration changes application behavior or build inputs, stop and obtain appropriate verification and owner acceptance before merging; CI authorization remains separate. Do not force-push or integrate unaccepted experiments or unrelated work. Start subsequent phases from updated `main`. Update Project Status and reconcile superseded PRs without losing their history.
