# WF1A workflow register

WF1A integrates the existing foundations below. WF1A CB1 is owner-accepted. The separately authorized [WF1B W01–W07 scope](testing/wf1b.md) is owner-accepted on CB1 build `63e0d7e`. W08–W29 were outside the WF1B implementation. The complete WF0 audit and authoritative W01–W29 register have been requested for reconciliation. Existing experimental decisions are available in the [CB2 history](https://github.com/mlzion/SimpleDAW/blob/73b26d79ad2a315eb109f008eb630262b74f4b94/docs/WORKFLOW_IMPROVEMENT_LOG.md).

| ID | Existing baseline carried into WF1A | Status |
| --- | --- | --- |
| W01 | Piano Roll reveals edited Timeline row | Existing experimental implementation integrated |
| W02 | Master Drum Track placement and lane protection | Existing behavior retained |
| W03 | Ruler edit cursor and time-window gestures | Existing direct implementation and v0.26.3 F07 isolation integrated |
| W04 | Timeline snap choices, 1 Bar default | Existing grid carried into the permanent snap selector |
| W05 | Compact Track List titles and hidden input badges | Existing experimental presentation integrated |
| W06 | Direct editing and wheel gestures; permanent Size group replaced | Existing v0.26.3 gesture implementation integrated with permanent UAT |
| W07–W29 | Source register unavailable in the repository | Deferred. Restore authoritative entries when available. |

[WF1A design reconciliation and owner acceptance](testing/wf1a-integration.md)

## Accepted WF1B workflow register

| WF1B entry | Owner-accepted behavior | Status |
| --- | --- | --- |
| W01 | Remembered drum hit velocity | Accepted |
| W02 | Draw-mode event insertion and deletion and drum subdivision access | Accepted |
| W03 | Exclusive track and clip editing focus, selection indication and contextual parent outlines | Accepted with final visual conventions |
| W04 | Common velocity panel selection, drag and navigation gestures | Accepted |
| W05 | Fit time window to selected clips | Accepted |
| W06 | Active ruler control highlighting | Accepted |
| W07 | Drum Pattern Editor arrangement reveal and restoration | Accepted |

The original WF1A entries above retain their historical numbering. The full authoritative W01–W29 register is still required from the owner. [Mouse standard](specifications/musical-editor-mouse-interaction.md) · [W03 Master Design](specifications/wf1b-w03-editing-focus.md)

## WF2 workflow register

The owner recorded 33/35 PASS on `f2cd4da` and accepted both W11 and W15 on CB1 build `55e2c9d`. W08–W16 and the WF2 scope amendments are accepted. [Acceptance closeout](testing/wf2.md#wf2-cb1-acceptance-closeout)

| IDs | Owner-authorized scope |
| --- | --- |
| W08–W10 | Remove redundant arm menu commands, consolidate Options into Settings, and place Help last. |
| W11–W12 | Offer instruments and effects through the Track Inspector. |
| W13–W14 | Add Track List creation buttons and use focused insertion anchors. |
| W15 | Toggle selected tracks, selected clip parents or all resizable tracks if selection is empty. Mixed groups maximize first. Drum lanes stay at MIN. The control remains at the far-left bottom. |
| W16 | Reset eligible owned parameters to their existing defaults. |

[WF2 specification](specifications/wf2-interface-cleanup.md) · [Per-item verification and owner checklist](testing/wf2.md)

WF2-RP01 adds the owner-approved six-entry Recent Projects menu. Default folder preferences and the user drum library move into WF2 from WF4. SoundFont rendering, chooser integration and the instrument interface are deferred to WF3. Automatic project folder creation and media management await WF4 authorization. The W01–W29 numbering is unchanged. [Scope amendments](specifications/wf2-interface-cleanup.md#wf2-rp01-recent-projects)

## WF4 workflow register

The authorized W21–W32 register assigns work to WF4A through WF4D. It records implementation, the retained Move controls, and owner acceptance coverage. The historical WF0 register recovery remains outstanding. [WF4 requirements](specifications/wf4-transport-project-gui.md#approved-requirements-and-implementation) · [Verification](testing/wf4.md)

### WF4 owner acceptance closeout

The owner accepted `e7ec4ca` with W22–W32 passing. W26 passed and the secondary SSD mounting issue is external to SimpleDAW. W21 correction is deferred with owner approval. All new playback begins at the edit cursor, regardless of Loop status or cursor position. W24 passed functionally and its engine-timed count-in handoff improvement carries forward. Windows integration, platform qualification, WF3 scope and the existing deferred features remain open. [Acceptance record](testing/wf4.md) · [Next WF phase](https://github.com/mlzion/SimpleDAW/blob/979560c/docs/specifications/README.md#next-wf-phase)

## WF5B TC1 transport correction

CB1 passed 10/11 live checks on `ec7a0e5`. REG03 was the punch start exception. TC1 passed 11/11 on Linux, closing W21, W24 and REG03 and completing CB1 acceptance. WF3 and other outstanding work carry forward. [CB1 acceptance](testing/wf5b-batch1-cb1.md) · [TC1](testing/wf5b-tc1.md)

## WF3B workflow register

| Workflow | Decision |
| --- | --- |
| SoundFont Player and hybrid MIDI routing | Owner approved. The owner-authorized replacement baseline passed source verification and hosted regressions. The Linux owner acceptance build uses that replacement and passed the hosted regression suite. The intermittent hosted count-in item remains open. |
| MIDI performance recording and playback | Preserve supported events with the clip. Separate message retention tests from patch response tests. |
| Performance editing | Defer controller overdub, independent re-recording, Piano Roll performance lanes and manual controller editing. |
| Parameter automation | Future DAW automation is track-owned. MIDI performance is clip-owned. |
| ChordMidi | Defer the musical logic port to an instrument-independent Piano Roll tool. Its generated notes are standard editable MIDI. The browser audio engine stays outside the port. |
| DAW-wide MIDI Learn and VST3 | Deferred. |

[Approved WF3B design](specifications/wf3-soundfont-player.md#wf3b-approved-production-design) [Published Linux acceptance record](testing/wf3b-soundfont-player.md)

## WF3B CB1 and WF3C

| Workflow | Status |
| --- | --- |
| WF3B CB1 | Initial owner acceptance suspended. Retest the corrected Inspector, synthesis adjustments, stereo meters, automatic patch selection, Stop, views and titlebar. |
| WF3C MIDI Performance and Expression Editing | Design direction approved. Schedule after WF3B acceptance and before VST3 hosting. Recording and aftertouch details require further approval. |

[CB1 owner retest](testing/wf3b-cb1.md) · [Development plan](tasks/wf3-development-plan.md)

## WF3B CB2 and subsequent refinement

| Work package | Decision |
| --- | --- |
| WF3B CB2 | CB1 owner accepted R02–R05 and R07, with R01 and R06 partial. Retest the corrected layout and editor routing and complete SF01–SF11. |
| Four Oscillator | WF3B is accepted. v0.26.5 has [A01 design decisions](specifications/v0.26.5-4osc-a01.md) and an [A02 source review](4osc/a02-technical-investigation.md). Implementation awaits explicit authorization after owner and design reviewer review. |
| WF3C and VST3 | Schedule Expression editing after the synth, followed by instrument and effect hosting with plugin editor integration. |
| SoundFont percussion collection | Approved future workspace extraction and separate resource package after instrument development and VST3 integration. |

[CB2](testing/wf3b-cb2.md) · [Master Design](specifications/wf3-soundfont-player.md#updated-development-sequence)

## WF3B CB3

The owner passed CB2 R01–R07 in functional retest and used the SoundFont Player, amplifiers and effects together in a recording. CB3 tracks R08 category retention and owner-approved dynamic loading. The physical-device and hosted count-in qualification items remain open. [CB3 retest](testing/wf3b-cb3.md)

## Formal closure and register authority

CB3 closed WF3B and v0.26.4 with 65 PASS, 0 FAIL and C10 aftertouch UNVERIFIED. The [formal acceptance](acceptance/v0.26.4-wf3b-cb3.md) holds the binding owner result. This workflow log preserves historical identifiers and phases. Use the [Feature Register](FEATURE_REGISTER.md) for current status and the [Technical Issue Register](TECHNICAL_ISSUE_REGISTER.md) for unresolved qualification and missing WF0 provenance.
