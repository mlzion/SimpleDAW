# Master Design amendment — Pre-v1.0 Backward Compatibility Policy

Until the official v1.0 release:

- Backward compatibility with previous development builds is not required.
- Project and preset migration utilities are not required.
- Project formats, parameter identifiers, instrument assignments, resource structures and internal architecture may change as necessary.
- Do not introduce or retain compatibility layers solely to support obsolete development formats.
- Identify breaking changes in build delivery notes.
- Verify correct saving, loading and restoration within the current build.
- Preserve accepted source revisions, build archives and historical acceptance records.

This owner-approved policy supersedes earlier requirements to maintain backward compatibility between development builds. It applies immediately to all active and future development work packages, including work on branches that predate the policy.

Beginning with the official v1.0 release, backward compatibility is a formal development requirement.

This amendment takes precedence over conflicting cross-build requirements in the dated [Master Specification](SimpleDAW_Master_Spec_With_Pending.pdf), the dated [Development Phase Plan](SimpleDAW_Development_Phase_Plan_Draft_0_1.pdf) and subsequent work package documents. Current-build project and preset persistence remains part of feature verification. Requirements for supported external file imports and platform support remain in scope.

[Development plan](README.md#pre-v10-backward-compatibility-in-the-development-plan)
