// SPDX-License-Identifier: GPL-2.0
/*
 * Samsung S5K5E9YX04 5MP Tele-Macro Camera V4L2 Subdev Driver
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

#include "s5k5e9_regs.h"

#define S5K5E9_REG_CHIP_ID_H		0x0000
#define S5K5E9_REG_CHIP_ID_L		0x0001
#define S5K5E9_CHIP_ID			0x559b

#define S5K5E9_REG_MODE_SELECT		0x0100
#define S5K5E9_MODE_STANDBY		0x00
#define S5K5E9_MODE_STREAMING		0x01

#define S5K5E9_REG_EXPOSURE_H		0x0202
#define S5K5E9_REG_EXPOSURE_L		0x0203
#define S5K5E9_EXPOSURE_MIN		4
#define S5K5E9_EXPOSURE_MAX_MARGIN	8

#define S5K5E9_REG_ANALOG_GAIN_H	0x0204
#define S5K5E9_REG_ANALOG_GAIN_L	0x0205
#define S5K5E9_ANA_GAIN_MIN		0x0020
#define S5K5E9_ANA_GAIN_MAX		0x0200
#define S5K5E9_ANA_GAIN_DEFAULT		0x0080

#define S5K5E9_REG_VTS_H		0x0340
#define S5K5E9_REG_VTS_L		0x0341
#define S5K5E9_VTS_MAX			0x7fff

#define S5K5E9_LINK_FREQ_438MHZ		438000000ULL
#define S5K5E9_PIXEL_RATE		189900000ULL
#define S5K5E9_XCLK_FREQ		19200000

#define S5K5E9_WIDTH			2592
#define S5K5E9_HEIGHT			1944
#define S5K5E9_HTS			3112
#define S5K5E9_VTS_DEF			2030

static const char * const s5k5e9_supply_names[] = {
	"avdd",
	"dvdd",
	"dovdd",
};

#define S5K5E9_NUM_SUPPLIES ARRAY_SIZE(s5k5e9_supply_names)

static const s64 link_freq_menu_items[] = {
	S5K5E9_LINK_FREQ_438MHZ,
};

struct s5k5e9 {
	struct v4l2_subdev sd;
	struct media_pad pad;
	struct device *dev;
	struct clk *xclk;
	struct gpio_desc *reset_gpio;
	struct regulator_bulk_data supplies[S5K5E9_NUM_SUPPLIES];

	struct v4l2_ctrl_handler ctrl_handler;
	struct v4l2_ctrl *link_freq;
	struct v4l2_ctrl *pixel_rate;
	struct v4l2_ctrl *vblank;
	struct v4l2_ctrl *hblank;
	struct v4l2_ctrl *exposure;
	struct v4l2_ctrl *analogue_gain;

	struct mutex mutex;
	bool streaming;
};

static inline struct s5k5e9 *to_s5k5e9(struct v4l2_subdev *sd)
{
	return container_of(sd, struct s5k5e9, sd);
}

static int s5k5e9_read_reg(struct s5k5e9 *s5k, u16 reg, u8 *val)
{
	struct i2c_client *client = v4l2_get_subdevdata(&s5k->sd);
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
	return ret == 2 ? 0 : (ret < 0 ? ret : -EIO);
}

static int s5k5e9_write_reg(struct s5k5e9 *s5k, u16 reg, u8 val)
{
	struct i2c_client *client = v4l2_get_subdevdata(&s5k->sd);
	u8 buf[3] = { reg >> 8, reg & 0xff, val };
	int ret = i2c_master_send(client, buf, 3);

	return ret == 3 ? 0 : (ret < 0 ? ret : -EIO);
}

static int s5k5e9_write_regs(struct s5k5e9 *s5k,
			     const struct s5k5e9_reg *regs, u32 len)
{
	u32 i;
	int ret;

	for (i = 0; i < len; i++) {
		ret = s5k5e9_write_reg(s5k, regs[i].addr, regs[i].val);
		if (ret)
			return ret;
	}
	return 0;
}

static int s5k5e9_power_on(struct device *dev)
{
	struct v4l2_subdev *sd = dev_get_drvdata(dev);
	struct s5k5e9 *s5k = to_s5k5e9(sd);
	int ret;

	if (s5k->reset_gpio)
		gpiod_set_value_cansleep(s5k->reset_gpio, 1);

	ret = regulator_bulk_enable(S5K5E9_NUM_SUPPLIES, s5k->supplies);
	if (ret)
		return ret;

	ret = clk_prepare_enable(s5k->xclk);
	if (ret) {
		regulator_bulk_disable(S5K5E9_NUM_SUPPLIES, s5k->supplies);
		return ret;
	}

	usleep_range(2000, 3000);
	if (s5k->reset_gpio)
		gpiod_set_value_cansleep(s5k->reset_gpio, 0);
	usleep_range(5000, 6000);
	return 0;
}

static int s5k5e9_power_off(struct device *dev)
{
	struct v4l2_subdev *sd = dev_get_drvdata(dev);
	struct s5k5e9 *s5k = to_s5k5e9(sd);

	if (s5k->reset_gpio)
		gpiod_set_value_cansleep(s5k->reset_gpio, 1);
	clk_disable_unprepare(s5k->xclk);
	regulator_bulk_disable(S5K5E9_NUM_SUPPLIES, s5k->supplies);
	return 0;
}

static int s5k5e9_identify(struct s5k5e9 *s5k)
{
	u8 hi = 0, lo = 0;
	u16 id;
	int ret;

	ret = s5k5e9_read_reg(s5k, S5K5E9_REG_CHIP_ID_H, &hi);
	if (ret)
		return ret;
	ret = s5k5e9_read_reg(s5k, S5K5E9_REG_CHIP_ID_L, &lo);
	if (ret)
		return ret;

	id = ((u16)hi << 8) | lo;
	if (id != S5K5E9_CHIP_ID) {
		dev_err(s5k->dev, "chip id mismatch: 0x%04x != 0x%04x\n", id, S5K5E9_CHIP_ID);
		return -ENXIO;
	}
	dev_info(s5k->dev, "S5K5E9 detected (chip_id=0x%04x)\n", id);
	return 0;
}

static int s5k5e9_set_ctrl(struct v4l2_ctrl *ctrl)
{
	struct s5k5e9 *s5k = container_of(ctrl->handler, struct s5k5e9, ctrl_handler);
	int ret = 0;

	if (ctrl->id == V4L2_CID_VBLANK) {
		s64 exp_max = S5K5E9_HEIGHT + ctrl->val - S5K5E9_EXPOSURE_MAX_MARGIN;
		__v4l2_ctrl_modify_range(s5k->exposure, S5K5E9_EXPOSURE_MIN,
					 exp_max, 1, exp_max);
	}

	if (!pm_runtime_get_if_in_use(s5k->dev))
		return 0;

	switch (ctrl->id) {
	case V4L2_CID_EXPOSURE:
		ret = s5k5e9_write_reg(s5k, S5K5E9_REG_EXPOSURE_H, (ctrl->val >> 8) & 0xff);
		if (!ret)
			ret = s5k5e9_write_reg(s5k, S5K5E9_REG_EXPOSURE_L, ctrl->val & 0xff);
		break;
	case V4L2_CID_ANALOGUE_GAIN:
		ret = s5k5e9_write_reg(s5k, S5K5E9_REG_ANALOG_GAIN_H, (ctrl->val >> 8) & 0xff);
		if (!ret)
			ret = s5k5e9_write_reg(s5k, S5K5E9_REG_ANALOG_GAIN_L, ctrl->val & 0xff);
		break;
	case V4L2_CID_VBLANK: {
		u32 vts = S5K5E9_HEIGHT + ctrl->val;
		ret = s5k5e9_write_reg(s5k, S5K5E9_REG_VTS_H, (vts >> 8) & 0xff);
		if (!ret)
			ret = s5k5e9_write_reg(s5k, S5K5E9_REG_VTS_L, vts & 0xff);
		break;
	}
	default:
		ret = -EINVAL;
		break;
	}

	pm_runtime_put(s5k->dev);
	return ret;
}

static const struct v4l2_ctrl_ops s5k5e9_ctrl_ops = {
	.s_ctrl = s5k5e9_set_ctrl,
};

static int s5k5e9_init_controls(struct s5k5e9 *s5k)
{
	struct v4l2_ctrl_handler *hdl = &s5k->ctrl_handler;
	struct v4l2_fwnode_device_properties props;
	int ret;

	ret = v4l2_ctrl_handler_init(hdl, 8);
	if (ret)
		return ret;
	hdl->lock = &s5k->mutex;

	s5k->link_freq = v4l2_ctrl_new_int_menu(hdl, NULL, V4L2_CID_LINK_FREQ,
						ARRAY_SIZE(link_freq_menu_items) - 1,
						0, link_freq_menu_items);
	if (s5k->link_freq)
		s5k->link_freq->flags |= V4L2_CTRL_FLAG_READ_ONLY;

	s5k->pixel_rate = v4l2_ctrl_new_std(hdl, NULL, V4L2_CID_PIXEL_RATE,
					    S5K5E9_PIXEL_RATE, S5K5E9_PIXEL_RATE,
					    1, S5K5E9_PIXEL_RATE);

	s5k->hblank = v4l2_ctrl_new_std(hdl, NULL, V4L2_CID_HBLANK,
					S5K5E9_HTS - S5K5E9_WIDTH,
					S5K5E9_HTS - S5K5E9_WIDTH,
					1, S5K5E9_HTS - S5K5E9_WIDTH);
	if (s5k->hblank)
		s5k->hblank->flags |= V4L2_CTRL_FLAG_READ_ONLY;

	s5k->vblank = v4l2_ctrl_new_std(hdl, &s5k5e9_ctrl_ops, V4L2_CID_VBLANK,
					S5K5E9_VTS_DEF - S5K5E9_HEIGHT,
					S5K5E9_VTS_MAX - S5K5E9_HEIGHT,
					1, S5K5E9_VTS_DEF - S5K5E9_HEIGHT);

	s5k->exposure = v4l2_ctrl_new_std(hdl, &s5k5e9_ctrl_ops, V4L2_CID_EXPOSURE,
					  S5K5E9_EXPOSURE_MIN,
					  S5K5E9_VTS_DEF - S5K5E9_EXPOSURE_MAX_MARGIN,
					  1, S5K5E9_VTS_DEF - 32);

	s5k->analogue_gain = v4l2_ctrl_new_std(hdl, &s5k5e9_ctrl_ops, V4L2_CID_ANALOGUE_GAIN,
					       S5K5E9_ANA_GAIN_MIN, S5K5E9_ANA_GAIN_MAX,
					       1, S5K5E9_ANA_GAIN_DEFAULT);

	if (!v4l2_fwnode_device_parse(s5k->dev, &props))
		v4l2_ctrl_new_fwnode_properties(hdl, &s5k5e9_ctrl_ops, &props);

	if (hdl->error) {
		ret = hdl->error;
		v4l2_ctrl_handler_free(hdl);
		return ret;
	}
	s5k->sd.ctrl_handler = hdl;
	return 0;
}

static void s5k5e9_fill_fmt(struct v4l2_mbus_framefmt *fmt)
{
	fmt->width = S5K5E9_WIDTH;
	fmt->height = S5K5E9_HEIGHT;
	fmt->code = MEDIA_BUS_FMT_SGRBG10_1X10;
	fmt->field = V4L2_FIELD_NONE;
	fmt->colorspace = V4L2_COLORSPACE_RAW;
}

static int s5k5e9_init_state(struct v4l2_subdev *sd, struct v4l2_subdev_state *sd_state)
{
	s5k5e9_fill_fmt(v4l2_subdev_state_get_format(sd_state, 0));
	return 0;
}

static int s5k5e9_enum_mbus_code(struct v4l2_subdev *sd, struct v4l2_subdev_state *sd_state,
				 struct v4l2_subdev_mbus_code_enum *code)
{
	if (code->index > 0)
		return -EINVAL;
	code->code = MEDIA_BUS_FMT_SGRBG10_1X10;
	return 0;
}

static int s5k5e9_enum_frame_size(struct v4l2_subdev *sd, struct v4l2_subdev_state *sd_state,
				  struct v4l2_subdev_frame_size_enum *fse)
{
	if (fse->index > 0 || fse->code != MEDIA_BUS_FMT_SGRBG10_1X10)
		return -EINVAL;
	fse->min_width = fse->max_width = S5K5E9_WIDTH;
	fse->min_height = fse->max_height = S5K5E9_HEIGHT;
	return 0;
}

static int s5k5e9_get_selection(struct v4l2_subdev *sd, struct v4l2_subdev_state *sd_state,
				struct v4l2_subdev_selection *sel)
{
	switch (sel->target) {
	case V4L2_SEL_TGT_CROP:
	case V4L2_SEL_TGT_CROP_DEFAULT:
	case V4L2_SEL_TGT_CROP_BOUNDS:
	case V4L2_SEL_TGT_NATIVE_SIZE:
		sel->r.left = 0;
		sel->r.top = 0;
		sel->r.width = S5K5E9_WIDTH;
		sel->r.height = S5K5E9_HEIGHT;
		return 0;
	default:
		return -EINVAL;
	}
}

static int s5k5e9_set_fmt(struct v4l2_subdev *sd, struct v4l2_subdev_state *sd_state,
			  struct v4l2_subdev_format *fmt)
{
	s5k5e9_fill_fmt(&fmt->format);
	*v4l2_subdev_state_get_format(sd_state, fmt->pad) = fmt->format;
	return 0;
}

static int s5k5e9_set_stream(struct v4l2_subdev *sd, int enable)
{
	struct s5k5e9 *s5k = to_s5k5e9(sd);
	int ret = 0;

	mutex_lock(&s5k->mutex);
	if (s5k->streaming == !!enable) {
		mutex_unlock(&s5k->mutex);
		return 0;
	}

	if (enable) {
		ret = pm_runtime_resume_and_get(s5k->dev);
		if (ret < 0)
			goto err_unlock;
		ret = s5k5e9_write_regs(s5k, s5k5e9_init_regs, ARRAY_SIZE(s5k5e9_init_regs));
		if (ret)
			goto err_pm;
		ret = s5k5e9_write_regs(s5k, s5k5e9_mode_2592x1944_regs,
					ARRAY_SIZE(s5k5e9_mode_2592x1944_regs));
		if (ret)
			goto err_pm;
		ret = __v4l2_ctrl_handler_setup(&s5k->ctrl_handler);
		if (ret)
			goto err_pm;
		ret = s5k5e9_write_reg(s5k, S5K5E9_REG_MODE_SELECT, S5K5E9_MODE_STREAMING);
		if (ret)
			goto err_pm;
		dev_info(s5k->dev, "S5K5E9 stream ON 2592x1944\n");
	} else {
		s5k5e9_write_reg(s5k, S5K5E9_REG_MODE_SELECT, S5K5E9_MODE_STANDBY);
		pm_runtime_put(s5k->dev);
	}

	s5k->streaming = !!enable;
	mutex_unlock(&s5k->mutex);
	return 0;

err_pm:
	pm_runtime_put(s5k->dev);
err_unlock:
	mutex_unlock(&s5k->mutex);
	return ret;
}

static const struct v4l2_subdev_video_ops s5k5e9_video_ops = {
	.s_stream = s5k5e9_set_stream,
};

static const struct v4l2_subdev_pad_ops s5k5e9_pad_ops = {
	.enum_mbus_code = s5k5e9_enum_mbus_code,
	.enum_frame_size = s5k5e9_enum_frame_size,
	.get_fmt = v4l2_subdev_get_fmt,
	.set_fmt = s5k5e9_set_fmt,
	.get_selection = s5k5e9_get_selection,
};

static const struct v4l2_subdev_ops s5k5e9_subdev_ops = {
	.video = &s5k5e9_video_ops,
	.pad = &s5k5e9_pad_ops,
};

static const struct v4l2_subdev_internal_ops s5k5e9_internal_ops = {
	.init_state = s5k5e9_init_state,
};

static int s5k5e9_probe(struct i2c_client *client)
{
	struct device *dev = &client->dev;
	struct s5k5e9 *s5k;
	unsigned int i;
	int ret;

	s5k = devm_kzalloc(dev, sizeof(*s5k), GFP_KERNEL);
	if (!s5k)
		return -ENOMEM;

	s5k->dev = dev;
	mutex_init(&s5k->mutex);

	s5k->xclk = devm_clk_get(dev, NULL);
	if (IS_ERR(s5k->xclk))
		return dev_err_probe(dev, PTR_ERR(s5k->xclk), "xclk\n");
	clk_set_rate(s5k->xclk, S5K5E9_XCLK_FREQ);

	s5k->reset_gpio = devm_gpiod_get_optional(dev, "reset", GPIOD_OUT_HIGH);
	if (IS_ERR(s5k->reset_gpio))
		return dev_err_probe(dev, PTR_ERR(s5k->reset_gpio), "reset\n");

	for (i = 0; i < S5K5E9_NUM_SUPPLIES; i++)
		s5k->supplies[i].supply = s5k5e9_supply_names[i];
	ret = devm_regulator_bulk_get(dev, S5K5E9_NUM_SUPPLIES, s5k->supplies);
	if (ret)
		return dev_err_probe(dev, ret, "regulators\n");

	v4l2_i2c_subdev_init(&s5k->sd, client, &s5k5e9_subdev_ops);
	s5k->sd.internal_ops = &s5k5e9_internal_ops;
	s5k->sd.flags |= V4L2_SUBDEV_FL_HAS_DEVNODE;
	s5k->sd.entity.function = MEDIA_ENT_F_CAM_SENSOR;
	s5k->pad.flags = MEDIA_PAD_FL_SOURCE;

	ret = s5k5e9_power_on(dev);
	if (ret)
		return ret;
	ret = s5k5e9_identify(s5k);
	if (ret)
		goto err_pwr;
	ret = s5k5e9_init_controls(s5k);
	if (ret)
		goto err_pwr;
	ret = media_entity_pads_init(&s5k->sd.entity, 1, &s5k->pad);
	if (ret)
		goto err_ctrl;
	ret = v4l2_subdev_init_finalize(&s5k->sd);
	if (ret)
		goto err_media;

	pm_runtime_set_active(dev);
	pm_runtime_enable(dev);
	pm_runtime_idle(dev);

	ret = v4l2_async_register_subdev_sensor(&s5k->sd);
	if (ret)
		goto err_pm;
	return 0;

err_pm:
	pm_runtime_disable(dev);
	pm_runtime_set_suspended(dev);
	v4l2_subdev_cleanup(&s5k->sd);
err_media:
	media_entity_cleanup(&s5k->sd.entity);
err_ctrl:
	v4l2_ctrl_handler_free(&s5k->ctrl_handler);
err_pwr:
	s5k5e9_power_off(dev);
	return ret;
}

static void s5k5e9_remove(struct i2c_client *client)
{
	struct v4l2_subdev *sd = i2c_get_clientdata(client);
	struct s5k5e9 *s5k = to_s5k5e9(sd);

	v4l2_async_unregister_subdev(sd);
	v4l2_subdev_cleanup(sd);
	media_entity_cleanup(&sd->entity);
	v4l2_ctrl_handler_free(&s5k->ctrl_handler);
	pm_runtime_disable(s5k->dev);
	if (!pm_runtime_status_suspended(s5k->dev))
		s5k5e9_power_off(s5k->dev);
	pm_runtime_set_suspended(s5k->dev);
	mutex_destroy(&s5k->mutex);
}

static DEFINE_RUNTIME_DEV_PM_OPS(s5k5e9_pm_ops, s5k5e9_power_off, s5k5e9_power_on, NULL);

static const struct of_device_id s5k5e9_of_match[] = {
	{ .compatible = "samsung,s5k5e9" },
	{ /* sentinel */ }
};
MODULE_DEVICE_TABLE(of, s5k5e9_of_match);

static struct i2c_driver s5k5e9_i2c_driver = {
	.driver = {
		.name = "s5k5e9",
		.pm = pm_ptr(&s5k5e9_pm_ops),
		.of_match_table = s5k5e9_of_match,
	},
	.probe = s5k5e9_probe,
	.remove = s5k5e9_remove,
};
module_i2c_driver(s5k5e9_i2c_driver);

MODULE_AUTHOR("Xiaomi 12X Mainline Port");
MODULE_DESCRIPTION("Samsung S5K5E9 5MP Tele-Macro Camera V4L2 Driver");
MODULE_LICENSE("GPL");
