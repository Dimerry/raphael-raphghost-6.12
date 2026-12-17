// SPDX-License-Identifier: GPL-2.0-only
/*
 * Samsung EA8076 AMOLED DSI panel driver (Xiaomi raphael / Redmi K20 Pro)
 *
 * Panel timings and initialization sequence derived from the downstream
 * "samsung ea8076 fhd cmd dsi panel" configuration (60Hz command mode).
 */

#include <linux/backlight.h>
#include <linux/delay.h>
#include <linux/gpio/consumer.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/regulator/consumer.h>

#include <video/mipi_display.h>

#include <drm/drm_mipi_dsi.h>
#include <drm/drm_modes.h>
#include <drm/drm_panel.h>

#define EA8076_BL_MAX		2047

struct ea8076_cmd {
	u8 dtype;
	u16 delay_ms;
	u8 len;
	u8 data[16];
};

struct ea8076_panel {
	struct drm_panel panel;
	struct mipi_dsi_device *dsi;
	struct gpio_desc *reset_gpio;
	struct backlight_device *bl;
	bool prepared;
};

static inline struct ea8076_panel *to_ea8076_panel(struct drm_panel *panel)
{
	return container_of(panel, struct ea8076_panel, panel);
}

/* Command type 0x39: DCS long write, payload[0] is the DCS command */
static const struct ea8076_cmd ea8076_on_cmds[] = {
	{ 0x05, 10, 1, { 0x11 } },				/* sleep out */
	{ 0x39, 0, 3, { 0xf0, 0x5a, 0x5a } },
	{ 0x39, 0, 2, { 0x35, 0x00 } },				/* TE on */
	{ 0x39, 0, 3, { 0xb7, 0x01, 0x4b } },
	{ 0x39, 0, 3, { 0xf0, 0xa5, 0xa5 } },
	{ 0x39, 0, 5, { 0x2b, 0x00, 0x00, 0x09, 0x23 } },	/* column/page addr */
	{ 0x39, 0, 3, { 0xf0, 0x5a, 0x5a } },
	{ 0x39, 0, 3, { 0xfc, 0x5a, 0x5a } },
	{ 0x39, 0, 2, { 0xb0, 0x23 } },
	{ 0x39, 0, 2, { 0xd1, 0x0f } },
	{ 0x39, 0, 12, { 0xe9, 0x11, 0x55, 0xa6, 0x75, 0xa3, 0xb9,
			 0xa1, 0x4a, 0x00, 0x1a, 0xb8 } },
	{ 0x39, 0, 7, { 0xe1, 0x00, 0x00, 0x02, 0x02, 0x42, 0x02 } },
	{ 0x39, 0, 7, { 0xe2, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } },
	{ 0x39, 0, 2, { 0xb0, 0x0c } },
	{ 0x39, 0, 2, { 0xe1, 0x19 } },
	{ 0x39, 0, 3, { 0xf0, 0xa5, 0xa5 } },
	{ 0x39, 0, 3, { 0xfc, 0xa5, 0xa5 } },
	{ 0x39, 0, 2, { 0x53, 0x20 } },				/* dimming off */
	{ 0x39, 0, 3, { 0x51, 0x00, 0x00 } },			/* brightness 0 */
	{ 0x39, 67, 2, { 0x55, 0x00 } },			/* ACL off */
	{ 0x05, 0, 1, { 0x29 } },				/* display on */
};

static const struct ea8076_cmd ea8076_off_cmds[] = {
	{ 0x05, 0, 1, { 0x28 } },				/* display off */
	{ 0x05, 120, 1, { 0x10 } },				/* sleep in */
};

