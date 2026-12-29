// SPDX-License-Identifier: GPL-2.0
/*
 * OmniVision OV32B40 32MP Front Camera V4L2 Subdev Driver
 * Bringup driver for Xiaomi 12X (psyche / SM8250) on Mainline Linux 7.3
 */

#include <linux/clk.h>
#include <linux/delay.h>
#include <linux/gpio/consumer.h>
#include <linux/i2c.h>
#include <linux/module.h>
#include <linux/pm_runtime.h>
#include <linux/regulator/consumer.h>
#include <media/v4l2-ctrls.h>
#include <media/v4l2-device.h>
#include <media/v4l2-fwnode.h>
#include <media/v4l2-subdev.h>

#include "ov32b40_regs.h"

#define OV32B40_REG_CHIP_ID_H		0x300b
#define OV32B40_REG_CHIP_ID_L		0x300c
#define OV32B40_CHIP_ID			0x3242

#define OV32B40_REG_MODE_SELECT		0x0100
#define OV32B40_MODE_STANDBY		0x00
#define OV32B40_MODE_STREAMING		0x01

#define OV32B40_REG_EXPOSURE_H		0x3500
#define OV32B40_REG_EXPOSURE_M		0x3501
#define OV32B40_REG_EXPOSURE_L		0x3502
#define OV32B40_EXPOSURE_MIN		4
#define OV32B40_EXPOSURE_MAX_MARGIN	8

#define OV32B40_REG_ANALOG_GAIN_H	0x3508
#define OV32B40_REG_ANALOG_GAIN_L	0x3509
#define OV32B40_ANA_GAIN_MIN		0x0100
#define OV32B40_ANA_GAIN_MAX		0x0f80
#define OV32B40_ANA_GAIN_DEFAULT	0x0200

#define OV32B40_REG_VTS_H		0x380e
#define OV32B40_REG_VTS_L		0x380f
#define OV32B40_VTS_MAX			0x7fff

#define OV32B40_LINK_FREQ_567MHZ	567000000ULL
#define OV32B40_PIXEL_RATE		453600000ULL
#define OV32B40_XCLK_FREQ		19200000

#define OV32B40_NATIVE_WIDTH		6528
#define OV32B40_NATIVE_HEIGHT		4896

static const char * const ov32b40_supply_names[] = {
	"avdd",
	"dvdd",
	"dovdd",
};

#define OV32B40_NUM_SUPPLIES ARRAY_SIZE(ov32b40_supply_names)

static const s64 link_freq_menu_items[] = {
	OV32B40_LINK_FREQ_567MHZ,
};

struct ov32b40_mode {
	u32 width;
	u32 height;
	u32 hts;
	u32 vts_def;
	const struct ov32b40_reg *regs;
	u32 num_regs;
};

static const struct ov32b40_mode supported_modes[] = {
	{
		.width = 3264,
		.height = 1836,
		.hts = 720,
		.vts_def = 2640, /* 3.2K (6MP) / 1080p 16:9, 50.5 fps */
		.regs = ov32b40_mode_3264x1836_regs,
		.num_regs = ARRAY_SIZE(ov32b40_mode_3264x1836_regs),
	},
	{
		.width = 1280,
		.height = 720,
		.hts = 360,
		.vts_def = 10664, /* 720p, 30 fps */
		.regs = ov32b40_mode_1280x720_regs,
		.num_regs = ARRAY_SIZE(ov32b40_mode_1280x720_regs),
	},
};

struct ov32b40 {
	struct v4l2_subdev sd;
	struct media_pad pad;
	struct device *dev;
	struct clk *xclk;
	struct gpio_desc *reset_gpio;
	struct regulator_bulk_data supplies[OV32B40_NUM_SUPPLIES];

	struct v4l2_ctrl_handler ctrl_handler;
	struct v4l2_ctrl *link_freq;
	struct v4l2_ctrl *pixel_rate;
	struct v4l2_ctrl *vblank;
	struct v4l2_ctrl *hblank;
	struct v4l2_ctrl *exposure;
	struct v4l2_ctrl *analogue_gain;

	const struct ov32b40_mode *cur_mode;
	struct mutex mutex;
	bool streaming;
};

