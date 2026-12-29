// SPDX-License-Identifier: GPL-2.0-only
/*
 * Minimal mainline DRM MIPI-DSI panel driver for Xiaomi 12X (psyche / L3A)
 * Panel: CSOT 42_02_0a 6.28" 1080x2400 120Hz AMOLED (Novatek NT37701 DSC CMD)
 * Extracted from factory psyche dtbo.img (dsi_l3a_mp_42_02_0a_dsc_cmd)
 */

#include <linux/backlight.h>
#include <linux/delay.h>
#include <linux/gpio/consumer.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/regulator/consumer.h>

#include <video/mipi_display.h>

#include <drm/display/drm_dsc.h>
#include <drm/display/drm_dsc_helper.h>
#include <drm/drm_mipi_dsi.h>
#include <drm/drm_modes.h>
#include <drm/drm_panel.h>
#include <drm/drm_probe_helper.h>

static bool mode_60hz;
module_param(mode_60hz, bool, 0444);
MODULE_PARM_DESC(mode_60hz, "Use 60Hz mode instead of 120Hz (default: false = 120Hz)");

static bool no_dsc;
module_param(no_dsc, bool, 0444);
MODULE_PARM_DESC(no_dsc, "Disable DSC (uncompressed RGB888 at 60Hz)");

static bool use_10bpc;
module_param(use_10bpc, bool, 0444);
MODULE_PARM_DESC(use_10bpc, "Use 10bpc DSC instead of 8bpc (default: false = 8bpc)");

struct psyche_l3a_panel {
	struct drm_panel panel;
	struct drm_dsc_config dsc;
	struct mipi_dsi_device *dsi;
	struct regulator *vddio;
	struct regulator *dvdd;
	struct regulator *vci;
	struct gpio_desc *reset_gpio;
	bool prepared;
};

static inline struct psyche_l3a_panel *to_psyche_l3a(struct drm_panel *panel)
{
	return container_of(panel, struct psyche_l3a_panel, panel);
}

static void psyche_l3a_reset(struct psyche_l3a_panel *ctx)
{
	/* Full hardware reset (10ms pulse ensures clean takeover from UEFI) */
	gpiod_set_value_cansleep(ctx->reset_gpio, 0);
	usleep_range(5000, 6000);
	gpiod_set_value_cansleep(ctx->reset_gpio, 1);
	usleep_range(10000, 12000);
	gpiod_set_value_cansleep(ctx->reset_gpio, 0);
	usleep_range(20000, 22000);
}

