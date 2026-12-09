# MX1-B4 — Final integration

B2 and B3 owner accepted. Freeze accepted Mixer/Inspector layout; cosmetic labels deferred. Linux only. No new features.

## B4A — Outstanding regression investigation
A1: investigate mixer_b3 hosted transport/output failure (MX0 run 48173549365; reproduced MX1 run 48379939442). Determine application versus fixture/environment cause with evidence. Preserve assertions and accepted functionality. Correct only established root cause; if uncertain report diagnostics and stop. A2: separately investigate soundfont_application patch activation failure from MX0 (request=4 active=1 failed=0). Same rules. Identify actual registered WF2 test name and verify runtime coverage. Level 1 targeted verification after each correction; no packaging required.

## B4B
Verify routing persistence, undo/redo and export including direct Master gate, FX sends/returns, Drum Master and bus processing. Check transient solo state and existing project compatibility. Add focused tests where coverage missing.

## B4C
Performance and full Linux regression; compare against accepted baseline under comparable conditions. Resolve or explicitly document outstanding failures. Level 2 owner evaluation if application changes require it.

## B4D
Final owner acceptance, authorized merge, release publication and closure. No merge or release without owner authorization.

Codex handles coding/tests; ChatGPT coordinates documentation and hosted verification. No compilation or hosted build without separate authorization. Preserve accepted behavior and existing tests; no unrelated cleanup.
