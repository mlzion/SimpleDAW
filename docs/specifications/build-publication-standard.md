# Mandatory Build Publication Standard

**Owner-approved and effective immediately, 6 December 2026.** This Master Design amendment governs every SimpleDAW build presented for owner acceptance in subsequent development phases, corrective builds and platform deliveries. The historical Master Specification and phase-plan PDFs remain reference documents.

## Before presenting a build for owner acceptance

1. Commit all source changes used to produce the build. Build and package from a clean checkout of that exact commit and record its full SHA in the build provenance.
2. Push the exact source commit to the SimpleDAW GitHub repository.
3. Establish a persistent GitHub branch or tag referencing the exact commit. Keep the commit reachable for the life of the delivery.
4. Independently verify publication after the push. Use a fresh fetch or a separate GitHub read to resolve the remote ref and retrieve the full commit SHA. Record the command or API evidence, result and ref. A local Git object or a successful push message alone is insufficient.
5. Verify that the delivered application was built from that commit using build and package provenance. Check that the corresponding-source archive identifies the same commit and matches its source tree, including any required pinned dependencies. A matching version or filename alone is insufficient.
6. Publish the downloadable ZIP through a durable GitHub location, such as a release asset or a commit-pinned download on a retained branch. Include the application and corresponding source, or provide a durable GitHub download for each.
7. Download the published artifacts from their delivery URLs and verify availability and SHA-256 against the recorded values. Report SHA-256 for the ZIP, packaged application and corresponding-source archive.

## Delivery report

Include each field for every delivery. For a blocked delivery, identify any unavailable evidence and the check that failed.

- Application version and build identifier, including the delivered platform.
- Full Git commit SHA and clickable GitHub commit link.
- Published branch or tag.
- Direct GitHub ZIP download link and any separate application or source archive download links.
- SHA-256 for each required artifact.
- Independent source publication verification result and evidence that the application and archive correspond to the published commit.
- Tests actually run and their results, including outstanding checks, and the owner acceptance checklist for that build.

## Acceptance and preservation

After owner acceptance, create and push a persistent Git tag pointing to the exact commit that produced the accepted build. Verify it resolves to that commit on GitHub and record it with the acceptance results. Preserve the accepted application and corresponding-source archives, their checksums and the acceptance record in durable storage. Temporary Codex workspaces and expiring CI artifacts cannot be the sole means of preservation. Do not delete or rewrite accepted Git history or remove or retarget accepted tags. Preserve previous accepted baselines throughout subsequent development.

## Mandatory delivery gate

If any publication or verification requirement fails or is unverified, report **BLOCKED — NOT READY FOR OWNER ACCEPTANCE** and withhold the build from owner acceptance. Successful ZIP publication alone does not constitute successful source publication. The existing authorization rules for CI and live acceptance apply.