static int psyche_l3a_init_60hz(struct mipi_dsi_multi_context *dsi_ctx)
{
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xf0, 0x55, 0xaa, 0x52, 0x08, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x6f, 0x29);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xd9, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x6f, 0x01);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xd9, 0x80);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x6f, 0x07);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xb2, 0x07, 0xff);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x6f, 0x17);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xb2, 0x07, 0xff);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x6f, 0x1f);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xb2, 0x00, 0x50);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xf0, 0x55, 0xaa, 0x52, 0x08, 0x07);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xc9, 0x21, 0x00, 0x27, 0xd9, 0x27, 0xd9, 0x00, 0x00, 0x3f, 0xe0, 0x8e, 0xc6, 0x3f, 0xe0, 0x8e, 0xc6, 0x80, 0x06, 0x33, 0xd5, 0xf1, 0x00, 0x16, 0x13, 0x00, 0x7b, 0x78, 0x33, 0xd0, 0x27, 0xd9, 0x0f, 0x9b, 0x9b, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xca, 0x27, 0x00, 0x27, 0xd9, 0x27, 0xd9, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3f, 0xe0, 0x8e, 0xc6, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7c, 0x13, 0x00, 0xe1, 0x78, 0x33, 0xd0, 0x00, 0x00, 0x03, 0x65, 0x9b, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xcb, 0x2d, 0x00, 0x27, 0xd9, 0x27, 0xd9, 0x00, 0x00, 0x3f, 0xe0, 0x8e, 0xc6, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x16, 0x79, 0x00, 0x7b, 0xde, 0x33, 0x70, 0x00, 0x00, 0x0c, 0x9b, 0x65, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xcc, 0x2b, 0x00, 0x27, 0xd9, 0x27, 0xd9, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x00, 0x00, 0x00, 0x7f, 0xf9, 0xcc, 0x2a, 0x0f, 0x00, 0x7c, 0x79, 0x00, 0xe1, 0xde, 0x33, 0x7f, 0xd8, 0x27, 0x00, 0x65, 0x65, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xcd, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xce, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xcf, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xd0, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xc1, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xc2, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xc3, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xc4, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xc5, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xc6, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xc7, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xc8, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xc0, 0x05, 0x02);
	if (no_dsc) {
		mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x90, 0x00);
	} else if (use_10bpc) {
		/* Exact factory Xiaomi 12X L3A 1-slice 1080x12 10bpc 8bpp DSC */
		mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x90, 0x01);
		mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x91, 0xab, 0x28, 0x00, 0x0c, 0xc2, 0x00, 0x03, 0x1c, 0x01, 0x7e, 0x00, 0x0f, 0x08, 0xbb, 0x04, 0x3d, 0x10, 0xf0);
		mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x03, 0x01);
	} else {
		/* 1-slice 1080x12 8bpc 8bpp DSC (byte 0 = 0x89: bpc=8, lb=9) */
		mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x90, 0x01);
		mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x91, 0x89, 0x28, 0x00, 0x0c, 0xc2, 0x00, 0x03, 0x1c, 0x01, 0x7e, 0x00, 0x0f, 0x08, 0xbb, 0x04, 0x3d, 0x10, 0xf0);
		mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x03, 0x01);
	}
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x35, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x2a, 0x00, 0x00, 0x04, 0x37);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x2b, 0x00, 0x00, 0x09, 0x5f);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x53, 0x20);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x2f, 0x01);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x26, 0x01);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xf0, 0x55, 0xaa, 0x52, 0x08, 0x01);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xc3, 0x9b, 0x01, 0x94, 0xd0, 0x22, 0x02, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xff, 0xaa, 0x55, 0xa5, 0x80);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x6f, 0x61);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xf3, 0x80);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xf0, 0x55, 0xaa, 0x52, 0x08, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xc0, 0x46);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x6f, 0x08);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xb5, 0x32);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x6f, 0x0b);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xb5, 0x33, 0x23, 0x2b);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xf0, 0x55, 0xaa, 0x52, 0x08, 0x01);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x6f, 0x01);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xd2, 0x00, 0x00, 0x11);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x6f, 0x06);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xd2, 0x05);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x6f, 0x0f);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xd2, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x6f, 0x09);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xd2, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xce, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xf0, 0x55, 0xaa, 0x52, 0x08, 0x05);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xca, 0x11);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xcb, 0x22, 0x22, 0x22);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xf0, 0x55, 0xaa, 0x52, 0x08, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x6f, 0x01);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xc0, 0xb3);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xff, 0xaa, 0x55, 0xa5, 0x80);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x6f, 0x2e);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xfb, 0xd1);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x11);
	mipi_dsi_msleep(dsi_ctx, 80);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x29);
	return dsi_ctx->accum_err;
}

