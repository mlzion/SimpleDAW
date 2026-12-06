# WF5C6B1 accepted baseline recovery

| Identity | Git object |
| --- | --- |
| Original owner-accepted application | `95f3420c7c0ac55c043f542da295f6d71fbba132` |
| Published comparison parent | `65dcd6f79a969970893e7d0289f2df8c44fa3ee8` |
| Owner-authorized replacement commit | `714f0eae2f83b7c763a93a086db5a06e93db4171` |
| Replacement application tree | `6d4abb6a7217bd4f4995c60a6fa1ae04d2538f00` |

The retained workspace, local refs and unreachable objects contained no original commit. GitHub returned no object for its SHA and refused a direct fetch. The owner authorized reconstruction from the corresponding-source archive. The recovery branch remains at the archive-equivalent replacement commit. [Recovery draft](https://github.com/mlzion/SimpleDAW/pull/49)

The accepted pilot ZIP, AppImage and corresponding-source archive match the published SHA-256 values. Exporting the replacement with `git archive` matched all 254 application entries by relative path, SHA-256 content or symlink target, and Git executable bit. The archive includes JUCE `19edd538429c93d277bf95b55aaa7e3eb545f951` and Tracktion `0a5f4e6a5f53d09c89b414a44386a12df7fa1ec6` as recorded in SOURCE-REVISIONS.txt. The recovered tree has 41 additions and 13 modifications relative to the published comparison parent. The complete diff lists all 54 paths and includes the accepted RAT engine, vendor headers and notices, editor and registration wiring, regression test and acceptance-era records. [Complete comparison](https://github.com/mlzion/SimpleDAW/compare/65dcd6f79a969970893e7d0289f2df8c44fa3ee8...714f0eae2f83b7c763a93a086db5a06e93db4171) · [Original acceptance](wf5c6b1-rat-pilot.md)

A clean Debian 13 x86-64 build used GCC 14.2, Release `-O1 -DNDEBUG -march=x86-64 -mtune=generic`, the archived dependency trees, and the existing Xvfb CTest suite. The first run passed 23/24 including RAT. The hosted transport check observed 753 callbacks against 751 expected, reproducing the recorded discrepancy. The unchanged test passed on immediate isolated retry. The original AppImage passed its correction test in the same environment. A second complete run passed 24/24 in 69.36 seconds. No application source or assertions were adjusted. The known count-in discrepancy remains monitored. These are hosted results.

## Owner-approved publication gate — 6 December 2026

**Original delivery publication status: BLOCKED — NOT READY FOR OWNER ACCEPTANCE.** This status records the publication gap. Historical WF5C6B1 owner acceptance on R01–R10 remains recorded.

- **Original build:** SimpleDAW v0.26.4, Linux x86_64 WF5C6B1 RAT Pilot. GitHub's Git commit API returned 404 for `95f3420c7c0ac55c043f542da295f6d71fbba132` on 6 December 2026. A persistent ref and acceptance tag pointing to the original object remain unverified. [Original commit URL](https://github.com/mlzion/SimpleDAW/commit/95f3420c7c0ac55c043f542da295f6d71fbba132)
- **Recovered source:** Separate GitHub API reads resolved `refs/heads/recovery/wf5c6b1-accepted-source` to `714f0eae2f83b7c763a93a086db5a06e93db4171` and retrieved that commit and its tree. It is the owner-authorized, archive-equivalent development baseline. The original AppImage identifies the original SHA. Keep the two identities in the recovery and delivery records. [Recovered commit](https://github.com/mlzion/SimpleDAW/commit/714f0eae2f83b7c763a93a086db5a06e93db4171) · [Published recovery branch](https://github.com/mlzion/SimpleDAW/tree/recovery/wf5c6b1-accepted-source)
- **Preserved artifacts and checks:** The recovery evidence above records the previously verified ZIP, AppImage and source checksums and the hosted regression results. Retain these artifacts and their historical acceptance checklist. [Checksums and acceptance](wf5c6b1-rat-pilot.md#final-owner-acceptance--r01r10-pass) · [Accepted ZIP](https://raw.githubusercontent.com/mlzion/SimpleDAW/120d96b986e777e621c5e3e90173750da6b3affe/SimpleDAW-v0.26.4-Linux-x86_64-WF5C6B1-RAT-Pilot.zip)

If the original object is recovered, publish and independently verify that exact commit and its persistent acceptance tag. Any new recovery or WF3B acceptance build requires its own GitHub source, package provenance, durable downloads, SHA-256 verification and complete delivery report. [Mandatory Build Publication Standard](../specifications/build-publication-standard.md)