static int ea8076_send_cmd(struct mipi_dsi_device *dsi,
			   const struct ea8076_cmd *cmd)
{
	ssize_t ret;

	if (cmd->len < 1)
		return -EINVAL;

	switch (cmd->dtype) {
	case 0x05:
		ret = mipi_dsi_dcs_write(dsi, cmd->data[0], NULL, 0);
		break;
	case 0x15:
		ret = mipi_dsi_dcs_write(dsi, cmd->data[0],
					 cmd->len > 1 ? &cmd->data[1] : NULL,
					 cmd->len > 1 ? cmd->len - 1 : 0);
		break;
	case 0x39:
		ret = mipi_dsi_dcs_write(dsi, cmd->data[0], &cmd->data[1],
					 cmd->len - 1);
		break;
	case 0x29:
		ret = mipi_dsi_generic_write(dsi, cmd->data, cmd->len);
		break;
	default:
		return -EINVAL;
	}

	if (cmd->delay_ms)
		msleep(cmd->delay_ms);

	if (ret < 0) {
		dev_err(&dsi->dev, "command 0x%02x failed: %zd\n",
			cmd->data[0], ret);
		return ret;
	}

	return 0;
}

static int ea8076_send_cmds(struct mipi_dsi_device *dsi,
			    const struct ea8076_cmd *cmds, size_t count)
{
	int ret;
	size_t i;

	for (i = 0; i < count; i++) {
		ret = ea8076_send_cmd(dsi, &cmds[i]);
		if (ret)
			return ret;
	}
	return 0;
}

static int ea8076_bl_update_status(struct backlight_device *bl)
{
	struct ea8076_panel *ctx = bl_get_data(bl);
	int brightness = backlight_get_brightness(bl);
	u8 payload[2] = { brightness >> 8, brightness & 0xff };

	if (!ctx->prepared)
		return 0;

	return mipi_dsi_dcs_write(ctx->dsi, MIPI_DCS_SET_DISPLAY_BRIGHTNESS,
				  payload, sizeof(payload));
}

static const struct backlight_ops ea8076_bl_ops = {
	.update_status = ea8076_bl_update_status,
};

static void ea8076_reset(struct ea8076_panel *ctx)
{
	gpiod_set_value_cansleep(ctx->reset_gpio, 1);
	usleep_range(1000, 2000);
	gpiod_set_value_cansleep(ctx->reset_gpio, 0);
	usleep_range(10000, 11000);
}

static int ea8076_panel_prepare(struct drm_panel *panel)
{
	struct ea8076_panel *ctx = to_ea8076_panel(panel);
	struct mipi_dsi_device *dsi = ctx->dsi;
	int ret;

	if (ctx->prepared)
		return 0;

	dsi->mode_flags |= MIPI_DSI_MODE_LPM;

	ea8076_reset(ctx);

	ret = ea8076_send_cmds(dsi, ea8076_on_cmds,
			       ARRAY_SIZE(ea8076_on_cmds));
	if (ret) {
		dev_err(&dsi->dev, "failed to initialize panel: %d\n", ret);
		return ret;
	}

	ctx->prepared = true;
	ea8076_bl_update_status(ctx->bl);

	return 0;
}

static int ea8076_panel_unprepare(struct drm_panel *panel)
{
	struct ea8076_panel *ctx = to_ea8076_panel(panel);
	struct mipi_dsi_device *dsi = ctx->dsi;
	int ret;

	if (!ctx->prepared)
		return 0;

	ret = ea8076_send_cmds(dsi, ea8076_off_cmds,
			       ARRAY_SIZE(ea8076_off_cmds));
	if (ret)
		dev_err(&dsi->dev, "failed to un-initialize panel: %d\n", ret);

	dsi->mode_flags &= ~MIPI_DSI_MODE_LPM;
	ctx->prepared = false;

	return 0;
}

static const struct drm_display_mode ea8076_panel_mode = {
	/* 1080x2340 @ 60Hz, hfp=42 hbp=42 hpw=12, vfp=42 vbp=42 vpw=12 */
	.clock = (1080 + 42 + 42 + 12) * (2340 + 42 + 42 + 12) * 60 / 1000,
	.hdisplay = 1080,
	.hsync_start = 1080 + 42,
	.hsync_end = 1080 + 42 + 12,
	.htotal = 1080 + 42 + 42 + 12,
	.vdisplay = 2340,
	.vsync_start = 2340 + 42,
	.vsync_end = 2340 + 42 + 12,
	.vtotal = 2340 + 42 + 42 + 12,
	.width_mm = 68,
	.height_mm = 147,
};