static int psyche_l3a_init_120hz(struct mipi_dsi_multi_context *dsi_ctx)
{
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xf0, 0x55, 0xaa, 0x52, 0x08, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x6f, 0x29);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xd9, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x6f, 0x01);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xd9, 0x80);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x6f, 0x07);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xb2, 0x07, 0xff);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x6f, 0x17);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xb2, 0x07, 0xff);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x6f, 0x1f);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xb2, 0x00, 0x50);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xf0, 0x55, 0xaa, 0x52, 0x08, 0x07);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xc9, 0x21, 0x00, 0x27, 0xd9, 0x27, 0xd9, 0x00, 0x00, 0x3f, 0xe0, 0x8e, 0xc6, 0x3f, 0xe0, 0x8e, 0xc6, 0x80, 0x06, 0x33, 0xd5, 0xf1, 0x00, 0x16, 0x13, 0x00, 0x7b, 0x78, 0x33, 0xd0, 0x27, 0xd9, 0x0f, 0x9b, 0x9b, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xca, 0x27, 0x00, 0x27, 0xd9, 0x27, 0xd9, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3f, 0xe0, 0x8e, 0xc6, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7c, 0x13, 0x00, 0xe1, 0x78, 0x33, 0xd0, 0x00, 0x00, 0x03, 0x65, 0x9b, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xcb, 0x2d, 0x00, 0x27, 0xd9, 0x27, 0xd9, 0x00, 0x00, 0x3f, 0xe0, 0x8e, 0xc6, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x16, 0x79, 0x00, 0x7b, 0xde, 0x33, 0x70, 0x00, 0x00, 0x0c, 0x9b, 0x65, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xcc, 0x2b, 0x00, 0x27, 0xd9, 0x27, 0xd9, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x00, 0x00, 0x00, 0x7f, 0xf9, 0xcc, 0x2a, 0x0f, 0x00, 0x7c, 0x79, 0x00, 0xe1, 0xde, 0x33, 0x7f, 0xd8, 0x27, 0x00, 0x65, 0x65, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xcd, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xce, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xcf, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xd0, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xc1, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xc2, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xc3, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xc4, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xc5, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xc6, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xc7, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xc8, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xc0, 0x05, 0x02);
	if (no_dsc) {
		mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x90, 0x00);
	} else if (use_10bpc) {
		/* Exact factory Xiaomi 12X L3A 1-slice 1080x12 10bpc 8bpp DSC */
		mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x90, 0x01);
		mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x91, 0xab, 0x28, 0x00, 0x0c, 0xc2, 0x00, 0x03, 0x1c, 0x01, 0x7e, 0x00, 0x0f, 0x08, 0xbb, 0x04, 0x3d, 0x10, 0xf0);
		mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x03, 0x01);
	} else {
		/* 1-slice 1080x12 8bpc 8bpp DSC (byte 0 = 0x89: bpc=8, lb=9) */
		mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x90, 0x01);
		mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x91, 0x89, 0x28, 0x00, 0x0c, 0xc2, 0x00, 0x03, 0x1c, 0x01, 0x7e, 0x00, 0x0f, 0x08, 0xbb, 0x04, 0x3d, 0x10, 0xf0);
		mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x03, 0x01);
	}
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x35, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x2a, 0x00, 0x00, 0x04, 0x37);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x2b, 0x00, 0x00, 0x09, 0x5f);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x53, 0x20);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x2f, 0x02);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xf0, 0x55, 0xaa, 0x52, 0x08, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x6f, 0x09);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xc0, 0x20);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xf0, 0x55, 0xaa, 0x52, 0x08, 0x02);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xcc, 0x30);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xce, 0x01);
	mipi_dsi_msleep(dsi_ctx, 20);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xcc, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xf0, 0x55, 0xaa, 0x52, 0x08, 0x01);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xc3, 0x9b, 0x01, 0x94, 0xd0, 0x22, 0x02, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xff, 0xaa, 0x55, 0xa5, 0x80);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x6f, 0x61);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xf3, 0x80);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xf0, 0x55, 0xaa, 0x52, 0x08, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xc0, 0x46);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x6f, 0x08);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xb5, 0x32);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x6f, 0x0b);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xb5, 0x33, 0x23, 0x2b);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xf0, 0x55, 0xaa, 0x52, 0x08, 0x01);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x6f, 0x01);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xd2, 0x00, 0x00, 0x11);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x6f, 0x06);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xd2, 0x05);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x6f, 0x0f);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xd2, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x6f, 0x09);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xd2, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xce, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xf0, 0x55, 0xaa, 0x52, 0x08, 0x05);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xca, 0x11);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xcb, 0x22, 0x22, 0x22);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xf0, 0x55, 0xaa, 0x52, 0x08, 0x00);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x6f, 0x01);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xc0, 0xb3);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xff, 0xaa, 0x55, 0xa5, 0x80);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x6f, 0x2e);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0xfb, 0xd1);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x11);
	mipi_dsi_msleep(dsi_ctx, 80);
	mipi_dsi_dcs_write_seq_multi(dsi_ctx, 0x29);
	return dsi_ctx->accum_err;
}