static inline struct ov32b40 *to_ov32b40(struct v4l2_subdev *sd)
{
	return container_of(sd, struct ov32b40, sd);
}

static int ov32b40_read_reg(struct ov32b40 *ov, u16 reg, u8 *val)
{
	struct i2c_client *client = v4l2_get_subdevdata(&ov->sd);
	struct i2c_msg msgs[2];
	u8 addr_buf[2] = { reg >> 8, reg & 0xff };
	int ret;

	msgs[0].addr = client->addr;
	msgs[0].flags = 0;
	msgs[0].len = 2;
	msgs[0].buf = addr_buf;

	msgs[1].addr = client->addr;
	msgs[1].flags = I2C_M_RD;
	msgs[1].len = 1;
	msgs[1].buf = val;

	ret = i2c_transfer(client->adapter, msgs, 2);
	if (ret != 2)
		return ret < 0 ? ret : -EIO;
	return 0;
}

static int ov32b40_write_reg(struct ov32b40 *ov, u16 reg, u8 val)
{
	struct i2c_client *client = v4l2_get_subdevdata(&ov->sd);
	u8 buf[3] = { reg >> 8, reg & 0xff, val };
	int ret;

	ret = i2c_master_send(client, buf, 3);
	if (ret != 3)
		return ret < 0 ? ret : -EIO;
	return 0;
}

static int ov32b40_write_regs(struct ov32b40 *ov,
			      const struct ov32b40_reg *regs, u32 len)
{
	u32 i;
	int ret;

	for (i = 0; i < len; i++) {
		ret = ov32b40_write_reg(ov, regs[i].addr, regs[i].val);
		if (ret) {
			dev_err(ov->dev, "failed writing reg 0x%04x=0x%02x: %d\n",
				regs[i].addr, regs[i].val, ret);
			return ret;
		}
		if (regs[i].addr == 0x0103 && regs[i].val == 0x01)
			usleep_range(5000, 6000);
	}
	return 0;
}

static int ov32b40_power_on(struct device *dev)
{
	struct v4l2_subdev *sd = dev_get_drvdata(dev);
	struct ov32b40 *ov = to_ov32b40(sd);
	int ret;

	if (ov->reset_gpio)
		gpiod_set_value_cansleep(ov->reset_gpio, 1);

	ret = regulator_bulk_enable(OV32B40_NUM_SUPPLIES, ov->supplies);
	if (ret) {
		dev_err(dev, "failed to enable regulators: %d\n", ret);
		return ret;
	}

	ret = clk_prepare_enable(ov->xclk);
	if (ret) {
		dev_err(dev, "failed to enable xclk: %d\n", ret);
		regulator_bulk_disable(OV32B40_NUM_SUPPLIES, ov->supplies);
		return ret;
	}

	usleep_range(2000, 3000);
	if (ov->reset_gpio)
		gpiod_set_value_cansleep(ov->reset_gpio, 0);
	usleep_range(6000, 8000);

	return 0;
}

static int ov32b40_power_off(struct device *dev)
{
	struct v4l2_subdev *sd = dev_get_drvdata(dev);
	struct ov32b40 *ov = to_ov32b40(sd);

	if (ov->reset_gpio)
		gpiod_set_value_cansleep(ov->reset_gpio, 1);
	clk_disable_unprepare(ov->xclk);
	regulator_bulk_disable(OV32B40_NUM_SUPPLIES, ov->supplies);

	return 0;
}

static int ov32b40_identify(struct ov32b40 *ov)
{
	u8 hi = 0, lo = 0;
	u16 id;
	int ret;

	ret = ov32b40_read_reg(ov, OV32B40_REG_CHIP_ID_H, &hi);
	if (ret)
		return ret;
	ret = ov32b40_read_reg(ov, OV32B40_REG_CHIP_ID_L, &lo);
	if (ret)
		return ret;

	id = ((u16)hi << 8) | lo;
	if (id != OV32B40_CHIP_ID) {
		dev_err(ov->dev, "chip id mismatch: got 0x%04x, expected 0x%04x\n",
			id, OV32B40_CHIP_ID);
		return -ENXIO;
	}

	dev_info(ov->dev, "OV32B40 detected (chip_id=0x%04x)\n", id);
	return 0;
}

