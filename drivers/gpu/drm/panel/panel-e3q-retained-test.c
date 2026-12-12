// SPDX-License-Identifier: GPL-2.0-only
/* Minimal no-panel-init DSI description for one e3q cold-takeover test. */

#include <linux/err.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/of.h>

#include <drm/display/drm_dsc.h>
#include <drm/drm_mipi_dsi.h>
#include <drm/drm_modes.h>
#include <drm/drm_panel.h>
#include <drm/drm_probe_helper.h>

struct e3q_retained_test {
	struct drm_panel panel;
	struct mipi_dsi_device *dsi;
	struct drm_dsc_config dsc;
};

static const struct drm_display_mode e3q_retained_test_mode = {
	.clock = 583021,
	.hdisplay = 1440,
	.hsync_start = 1468,
	.hsync_end = 1496,
	.htotal = 1524,
	.vdisplay = 3120,
	.vsync_start = 3132,
	.vsync_end = 3160,
	.vtotal = 3188,
	.type = DRM_MODE_TYPE_DRIVER | DRM_MODE_TYPE_PREFERRED,
};

static int e3q_retained_test_get_modes(struct drm_panel *panel,
				       struct drm_connector *connector)
{
	return drm_connector_helper_get_modes_fixed(connector,
						    &e3q_retained_test_mode);
}

static int e3q_retained_test_prepare(struct drm_panel *panel)
{
	struct e3q_retained_test *ctx = container_of(panel,
							     struct e3q_retained_test,
							     panel);
	int ret;

	ret = mipi_dsi_dcs_set_tear_on(ctx->dsi,
				       MIPI_DSI_DCS_TEAR_MODE_VBLANK);
	if (ret) {
		dev_err(&ctx->dsi->dev, "E3Q_PANEL_TE_ON_HOST_XFER_FAIL=%d\n", ret);
		return ret;
	}

	dev_info(&ctx->dsi->dev,
		 "E3Q_PANEL_TE_ON_HOST_XFER_ONLY=PASS_NOT_PANEL_ACK\n");
	return 0;
}

static const struct drm_panel_funcs e3q_retained_test_panel_funcs = {
	.get_modes = e3q_retained_test_get_modes,
	.prepare = e3q_retained_test_prepare,
};

static int e3q_retained_test_probe(struct mipi_dsi_device *dsi)
{
	struct device *dev = &dsi->dev;
	struct e3q_retained_test *ctx;
	int ret;

	ctx = devm_drm_panel_alloc(dev, struct e3q_retained_test, panel,
				   &e3q_retained_test_panel_funcs,
				   DRM_MODE_CONNECTOR_DSI);
	if (IS_ERR(ctx))
		return PTR_ERR(ctx);

	ctx->dsi = dsi;
	dsi->lanes = 4;
	dsi->format = MIPI_DSI_FMT_RGB888;
	dsi->mode_flags = 0;

	/* Exact E3 WQHD120 DSC 1.1 tuple; the host derives the RC/PPS fields. */
	ctx->dsc.dsc_version_major = 1;
	ctx->dsc.dsc_version_minor = 1;
	ctx->dsc.slice_height = 24;
	ctx->dsc.slice_width = 720;
	ctx->dsc.slice_count = 2;
	ctx->dsc.bits_per_component = 8;
	ctx->dsc.bits_per_pixel = 8 << 4;
	ctx->dsc.block_pred_enable = true;
	dsi->dsc = &ctx->dsc;

	mipi_dsi_set_drvdata(dsi, ctx);
	drm_panel_add(&ctx->panel);

	/* No reset, sleep/display, FFC, PPS, brightness, or rail writes. */
	ret = mipi_dsi_attach(dsi);
	if (ret) {
		drm_panel_remove(&ctx->panel);
		return ret;
	}

	return 0;
}

static void e3q_retained_test_remove(struct mipi_dsi_device *dsi)
{
	struct e3q_retained_test *ctx = mipi_dsi_get_drvdata(dsi);

	mipi_dsi_detach(dsi);
	drm_panel_remove(&ctx->panel);
}

static const struct of_device_id e3q_retained_test_of_match[] = {
	{ .compatible = "e3q,retained-display-test" },
	{ }
};
MODULE_DEVICE_TABLE(of, e3q_retained_test_of_match);

static struct mipi_dsi_driver e3q_retained_test_driver = {
	.probe = e3q_retained_test_probe,
	.remove = e3q_retained_test_remove,
	.driver = {
		.name = "panel-e3q-retained-test",
		.of_match_table = e3q_retained_test_of_match,
	},
};
module_mipi_dsi_driver(e3q_retained_test_driver);

MODULE_DESCRIPTION("e3q no-panel-init native DSI takeover test panel");
MODULE_LICENSE("GPL");