static int ea8076_panel_get_modes(struct drm_panel *panel,
				  struct drm_connector *connector)
{
	struct drm_display_mode *mode;

	mode = drm_mode_duplicate(connector->dev, &ea8076_panel_mode);
	if (!mode)
		return -ENOMEM;

	mode->type = DRM_MODE_TYPE_DRIVER | DRM_MODE_TYPE_PREFERRED;
	drm_mode_set_name(mode);
	drm_mode_probed_add(connector, mode);

	connector->display_info.width_mm = ea8076_panel_mode.width_mm;
	connector->display_info.height_mm = ea8076_panel_mode.height_mm;
	connector->display_info.bpc = 8;

	return 1;
}

static const struct drm_panel_funcs ea8076_panel_funcs = {
	.prepare = ea8076_panel_prepare,
	.unprepare = ea8076_panel_unprepare,
	.get_modes = ea8076_panel_get_modes,
};

static int ea8076_panel_probe(struct mipi_dsi_device *dsi)
{
	struct device *dev = &dsi->dev;
	struct ea8076_panel *ctx;
	int ret;

	ctx = devm_kzalloc(dev, sizeof(*ctx), GFP_KERNEL);
	if (!ctx)
		return -ENOMEM;

	ctx->reset_gpio = devm_gpiod_get(dev, "reset", GPIOD_OUT_HIGH);
	if (IS_ERR(ctx->reset_gpio))
		return dev_err_probe(dev, PTR_ERR(ctx->reset_gpio),
				     "failed to get reset gpio\n");

	ctx->dsi = dsi;
	mipi_dsi_set_drvdata(dsi, ctx);

	dsi->lanes = 4;
	dsi->format = MIPI_DSI_FMT_RGB888;

	drm_panel_init(&ctx->panel, dev, &ea8076_panel_funcs,
		       DRM_MODE_CONNECTOR_DSI);

	{
		const struct backlight_properties props = {
			.type = BACKLIGHT_PLATFORM,
			.max_brightness = EA8076_BL_MAX,
			.brightness = EA8076_BL_MAX / 2,
		};

		ctx->bl = devm_backlight_device_register(dev, "panel-backlight",
							 dev, ctx,
							 &ea8076_bl_ops,
							 &props);
	}
	if (IS_ERR(ctx->bl))
		return dev_err_probe(dev, PTR_ERR(ctx->bl),
				     "failed to register backlight\n");

	drm_panel_add(&ctx->panel);

	ret = mipi_dsi_attach(dsi);
	if (ret < 0) {
		dev_err(dev, "failed to attach to DSI host: %d\n", ret);
		drm_panel_remove(&ctx->panel);
		return ret;
	}

	return 0;
}

static void ea8076_panel_remove(struct mipi_dsi_device *dsi)
{
	struct ea8076_panel *ctx = mipi_dsi_get_drvdata(dsi);
	int ret;

	ret = mipi_dsi_detach(dsi);
	if (ret < 0)
		dev_err(&dsi->dev, "failed to detach from DSI host: %d\n", ret);

	drm_panel_remove(&ctx->panel);
}

static const struct of_device_id ea8076_panel_of_match[] = {
	{ .compatible = "samsung,ea8076" },
	{ /* sentinel */ }
};
MODULE_DEVICE_TABLE(of, ea8076_panel_of_match);

static struct mipi_dsi_driver ea8076_panel_driver = {
	.probe = ea8076_panel_probe,
	.remove = ea8076_panel_remove,
	.driver = {
		.name = "panel-samsung-ea8076",
		.of_match_table = ea8076_panel_of_match,
	},
};
module_mipi_dsi_driver(ea8076_panel_driver);

MODULE_AUTHOR("raphael port");
MODULE_DESCRIPTION("DRM driver for Samsung EA8076 AMOLED DSI panel");
MODULE_LICENSE("GPL v2");