static int ov32b40_set_ctrl(struct v4l2_ctrl *ctrl)
{
	struct ov32b40 *ov = container_of(ctrl->handler, struct ov32b40, ctrl_handler);
	int ret = 0;

	if (ctrl->id == V4L2_CID_VBLANK) {
		s64 exp_max = ov->cur_mode->height + ctrl->val - OV32B40_EXPOSURE_MAX_MARGIN;
		__v4l2_ctrl_modify_range(ov->exposure, OV32B40_EXPOSURE_MIN,
					 exp_max, 1, exp_max);
	}

	if (!pm_runtime_get_if_in_use(ov->dev))
		return 0;

	switch (ctrl->id) {
	case V4L2_CID_EXPOSURE:
		ret = ov32b40_write_reg(ov, OV32B40_REG_EXPOSURE_H, (ctrl->val >> 16) & 0xff);
		if (!ret)
			ret = ov32b40_write_reg(ov, OV32B40_REG_EXPOSURE_M, (ctrl->val >> 8) & 0xff);
		if (!ret)
			ret = ov32b40_write_reg(ov, OV32B40_REG_EXPOSURE_L, ctrl->val & 0xff);
		break;
	case V4L2_CID_ANALOGUE_GAIN:
		ret = ov32b40_write_reg(ov, OV32B40_REG_ANALOG_GAIN_H, (ctrl->val >> 8) & 0x1f);
		if (!ret)
			ret = ov32b40_write_reg(ov, OV32B40_REG_ANALOG_GAIN_L, ctrl->val & 0xff);
		break;
	case V4L2_CID_VBLANK: {
		u32 vts = ov->cur_mode->height + ctrl->val;
		ret = ov32b40_write_reg(ov, OV32B40_REG_VTS_H, (vts >> 8) & 0xff);
		if (!ret)
			ret = ov32b40_write_reg(ov, OV32B40_REG_VTS_L, vts & 0xff);
		break;
	}
	default:
		ret = -EINVAL;
		break;
	}

	pm_runtime_put(ov->dev);
	return ret;
}

static const struct v4l2_ctrl_ops ov32b40_ctrl_ops = {
	.s_ctrl = ov32b40_set_ctrl,
};

static int ov32b40_init_controls(struct ov32b40 *ov)
{
	struct v4l2_ctrl_handler *hdl = &ov->ctrl_handler;
	struct v4l2_fwnode_device_properties props;
	const struct ov32b40_mode *mode = ov->cur_mode;
	s64 vblank_def, hblank_def;
	int ret;

	ret = v4l2_ctrl_handler_init(hdl, 8);
	if (ret)
		return ret;

	hdl->lock = &ov->mutex;

	ov->link_freq = v4l2_ctrl_new_int_menu(hdl, NULL, V4L2_CID_LINK_FREQ,
					       ARRAY_SIZE(link_freq_menu_items) - 1,
					       0, link_freq_menu_items);
	if (ov->link_freq)
		ov->link_freq->flags |= V4L2_CTRL_FLAG_READ_ONLY;

	ov->pixel_rate = v4l2_ctrl_new_std(hdl, NULL, V4L2_CID_PIXEL_RATE,
					   OV32B40_PIXEL_RATE, OV32B40_PIXEL_RATE,
					   1, OV32B40_PIXEL_RATE);

	hblank_def = mode->hts > mode->width ? mode->hts - mode->width : 0;
	ov->hblank = v4l2_ctrl_new_std(hdl, NULL, V4L2_CID_HBLANK,
				       hblank_def, hblank_def, 1, hblank_def);
	if (ov->hblank)
		ov->hblank->flags |= V4L2_CTRL_FLAG_READ_ONLY;

	vblank_def = mode->vts_def - mode->height;
	ov->vblank = v4l2_ctrl_new_std(hdl, &ov32b40_ctrl_ops, V4L2_CID_VBLANK,
				       vblank_def, OV32B40_VTS_MAX - mode->height,
				       1, vblank_def);

	ov->exposure = v4l2_ctrl_new_std(hdl, &ov32b40_ctrl_ops, V4L2_CID_EXPOSURE,
					 OV32B40_EXPOSURE_MIN,
					 mode->vts_def - OV32B40_EXPOSURE_MAX_MARGIN,
					 1, mode->vts_def - 32);

	ov->analogue_gain = v4l2_ctrl_new_std(hdl, &ov32b40_ctrl_ops, V4L2_CID_ANALOGUE_GAIN,
					      OV32B40_ANA_GAIN_MIN, OV32B40_ANA_GAIN_MAX,
					      1, OV32B40_ANA_GAIN_DEFAULT);

	ret = v4l2_fwnode_device_parse(ov->dev, &props);
	if (!ret)
		v4l2_ctrl_new_fwnode_properties(hdl, &ov32b40_ctrl_ops, &props);

	if (hdl->error) {
		ret = hdl->error;
		v4l2_ctrl_handler_free(hdl);
		return ret;
	}

	ov->sd.ctrl_handler = hdl;
	return 0;
}