static int psyche_l3a_prepare(struct drm_panel *panel)
{
	struct psyche_l3a_panel *ctx = to_psyche_l3a(panel);
	struct mipi_dsi_device *dsi = ctx->dsi;
	struct mipi_dsi_multi_context dsi_ctx = { .dsi = dsi };
	int ret;

	/* Exact factory dsi_panel_pwr_supply_vci_l3a order & delays */
	if (ctx->vddio) {
		ret = regulator_enable(ctx->vddio);
		if (ret < 0)
			return ret;
		usleep_range(3000, 4000);
	}
	if (ctx->dvdd) {
		ret = regulator_enable(ctx->dvdd);
		if (ret < 0)
			goto err_dvdd;
		usleep_range(3000, 4000);
	}
	if (ctx->vci) {
		ret = regulator_enable(ctx->vci);
		if (ret < 0)
			goto err_vci;
		usleep_range(10000, 12000);
	}

	psyche_l3a_reset(ctx);

	dsi->mode_flags |= MIPI_DSI_MODE_LPM;
	if (mode_60hz || no_dsc)
		ret = psyche_l3a_init_60hz(&dsi_ctx);
	else
		ret = psyche_l3a_init_120hz(&dsi_ctx);

	if (!no_dsc) {
		dev_info(&dsi->dev,
			 "L3A DSC cfg: %ux%u slice=%ux%u cnt=%u chunk=%u bpc=%u bpp=%u dec_delay=%u final_off=%u\n",
			 ctx->dsc.pic_width, ctx->dsc.pic_height,
			 ctx->dsc.slice_width, ctx->dsc.slice_height,
			 ctx->dsc.slice_count, ctx->dsc.slice_chunk_size,
			 ctx->dsc.bits_per_component, ctx->dsc.bits_per_pixel >> 4,
			 ctx->dsc.initial_dec_delay, ctx->dsc.final_offset);
	}

	/* Enable backlight control & set visible brightness */
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x53, 0x28);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x51, 0x07, 0xff);
	mipi_dsi_msleep(&dsi_ctx, 20);
	/* Immediately restore visible brightness after panel reset (hardware defaults to 0!) */
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, MIPI_DCS_SET_DISPLAY_BRIGHTNESS, 0x07, 0xd0);
	ret = dsi_ctx.accum_err;

	dsi->mode_flags &= ~MIPI_DSI_MODE_LPM;

	if (ret < 0) {
		dev_err(&dsi->dev, "Failed to init Xiaomi 12X L3A panel: %d\n", ret);
		gpiod_set_value_cansleep(ctx->reset_gpio, 1);
		goto err_init;
	}

	ctx->prepared = true;
	return 0;

err_init:
	if (ctx->vci)
		regulator_disable(ctx->vci);
err_vci:
	if (ctx->dvdd)
		regulator_disable(ctx->dvdd);
err_dvdd:
	if (ctx->vddio)
		regulator_disable(ctx->vddio);
	return ret;
}

static int psyche_l3a_disable(struct drm_panel *panel)
{
	struct psyche_l3a_panel *ctx = to_psyche_l3a(panel);
	struct mipi_dsi_multi_context dsi_ctx = { .dsi = ctx->dsi };

	ctx->prepared = false;
	ctx->dsi->mode_flags |= MIPI_DSI_MODE_LPM;
	mipi_dsi_dcs_set_display_off_multi(&dsi_ctx);
	mipi_dsi_msleep(&dsi_ctx, 20);
	mipi_dsi_dcs_enter_sleep_mode_multi(&dsi_ctx);
	mipi_dsi_msleep(&dsi_ctx, 120);

	return dsi_ctx.accum_err;
}

