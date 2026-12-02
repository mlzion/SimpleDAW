# WF1A workflow register

WF1A integrates the existing foundations below. WF1A CB1 is owner-accepted. The separately authorized [WF1B W01–W07 scope](testing/wf1b.md) awaits owner live acceptance. W08–W29 remain outside this implementation. The complete WF0 audit and authoritative W01–W29 register have been requested for reconciliation. Existing experimental decisions are available in the [CB2 history](https://github.com/mlzion/SimpleDAW/blob/73b26d79ad2a315eb109f008eb630262b74f4b94/docs/WORKFLOW_IMPROVEMENT_LOG.md).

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

## Authorized WF1B amendments

| WF1B entry | Current owner-approved requirement |
| --- | --- |
| W02 | Draw-mode click insertion and deletion. Reserve Piano Roll double-click and retain unmodified drum double-click for subdivisions. |
| W04 | Common velocity panel click, marquee, drag and navigation gestures in both editor modes. |

The original WF1A entries above retain their historical numbering. The full authoritative W01–W29 register is still required from the owner. [Approved addendum](specifications/musical-editor-mouse-interaction.md)