static void ov32b40_update_pad_format(const struct ov32b40_mode *mode,
				      struct v4l2_mbus_framefmt *fmt)
{
	fmt->width = mode->width;
	fmt->height = mode->height;
	fmt->code = MEDIA_BUS_FMT_SBGGR10_1X10;
	fmt->field = V4L2_FIELD_NONE;
	fmt->colorspace = V4L2_COLORSPACE_RAW;
}

static int ov32b40_init_state(struct v4l2_subdev *sd,
			      struct v4l2_subdev_state *sd_state)
{
	struct v4l2_mbus_framefmt *fmt = v4l2_subdev_state_get_format(sd_state, 0);

	ov32b40_update_pad_format(&supported_modes[0], fmt);
	return 0;
}

static int ov32b40_enum_mbus_code(struct v4l2_subdev *sd,
				  struct v4l2_subdev_state *sd_state,
				  struct v4l2_subdev_mbus_code_enum *code)
{
	if (code->index > 0)
		return -EINVAL;
	code->code = MEDIA_BUS_FMT_SBGGR10_1X10;
	return 0;
}

static int ov32b40_enum_frame_size(struct v4l2_subdev *sd,
				   struct v4l2_subdev_state *sd_state,
				   struct v4l2_subdev_frame_size_enum *fse)
{
	if (fse->index >= ARRAY_SIZE(supported_modes))
		return -EINVAL;
	if (fse->code != MEDIA_BUS_FMT_SBGGR10_1X10)
		return -EINVAL;

	fse->min_width = supported_modes[fse->index].width;
	fse->max_width = supported_modes[fse->index].width;
	fse->min_height = supported_modes[fse->index].height;
	fse->max_height = supported_modes[fse->index].height;
	return 0;
}

static int ov32b40_get_selection(struct v4l2_subdev *sd,
				 struct v4l2_subdev_state *sd_state,
				 struct v4l2_subdev_selection *sel)
{
	switch (sel->target) {
	case V4L2_SEL_TGT_CROP:
	case V4L2_SEL_TGT_CROP_DEFAULT:
	case V4L2_SEL_TGT_CROP_BOUNDS:
	case V4L2_SEL_TGT_NATIVE_SIZE:
		sel->r.left = 0;
		sel->r.top = 0;
		sel->r.width = OV32B40_NATIVE_WIDTH;
		sel->r.height = OV32B40_NATIVE_HEIGHT;
		return 0;
	default:
		return -EINVAL;
	}
}

static int ov32b40_set_pad_format(struct v4l2_subdev *sd,
				  struct v4l2_subdev_state *sd_state,
				  struct v4l2_subdev_format *fmt)
{
	struct ov32b40 *ov = to_ov32b40(sd);
	const struct ov32b40_mode *mode;
	struct v4l2_mbus_framefmt *framefmt;

	mutex_lock(&ov->mutex);
	mode = v4l2_find_nearest_size(supported_modes,
				      ARRAY_SIZE(supported_modes),
				      width, height,
				      fmt->format.width, fmt->format.height);
	ov32b40_update_pad_format(mode, &fmt->format);
	framefmt = v4l2_subdev_state_get_format(sd_state, fmt->pad);
	*framefmt = fmt->format;

	if (fmt->which == V4L2_SUBDEV_FORMAT_ACTIVE) {
		ov->cur_mode = mode;
		__v4l2_ctrl_modify_range(ov->vblank,
					 mode->vts_def - mode->height,
					 OV32B40_VTS_MAX - mode->height,
					 1, mode->vts_def - mode->height);
		__v4l2_ctrl_s_ctrl(ov->vblank, mode->vts_def - mode->height);
	}
	mutex_unlock(&ov->mutex);
	return 0;
}

