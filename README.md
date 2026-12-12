<!-- SPDX-License-Identifier: CC-BY-4.0 -->
# Linux for Samsung Galaxy S24 Ultra

This tree contains Linux 7.2.0 for the **SM-S928B** (`e3q`, Qualcomm SM8650). The phone boots directly into Linux and runs Phosh with accelerated graphics on the Adreno 750.

**Installing Linux?** Download [alpha 2](https://github.com/eltunx/s24ultra-linux/releases/tag/v0.1.0-alpha.2) from the main project and follow the [installation and Android recovery guide](https://github.com/eltunx/s24ultra-linux/blob/main/docs/INSTALLATION.md). You do not need to build this tree. The release includes the exact sources for the shipped BOOT in `boot-source.tar.zst`.

[Main project](https://github.com/eltunx/s24ultra-linux) · [Hardware status](https://github.com/eltunx/s24ultra-linux#hardware-status) · [Build guide](https://github.com/eltunx/s24ultra-linux/blob/main/docs/BUILD.md)

## Device support

Start with the [e3q device tree](arch/arm64/boot/dts/qcom/sm8650-samsung-e3q.dts) for the board wiring, supplies and peripheral configuration.

| Area | Source |
| --- | --- |
| Display | [Samsung panel](drivers/gpu/drm/panel/panel-e3q-retained-test.c) and [MSM DRM/KMS](drivers/gpu/drm/msm/) |
| Power | [MAX77775 MFD](drivers/mfd/max77775.c) and [read-only battery monitoring](drivers/power/supply/max77775-battery-ro.c) |
| USB | [TUSB2E11 repeater](drivers/phy/ti/phy-tusb2e11.c) and [USB-C routing](drivers/mfd/max77775-usbc-route.c) |
| Diagnostics | [Samsung kernel log](drivers/soc/qcom/samsung-e3q-sec-log.c) |

The [S3916 touchscreen module](https://github.com/eltunx/s24ultra-linux/tree/main/kernel/external/e3q-s3916) builds out of tree. Its recovery service lives in the [rootfs overlay](https://github.com/eltunx/s24ultra-linux/tree/main/rootfs-overlay).

## Building for e3q

The [integration repository](https://github.com/eltunx/s24ultra-linux) supplies [`e3q_defconfig`](https://github.com/eltunx/s24ultra-linux/blob/main/kernel/configs/e3q_defconfig), the initramfs and BOOT packaging tools. Use the kernel commit pinned in that checkout’s [source lock](https://github.com/eltunx/s24ultra-linux/blob/main/kernel/configs/source-lock.json). The build checks both the commit and the tree before compiling.

## Source history

This repository starts from a downstream snapshot. The original Git history is incomplete. [Source provenance](SOURCE_PROVENANCE.md) describes the differences from upstream Linux v7.2 and the origin of the device drivers.

[Contributing](CONTRIBUTING.md) · [Kernel license](COPYING) · [Documentation license](LICENSE-DOCS)