static int psyche_l3a_unprepare(struct drm_panel *panel)
{
	struct psyche_l3a_panel *ctx = to_psyche_l3a(panel);

	gpiod_set_value_cansleep(ctx->reset_gpio, 1);
	if (ctx->vci)
		regulator_disable(ctx->vci);
	if (ctx->dvdd)
		regulator_disable(ctx->dvdd);
	if (ctx->vddio)
		regulator_disable(ctx->vddio);
	return 0;
}

static const struct drm_display_mode psyche_l3a_mode_120hz = {
	.clock = (1080 + 70 + 76 + 72) * (2400 + 82 + 80 + 82) * 120 / 1000,
	.hdisplay = 1080,
	.hsync_start = 1080 + 70,
	.hsync_end = 1080 + 70 + 76,
	.htotal = 1080 + 70 + 76 + 72,
	.vdisplay = 2400,
	.vsync_start = 2400 + 82,
	.vsync_end = 2400 + 82 + 80,
	.vtotal = 2400 + 82 + 80 + 82,
	.width_mm = 65,
	.height_mm = 145,
	.type = DRM_MODE_TYPE_DRIVER | DRM_MODE_TYPE_PREFERRED,
};

static const struct drm_display_mode psyche_l3a_mode_60hz = {
	.clock = (1080 + 260 + 125 + 260) * (2400 + 260 + 121 + 260) * 60 / 1000,
	.hdisplay = 1080,
	.hsync_start = 1080 + 260,
	.hsync_end = 1080 + 260 + 125,
	.htotal = 1080 + 260 + 125 + 260,
	.vdisplay = 2400,
	.vsync_start = 2400 + 260,
	.vsync_end = 2400 + 260 + 121,
	.vtotal = 2400 + 260 + 121 + 260,
	.width_mm = 65,
	.height_mm = 145,
	.type = DRM_MODE_TYPE_DRIVER | DRM_MODE_TYPE_PREFERRED,
};

static int psyche_l3a_get_modes(struct drm_panel *panel,
				struct drm_connector *connector)
{
	return drm_connector_helper_get_modes_fixed(connector,
		(mode_60hz || no_dsc) ? &psyche_l3a_mode_60hz : &psyche_l3a_mode_120hz);
}

static const struct drm_panel_funcs psyche_l3a_panel_funcs = {
	.prepare = psyche_l3a_prepare,
	.unprepare = psyche_l3a_unprepare,
	.disable = psyche_l3a_disable,
	.get_modes = psyche_l3a_get_modes,
};

static int psyche_l3a_bl_update_status(struct backlight_device *bl)
{
	struct psyche_l3a_panel *ctx = bl_get_data(bl);
	struct mipi_dsi_device *dsi = ctx->dsi;
	u16 brightness = backlight_get_brightness(bl);
	/* Hardware-verified 12-bit big-endian DCS 0x51 command: 51 <hi> <lo> (0x0000..0x0fff) */
	u8 payload[2] = { (brightness >> 8) & 0x0f, brightness & 0xff };
	ssize_t ret;

	if (!ctx->prepared)
		return 0;

	dsi->mode_flags &= ~MIPI_DSI_MODE_LPM;
	ret = mipi_dsi_dcs_write(dsi, MIPI_DCS_SET_DISPLAY_BRIGHTNESS,
				 payload, sizeof(payload));
	return ret < 0 ? ret : 0;
}

static const struct backlight_ops psyche_l3a_bl_ops = {
	.update_status = psyche_l3a_bl_update_status,
};

static struct backlight_device *
psyche_l3a_create_backlight(struct psyche_l3a_panel *ctx)
{
	struct device *dev = &ctx->dsi->dev;
	const struct backlight_properties props = {
		.type = BACKLIGHT_RAW,
		.brightness = 1500,
		.max_brightness = 4095,
	};

	return devm_backlight_device_register(dev, dev_name(dev), dev, ctx,
					      &psyche_l3a_bl_ops, &props);
}