static int ov32b40_set_stream(struct v4l2_subdev *sd, int enable)
{
	struct ov32b40 *ov = to_ov32b40(sd);
	int ret = 0;

	mutex_lock(&ov->mutex);
	if (ov->streaming == !!enable) {
		mutex_unlock(&ov->mutex);
		return 0;
	}

	if (enable) {
		ret = pm_runtime_resume_and_get(ov->dev);
		if (ret < 0)
			goto err_unlock;

		ret = ov32b40_write_regs(ov, ov32b40_init_regs,
					 ARRAY_SIZE(ov32b40_init_regs));
		if (ret)
			goto err_pm;

		ret = ov32b40_write_regs(ov, ov->cur_mode->regs,
					 ov->cur_mode->num_regs);
		if (ret)
			goto err_pm;

		/* Keep MIPI D-PHY below 1.5 Gbps/lane (0x0305=0x40) and scale PLL2 for 3264px */
		ov32b40_write_reg(ov, 0x0305, 0x40);
		if (ov->cur_mode->width == 3264)
			ov32b40_write_reg(ov, 0x0325, 0x90);
		ov32b40_write_reg(ov, 0x4837, 0x0e);
		ov32b40_write_reg(ov, 0x4885, 0x00);

		ret = __v4l2_ctrl_handler_setup(&ov->ctrl_handler);
		if (ret)
			goto err_pm;

		ret = ov32b40_write_reg(ov, OV32B40_REG_MODE_SELECT,
					OV32B40_MODE_STREAMING);
		if (ret)
			goto err_pm;

		{
			u8 r0100 = 0, r0305 = 0, r4800 = 0, r4837 = 0, r3808 = 0, r3809 = 0;
			ov32b40_read_reg(ov, 0x0100, &r0100);
			ov32b40_read_reg(ov, 0x0305, &r0305);
			ov32b40_read_reg(ov, 0x4800, &r4800);
			ov32b40_read_reg(ov, 0x4837, &r4837);
			ov32b40_read_reg(ov, 0x3808, &r3808);
			ov32b40_read_reg(ov, 0x3809, &r3809);
			dev_info(ov->dev, "stream ON %ux%u: 0100=%02x 0305=%02x 4800=%02x 4837=%02x w=%u\n",
				 ov->cur_mode->width, ov->cur_mode->height,
				 r0100, r0305, r4800, r4837, (r3808 << 8) | r3809);
		}
	} else {
		ov32b40_write_reg(ov, OV32B40_REG_MODE_SELECT,
				  OV32B40_MODE_STANDBY);
		pm_runtime_put(ov->dev);
	}

	ov->streaming = !!enable;
	mutex_unlock(&ov->mutex);
	return 0;

err_pm:
	pm_runtime_put(ov->dev);
err_unlock:
	mutex_unlock(&ov->mutex);
	return ret;
}

static const struct v4l2_subdev_video_ops ov32b40_video_ops = {
	.s_stream = ov32b40_set_stream,
};

static const struct v4l2_subdev_pad_ops ov32b40_pad_ops = {
	.enum_mbus_code = ov32b40_enum_mbus_code,
	.enum_frame_size = ov32b40_enum_frame_size,
	.get_fmt = v4l2_subdev_get_fmt,
	.set_fmt = ov32b40_set_pad_format,
	.get_selection = ov32b40_get_selection,
};

static const struct v4l2_subdev_ops ov32b40_subdev_ops = {
	.video = &ov32b40_video_ops,
	.pad = &ov32b40_pad_ops,
};

static const struct v4l2_subdev_internal_ops ov32b40_internal_ops = {
	.init_state = ov32b40_init_state,
};

