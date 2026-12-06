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