static int psyche_l3a_probe(struct mipi_dsi_device *dsi)
{
	struct device *dev = &dsi->dev;
	struct psyche_l3a_panel *ctx;
	int ret;

	ctx = devm_drm_panel_alloc(dev, struct psyche_l3a_panel, panel,
				   &psyche_l3a_panel_funcs,
				   DRM_MODE_CONNECTOR_DSI);
	if (IS_ERR(ctx))
		return PTR_ERR(ctx);

	ctx->vddio = devm_regulator_get_optional(dev, "vddio");
	if (IS_ERR(ctx->vddio)) {
		if (PTR_ERR(ctx->vddio) == -ENODEV)
			ctx->vddio = NULL;
		else
			return dev_err_probe(dev, PTR_ERR(ctx->vddio), "vddio\n");
	}
	ctx->dvdd = devm_regulator_get_optional(dev, "dvdd");
	if (IS_ERR(ctx->dvdd)) {
		if (PTR_ERR(ctx->dvdd) == -ENODEV)
			ctx->dvdd = NULL;
		else
			return dev_err_probe(dev, PTR_ERR(ctx->dvdd), "dvdd\n");
	}
	ctx->vci = devm_regulator_get_optional(dev, "vci");
	if (IS_ERR(ctx->vci)) {
		if (PTR_ERR(ctx->vci) == -ENODEV)
			ctx->vci = NULL;
		else
			return dev_err_probe(dev, PTR_ERR(ctx->vci), "vci\n");
	}

	ctx->reset_gpio = devm_gpiod_get(dev, "reset", GPIOD_OUT_LOW);
	if (IS_ERR(ctx->reset_gpio))
		return dev_err_probe(dev, PTR_ERR(ctx->reset_gpio),
				     "Failed to get reset-gpios\n");

	ctx->dsi = dsi;
	mipi_dsi_set_drvdata(dsi, ctx);

	if (!no_dsc) {
		/* Exact Xiaomi 12X L3A 1-slice 1080x12 DSC (requires 1-DSC DPU patch) */
		ctx->dsc.dsc_version_major = 1;
		ctx->dsc.dsc_version_minor = 1;
		ctx->dsc.slice_height = 12;
		ctx->dsc.slice_width = 1080;
		ctx->dsc.slice_count = 1;
		ctx->dsc.bits_per_component = use_10bpc ? 10 : 8;
		ctx->dsc.bits_per_pixel = 8 << 4;
		ctx->dsc.block_pred_enable = true;

		dsi->dsc = &ctx->dsc;
		dsi->mode_flags = MIPI_DSI_CLOCK_NON_CONTINUOUS;
	} else {
		dsi->dsc = NULL;
		dsi->mode_flags = MIPI_DSI_CLOCK_NON_CONTINUOUS;
	}
	dsi->lanes = 4;
	dsi->format = MIPI_DSI_FMT_RGB888;
	ctx->panel.prepare_prev_first = true;

	ctx->panel.backlight = psyche_l3a_create_backlight(ctx);
	if (IS_ERR(ctx->panel.backlight))
		return dev_err_probe(dev, PTR_ERR(ctx->panel.backlight),
				     "Failed to create backlight\n");

	ret = devm_drm_panel_add(dev, &ctx->panel);
	if (ret)
		return ret;

	return devm_mipi_dsi_attach(dev, dsi);
}

static const struct of_device_id psyche_l3a_of_match[] = {
	{ .compatible = "xiaomi,psyche-l3a-panel" },
	{ /* sentinel */ }
};
MODULE_DEVICE_TABLE(of, psyche_l3a_of_match);

static struct mipi_dsi_driver psyche_l3a_driver = {
	.probe = psyche_l3a_probe,
	.driver = {
		.name = "panel-xiaomi-psyche-l3a",
		.of_match_table = psyche_l3a_of_match,
	},
};
module_mipi_dsi_driver(psyche_l3a_driver);

MODULE_AUTHOR("Antigravity / Xiaomi 12X Mainline Port");
MODULE_DESCRIPTION("DRM MIPI-DSI panel driver for Xiaomi 12X (psyche L3A 120Hz AMOLED)");
MODULE_LICENSE("GPL");