static int ov32b40_probe(struct i2c_client *client)
{
	struct device *dev = &client->dev;
	struct ov32b40 *ov;
	unsigned int i;
	int ret;

	ov = devm_kzalloc(dev, sizeof(*ov), GFP_KERNEL);
	if (!ov)
		return -ENOMEM;

	ov->dev = dev;
	ov->cur_mode = &supported_modes[0];
	mutex_init(&ov->mutex);

	ov->xclk = devm_clk_get(dev, NULL);
	if (IS_ERR(ov->xclk))
		return dev_err_probe(dev, PTR_ERR(ov->xclk), "failed to get xclk\n");

	clk_set_rate(ov->xclk, OV32B40_XCLK_FREQ);

	ov->reset_gpio = devm_gpiod_get_optional(dev, "reset", GPIOD_OUT_HIGH);
	if (IS_ERR(ov->reset_gpio))
		return dev_err_probe(dev, PTR_ERR(ov->reset_gpio), "failed to get reset gpio\n");

	for (i = 0; i < OV32B40_NUM_SUPPLIES; i++)
		ov->supplies[i].supply = ov32b40_supply_names[i];

	ret = devm_regulator_bulk_get(dev, OV32B40_NUM_SUPPLIES, ov->supplies);
	if (ret)
		return dev_err_probe(dev, ret, "failed to get regulators\n");

	v4l2_i2c_subdev_init(&ov->sd, client, &ov32b40_subdev_ops);
	ov->sd.internal_ops = &ov32b40_internal_ops;
	ov->sd.flags |= V4L2_SUBDEV_FL_HAS_DEVNODE;
	ov->sd.entity.function = MEDIA_ENT_F_CAM_SENSOR;
	ov->pad.flags = MEDIA_PAD_FL_SOURCE;

	ret = ov32b40_power_on(dev);
	if (ret)
		return ret;

	ret = ov32b40_identify(ov);
	if (ret)
		goto err_power_off;

	ret = ov32b40_init_controls(ov);
	if (ret)
		goto err_power_off;

	ret = media_entity_pads_init(&ov->sd.entity, 1, &ov->pad);
	if (ret)
		goto err_ctrl;

	ret = v4l2_subdev_init_finalize(&ov->sd);
	if (ret)
		goto err_media;

	pm_runtime_set_active(dev);
	pm_runtime_enable(dev);
	pm_runtime_idle(dev);

	ret = v4l2_async_register_subdev_sensor(&ov->sd);
	if (ret) {
		dev_err(dev, "v4l2_async_register_subdev_sensor failed: %d\n", ret);
		goto err_pm;
	}

	return 0;

err_pm:
	pm_runtime_disable(dev);
	pm_runtime_set_suspended(dev);
	v4l2_subdev_cleanup(&ov->sd);
err_media:
	media_entity_cleanup(&ov->sd.entity);
err_ctrl:
	v4l2_ctrl_handler_free(&ov->ctrl_handler);
err_power_off:
	ov32b40_power_off(dev);
	return ret;
}

static void ov32b40_remove(struct i2c_client *client)
{
	struct v4l2_subdev *sd = i2c_get_clientdata(client);
	struct ov32b40 *ov = to_ov32b40(sd);

	v4l2_async_unregister_subdev(sd);
	v4l2_subdev_cleanup(sd);
	media_entity_cleanup(&sd->entity);
	v4l2_ctrl_handler_free(&ov->ctrl_handler);
	pm_runtime_disable(ov->dev);
	if (!pm_runtime_status_suspended(ov->dev))
		ov32b40_power_off(ov->dev);
	pm_runtime_set_suspended(ov->dev);
	mutex_destroy(&ov->mutex);
}

static DEFINE_RUNTIME_DEV_PM_OPS(ov32b40_pm_ops, ov32b40_power_off,
				 ov32b40_power_on, NULL);

static const struct of_device_id ov32b40_of_match[] = {
	{ .compatible = "ovti,ov32b40" },
	{ /* sentinel */ }
};
MODULE_DEVICE_TABLE(of, ov32b40_of_match);

static struct i2c_driver ov32b40_i2c_driver = {
	.driver = {
		.name = "ov32b40",
		.pm = pm_ptr(&ov32b40_pm_ops),
		.of_match_table = ov32b40_of_match,
	},
	.probe = ov32b40_probe,
	.remove = ov32b40_remove,
};
module_i2c_driver(ov32b40_i2c_driver);

MODULE_AUTHOR("Xiaomi 12X Mainline Port");
MODULE_DESCRIPTION("OmniVision OV32B40 32MP Front Camera V4L2 Driver");
MODULE_LICENSE("GPL");
