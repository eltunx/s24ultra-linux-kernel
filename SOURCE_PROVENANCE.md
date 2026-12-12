<!-- SPDX-License-Identifier: CC-BY-4.0 -->
# Kernel source provenance

## Snapshot origin

This repository starts with one parentless `Initial commit` importing the selected Linux source tree. The commit identifies the importer; existing source-file authorship, copyright, and license notices remain in place. Earlier development commits are not part of this release history.

The selected tree before release-document changes was `3b8777313ed8140b2886c33e040b93c9b47e6703`. It matches the tree used to build the physically tested d2b58 BOOT, source commit `62664616c831d664321be2c5689ff5310c96d7ae`. The retained development tree marker was `c4a7ca15b6ad047f499861ce798b809e638b9160`, tree `e669c38934cbd51660c46f5d1fae23fc85d94f47`; that synthetic marker is not part of this Git history. A reported R3R commit is absent from the retained Git objects, so the snapshot has no asserted commit-by-commit ancestry.

## Comparison with Linux v7.2

The selected pre-release tree was compared by path and blob with Torvalds Linux tag `v7.2` (tag object `237a1c39e8dfd3e1c6f1f023eea37a48ec04cc63`, commit `8d3ae59288f1e7d58d76558a6ee96d533bc5019f`, tree `a25d6a94ad99aa059aa6dc728c45052fb2968352`). With rename detection disabled, the comparison found 4,298 modified paths, 543 paths only in the selected tree, and 86 paths only in v7.2: 4,927 changed paths total. The comparison describes content differences; it does not identify the full ancestry or source of every changed file.

The full Linux `COPYING` text and per-file SPDX/copyright notices remain in place. A check of paths added relative to v7.2 found 24 legacy files without SPDX tags; they are documentation, build/test configuration, and test/verification material, not e3q production drivers. Of these, 23 exist in current upstream Linux master `8d7fe9885c62fc9a95bf55d9db244d9672a8aadc`: 18 are byte-identical and five have later upstream edits. The remaining `.bak` KUnit fixture is documented in upstream commits [`7b624629`](https://github.com/torvalds/linux/commit/7b6246294eb091c821078468523594c640804988) and [`ab0304fd`](https://github.com/torvalds/linux/commit/ab0304fd69b07605553e9f161d65ecf9ccc2e2fe), which later renamed it to `.old`. No license headers were added to these legacy files.

## e3q source

The snapshot includes the e3q device tree, Kconfig/Makefile integration, Qualcomm and Samsung drivers, and the MAX77775 implementation. Original branch history for these files is not available; existing author and copyright notices remain unchanged. MAX77775 MFD and read-only battery files retain `Copyright 2026 Eltun Mamedov`. The `codex@local` module-author placeholder was removed, and the binding maintainer contact now points to the project GitHub account. These metadata changes do not alter driver behavior.

The e3q DTS contains a `ti,tusb2e11` I2C node referenced by the USB PHY, and `CONFIG_PHY_TI_TUSB2E11=y`. The Generic PHY driver adapts Samsung's e3q register/tuning contract and TI's public datasheet. Earlier notes cited short commit IDs for upstream additions, but those IDs do not resolve in `torvalds/linux`, and the driver and binding are absent from official Linux v7.2. The binding's `(GPL-2.0-only OR BSD-2-Clause)` identifier and the driver's GPL-2.0 notice remain intact. The invalid local maintainer placeholder has been replaced with the project GitHub contact; no author line was added. Historical compile and schema checks passed. Physical runtime use of the repeater has not been tested.

## Licensing

- `COPYING` and each source file's SPDX identifier govern its license. Third-party notices remain with their files.
- `LICENSE-DOCS` applies to the original `README.md`, `SOURCE_PROVENANCE.md`, and `CONTRIBUTING.md` under CC BY 4.0.
- Original integration code and documentation use the licenses stated in the main repository.
- No proprietary firmware, phone dumps, private keys, Android images, rootfs, or device-specific configuration is included.

## Reproducible build detail

The upstream-derived `drivers/gpu/drm/msm/registers/gen_header.py` iterated a Python `set` when expanding common register definitions, which could change A6XX/A7XX specialization order between builds. The snapshot sorts the set before emission. This stabilizes generated-header ordering without changing register definitions or runtime behavior.

## Hardware testing

The pre-release tree was used for BOOT `d2b58fd13c998ff57e68952564a303ef6111755715a5529ccb0ae4a02576bd35`, which reached Phosh on the SM-S928B. The final release trees also passed a clean host build and packaging checks, but a BOOT built from those exact trees has not been flashed. The device result applies to the earlier source tree; the clean build verifies compilation and packaging.
