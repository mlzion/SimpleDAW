# WF3B SoundFont libraries

Install these libraries once under the configured **SoundFonts** resource folder. The application and its updates use that folder. The AppImage and corresponding-source ZIP contain no SF2 files.

| Auditioned library | Acquisition and distribution |
| --- | --- |
| FluidR3 GM, Debian 3.1-5.3 | Download the Debian GM package. Extract `usr/share/sounds/sf2/FluidR3_GM.sf2`. The author released the bank under MIT. Retain the package copyright notice and credits when redistributing it. [Pinned package](https://deb.debian.org/debian/pool/main/f/fluid-soundfont/fluid-soundfont-gm_3.1-5.3_all.deb) |
| GeneralUser GS 2.0.3 | Get the exact bank from the author. The author's v2.0 license allows music production and software use, and identifies incomplete provenance for some source samples. Use the author-supplied bank for this package. [Pinned bank](https://github.com/mrbumpy409/GeneralUser-GS/blob/684543d5e5efaef08d02be50dcda8d552478fa60/GeneralUser-GS.sf2) · [Author's terms](https://github.com/mrbumpy409/GeneralUser-GS/blob/684543d5e5efaef08d02be50dcda8d552478fa60/documentation/LICENSE.txt) |
| MuseScore General HQ 0.2.1, Debian lossless | Download the lossless Debian package. Extract `usr/share/sounds/sf2/MuseScore_General_Full.sf2`. Debian credits MIT, public-domain and CC0 contributions. Retain the package copyright notice and credits when redistributing it. [Pinned package](https://deb.debian.org/debian/pool/main/m/musescore-general-soundfont/musescore-general-soundfont-lossless_0.2.1-1_all.deb) |

The pinned downloads returned HTTP 200 on 2026-12-06. The SF2 contents below match the files used for the auditions. Linux users can extract the Debian packages with `dpkg-deb -x PACKAGE.deb DIRECTORY` without installing SimpleDAW or the Debian package system-wide. Copy the SF2 and its notice from the extracted directory into SoundFonts. Preserve the SoundFonts folder when updating or moving SimpleDAW.

| File | SHA-256 |
| --- | --- |
| `FluidR3_GM.sf2` | `74594e8f4250680adf590507a306655a299935343583256f3b722c48a1bc1cb0` |
| `GeneralUser-GS.sf2` | `9575028c7a1f589f5770fccc8cff2734566af40cd26ed836944e9a5152688cfe` |
| `MuseScore_General_Full.sf2` | `59287cbb0f424ec76d1bc269eee40dfe0b02252588d72eb016b5d2382e710a8f` |

A saved bank reference stores its content hash, path under SoundFonts when available, and original full path. When moving a project, retain the same relative path in the new resource root. If a bank was renamed, moved elsewhere or changed, open the instrument editor and use Browse and Apply to relink it. Confirm the selected bank and program before applying. A missing or mismatched file stays silent until relinked. Saved presets and favorites use the same content identity. [Library audit](../../research/wf3a/libraries.md)

GitHub accepted the application bundle on its downloads branch. Its release upload endpoint returned HTTP 401 for separate library attachments, including a small checksum file. The pinned, verified upstream sources above provide all three banks independently of the application bundle.
