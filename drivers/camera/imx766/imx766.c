// SPDX-License-Identifier: GPL-2.0
/*
 * Sony IMX766 50MP Main Camera V4L2 Subdev Driver (4-lane D-PHY bringup)
 * Bringup driver for Xiaomi 12X (psyche / SM8250) on Mainline Linux 7.3
 */

#include <linux/clk.h>
#include <linux/delay.h>
#include <linux/firmware.h>
#include <linux/gpio/consumer.h>
#include <linux/i2c.h>
#include <linux/module.h>
#include <linux/pm_runtime.h>
#include <linux/regulator/consumer.h>
#include <linux/workqueue.h>
#include <media/v4l2-ctrls.h>
#include <media/v4l2-device.h>
#include <media/v4l2-fwnode.h>
#include <media/v4l2-subdev.h>

#include "imx766_regs.h"

#define IMX766_REG_CHIP_ID_H		0x0016
#define IMX766_REG_CHIP_ID_L		0x0017
#define IMX766_CHIP_ID			0x0766

#define IMX766_REG_MODE_SELECT		0x0100
#define IMX766_MODE_STANDBY		0x00
#define IMX766_MODE_STREAMING		0x01

#define IMX766_REG_EXPOSURE_H		0x0202
#define IMX766_REG_EXPOSURE_L		0x0203
#define IMX766_EXPOSURE_MIN		4
#define IMX766_EXPOSURE_MAX_MARGIN	16

#define IMX766_REG_ANALOG_GAIN_H	0x0204
#define IMX766_REG_ANALOG_GAIN_L	0x0205
/* Expose linear 1/16x gain (16 = 1.0x .. 256 = 16.0x) for libcamera SoftISP */
#define IMX766_ANA_GAIN_MIN		16
#define IMX766_ANA_GAIN_MAX		352
#define IMX766_ANA_GAIN_DEFAULT		64

#define IMX766_REG_VTS_H		0x0340
#define IMX766_REG_VTS_L		0x0341
#define IMX766_VTS_MAX			0x7fff

#define IMX766_LINK_FREQ_835MHZ		835200000ULL
#define IMX766_PIXEL_RATE		4000000000ULL
#define IMX766_XCLK_FREQ		19200000

#define IMX766_NATIVE_WIDTH		8192
#define IMX766_NATIVE_HEIGHT		6144

#define BU24618_I2C_ADDR		0x3e
#define IMX766_EEPROM_I2C_ADDR		0x50
#define IMX766_EEPROM_OIS_FLAG_ADDR	0x20ee
#define IMX766_EEPROM_OIS_CAL_ADDR	0x20f0
#define IMX766_EEPROM_OIS_CAL_LEN	38 /* 19 x 16-bit words -> BU24618 0x1dc0..0x1de4 */
#define BU24618_FW_PROG			"qcom/sm8250/psyche_wide_bu24618_ois.prog"
#define BU24618_FW_COEFF		"qcom/sm8250/psyche_wide_bu24618_ois.coeff"
#define BU24618_FW_MEM			"qcom/sm8250/psyche_wide_bu24618_ois.mem"

static const char * const imx766_supply_names[] = {
	"avdd",
	"dvdd",
	"dovdd",
	"vcustom1",
	"vcustom2",
};

#define IMX766_NUM_SUPPLIES ARRAY_SIZE(imx766_supply_names)

static const s64 link_freq_menu_items[] = {
	IMX766_LINK_FREQ_835MHZ,
};

struct imx766_mode {
	u32 width;
	u32 height;
	u32 hts;
	u32 vts_min;
	u32 vts_def;
	const struct imx766_reg *regs;
	u32 num_regs;
};

static const struct imx766_mode supported_modes[] = {
	{
		.width = 2048,
		.height = 1536,
		.hts = 11136,
		.vts_min = 2328,
		.vts_def = 2328, /* Full-FOV 4:3 (4x4 binned), 60 fps */
		.regs = imx766_mode_1920x1080_regs,
		.num_regs = ARRAY_SIZE(imx766_mode_1920x1080_regs),
	},
	{
		.width = 1920,
		.height = 1080,
		.hts = 11136,
		.vts_min = 1164,
		.vts_def = 2328, /* 1080p 16:9, 60 fps default (supports up to 120 fps) */
		.regs = imx766_mode_1920x1080_regs,
		.num_regs = ARRAY_SIZE(imx766_mode_1920x1080_regs),
	},
	{
		.width = 4096,
		.height = 3072,
		.hts = 15616,
		.vts_min = 3224,
		.vts_def = 3224, /* 12.6MP 4:3 / 4K UHD (2x2 QBC binned), ~24 fps */
		.regs = imx766_mode_4096x3072_regs,
		.num_regs = ARRAY_SIZE(imx766_mode_4096x3072_regs),
	},
};

struct imx766 {
	struct v4l2_subdev sd;
	struct media_pad pad;
	struct device *dev;
	struct clk *xclk;
	struct gpio_desc *reset_gpio;
	struct regulator_bulk_data supplies[IMX766_NUM_SUPPLIES];

	struct v4l2_ctrl_handler ctrl_handler;
	struct v4l2_ctrl *link_freq;
	struct v4l2_ctrl *pixel_rate;
	struct v4l2_ctrl *vblank;
	struct v4l2_ctrl *hblank;
	struct v4l2_ctrl *exposure;
	struct v4l2_ctrl *analogue_gain;

	const struct imx766_mode *cur_mode;
	struct mutex mutex;
	bool streaming;
	struct work_struct ois_work;
};

static inline struct imx766 *to_imx766(struct v4l2_subdev *sd)
{
	return container_of(sd, struct imx766, sd);
}

static int imx766_read_reg(struct imx766 *imx, u16 reg, u8 *val)
{
	struct i2c_client *client = v4l2_get_subdevdata(&imx->sd);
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

static int imx766_write_reg(struct imx766 *imx, u16 reg, u8 val)
{
	struct i2c_client *client = v4l2_get_subdevdata(&imx->sd);
	u8 buf[3] = { reg >> 8, reg & 0xff, val };
	int ret = i2c_master_send(client, buf, 3);

	return ret == 3 ? 0 : (ret < 0 ? ret : -EIO);
}

static int imx766_write_regs(struct imx766 *imx,
			     const struct imx766_reg *regs, u32 len)
{
	u32 i;
	int ret;

	for (i = 0; i < len; i++) {
		ret = imx766_write_reg(imx, regs[i].addr, regs[i].val);
		if (ret)
			return ret;
	}
	return 0;
}

static int imx766_power_on(struct device *dev)
{
	struct v4l2_subdev *sd = dev_get_drvdata(dev);
	struct imx766 *imx = to_imx766(sd);
	int ret;

	if (imx->reset_gpio)
		gpiod_set_value_cansleep(imx->reset_gpio, 1);

	ret = regulator_bulk_enable(IMX766_NUM_SUPPLIES, imx->supplies);
	if (ret)
		return ret;

	ret = clk_prepare_enable(imx->xclk);
	if (ret) {
		regulator_bulk_disable(IMX766_NUM_SUPPLIES, imx->supplies);
		return ret;
	}

	usleep_range(3000, 4000);
	if (imx->reset_gpio)
		gpiod_set_value_cansleep(imx->reset_gpio, 0);
	usleep_range(8000, 10000);
	return 0;
}

static int imx766_power_off(struct device *dev)
{
	struct v4l2_subdev *sd = dev_get_drvdata(dev);
	struct imx766 *imx = to_imx766(sd);

	if (imx->reset_gpio)
		gpiod_set_value_cansleep(imx->reset_gpio, 1);
	clk_disable_unprepare(imx->xclk);
	regulator_bulk_disable(IMX766_NUM_SUPPLIES, imx->supplies);
	return 0;
}

static int imx766_identify(struct imx766 *imx)
{
	u8 hi = 0, lo = 0;
	u16 id;
	int ret;

	ret = imx766_read_reg(imx, IMX766_REG_CHIP_ID_H, &hi);
	if (ret)
		return ret;
	ret = imx766_read_reg(imx, IMX766_REG_CHIP_ID_L, &lo);
	if (ret)
		return ret;

	id = ((u16)hi << 8) | lo;
	if (id != IMX766_CHIP_ID) {
		dev_err(imx->dev, "chip id mismatch: 0x%04x != 0x%04x\n", id, IMX766_CHIP_ID);
		return -ENXIO;
	}
	dev_info(imx->dev, "IMX766 detected (chip_id=0x%04x)\n", id);
	return 0;
}

static int imx766_set_ctrl(struct v4l2_ctrl *ctrl)
{
	struct imx766 *imx = container_of(ctrl->handler, struct imx766, ctrl_handler);
	int ret = 0;

	if (ctrl->id == V4L2_CID_VBLANK) {
		s64 exp_max = imx->cur_mode->height + ctrl->val - IMX766_EXPOSURE_MAX_MARGIN;
		__v4l2_ctrl_modify_range(imx->exposure, IMX766_EXPOSURE_MIN,
					 exp_max, 1, exp_max);
	}

	if (!pm_runtime_get_if_in_use(imx->dev))
		return 0;

	switch (ctrl->id) {
	case V4L2_CID_EXPOSURE:
		imx766_write_reg(imx, 0x0104, 0x01);
		ret = imx766_write_reg(imx, IMX766_REG_EXPOSURE_H, (ctrl->val >> 8) & 0xff);
		if (!ret)
			ret = imx766_write_reg(imx, IMX766_REG_EXPOSURE_L, ctrl->val & 0xff);
		imx766_write_reg(imx, 0x0104, 0x00);
		break;
	case V4L2_CID_ANALOGUE_GAIN: {
		/* Sony IMX766: gain = 1024 / (1024 - reg), ctrl->val is gain * 16 (16=1x .. 352=22x) */
		u32 val = max_t(u32, ctrl->val, 16);
		u32 reg = 1024 - (1024 * 16) / val;
		/* Symmetric 4-channel digital gain (GR, R, B, GB) for bright indoor scenes without tint */
		u16 dgain = (val > 96) ? ((val * 256) / 96) : 256;
		if (reg > 978)
			reg = 978;
		if (dgain > 0x0300)
			dgain = 0x0300;
		imx766_write_reg(imx, 0x0104, 0x01);
		ret = imx766_write_reg(imx, IMX766_REG_ANALOG_GAIN_H, (reg >> 8) & 0x07);
		if (!ret)
			ret = imx766_write_reg(imx, IMX766_REG_ANALOG_GAIN_L, reg & 0xff);
		if (!ret) {
			/* Write ALL 4 Bayer channels equally: 0x020e=GR, 0x0210=R, 0x0212=B, 0x0214=GB */
			u8 dh = (dgain >> 8) & 0xff;
			u8 dl = dgain & 0xff;
			imx766_write_reg(imx, 0x020e, dh);
			imx766_write_reg(imx, 0x020f, dl);
			imx766_write_reg(imx, 0x0210, dh);
			imx766_write_reg(imx, 0x0211, dl);
			imx766_write_reg(imx, 0x0212, dh);
			imx766_write_reg(imx, 0x0213, dl);
			imx766_write_reg(imx, 0x0214, dh);
			imx766_write_reg(imx, 0x0215, dl);
		}
		imx766_write_reg(imx, 0x0104, 0x00);
		break;
	}
	case V4L2_CID_VBLANK: {
		u32 vts = imx->cur_mode->height + ctrl->val;
		imx766_write_reg(imx, 0x0104, 0x01);
		ret = imx766_write_reg(imx, IMX766_REG_VTS_H, (vts >> 8) & 0xff);
		if (!ret)
			ret = imx766_write_reg(imx, IMX766_REG_VTS_L, vts & 0xff);
		imx766_write_reg(imx, 0x0104, 0x00);
		break;
	}
	default:
		ret = -EINVAL;
		break;
	}

	pm_runtime_put(imx->dev);
	return ret;
}

static const struct v4l2_ctrl_ops imx766_ctrl_ops = {
	.s_ctrl = imx766_set_ctrl,
};

static int imx766_init_controls(struct imx766 *imx)
{
	struct v4l2_ctrl_handler *hdl = &imx->ctrl_handler;
	struct v4l2_fwnode_device_properties props;
	const struct imx766_mode *mode = imx->cur_mode;
	int ret;

	ret = v4l2_ctrl_handler_init(hdl, 8);
	if (ret)
		return ret;
	hdl->lock = &imx->mutex;

	imx->link_freq = v4l2_ctrl_new_int_menu(hdl, NULL, V4L2_CID_LINK_FREQ,
						ARRAY_SIZE(link_freq_menu_items) - 1,
						0, link_freq_menu_items);
	if (imx->link_freq)
		imx->link_freq->flags |= V4L2_CTRL_FLAG_READ_ONLY;

	imx->pixel_rate = v4l2_ctrl_new_std(hdl, NULL, V4L2_CID_PIXEL_RATE,
					    IMX766_PIXEL_RATE, IMX766_PIXEL_RATE,
					    1, IMX766_PIXEL_RATE);

	imx->hblank = v4l2_ctrl_new_std(hdl, NULL, V4L2_CID_HBLANK,
					mode->hts - mode->width,
					mode->hts - mode->width,
					1, mode->hts - mode->width);
	if (imx->hblank)
		imx->hblank->flags |= V4L2_CTRL_FLAG_READ_ONLY;

	imx->vblank = v4l2_ctrl_new_std(hdl, &imx766_ctrl_ops, V4L2_CID_VBLANK,
					mode->vts_min - mode->height,
					IMX766_VTS_MAX - mode->height,
					1, mode->vts_def - mode->height);

	imx->exposure = v4l2_ctrl_new_std(hdl, &imx766_ctrl_ops, V4L2_CID_EXPOSURE,
					  IMX766_EXPOSURE_MIN,
					  mode->vts_def - IMX766_EXPOSURE_MAX_MARGIN,
					  1, mode->vts_def - 32);

	imx->analogue_gain = v4l2_ctrl_new_std(hdl, &imx766_ctrl_ops, V4L2_CID_ANALOGUE_GAIN,
					       IMX766_ANA_GAIN_MIN, IMX766_ANA_GAIN_MAX,
					       1, IMX766_ANA_GAIN_DEFAULT);

	if (!v4l2_fwnode_device_parse(imx->dev, &props))
		v4l2_ctrl_new_fwnode_properties(hdl, &imx766_ctrl_ops, &props);

	if (hdl->error) {
		ret = hdl->error;
		v4l2_ctrl_handler_free(hdl);
		return ret;
	}
	imx->sd.ctrl_handler = hdl;
	return 0;
}

static void imx766_fill_fmt(const struct imx766_mode *mode,
			    struct v4l2_mbus_framefmt *fmt)
{
	fmt->width = mode->width;
	fmt->height = mode->height;
	fmt->code = MEDIA_BUS_FMT_SBGGR10_1X10;
	fmt->field = V4L2_FIELD_NONE;
	fmt->colorspace = V4L2_COLORSPACE_RAW;
}

static int imx766_init_state(struct v4l2_subdev *sd, struct v4l2_subdev_state *sd_state)
{
	imx766_fill_fmt(&supported_modes[0], v4l2_subdev_state_get_format(sd_state, 0));
	return 0;
}

static int imx766_enum_mbus_code(struct v4l2_subdev *sd, struct v4l2_subdev_state *sd_state,
				 struct v4l2_subdev_mbus_code_enum *code)
{
	if (code->index > 0)
		return -EINVAL;
	code->code = MEDIA_BUS_FMT_SBGGR10_1X10;
	return 0;
}

static int imx766_enum_frame_size(struct v4l2_subdev *sd, struct v4l2_subdev_state *sd_state,
				  struct v4l2_subdev_frame_size_enum *fse)
{
	if (fse->index >= ARRAY_SIZE(supported_modes) ||
	    fse->code != MEDIA_BUS_FMT_SBGGR10_1X10)
		return -EINVAL;
	fse->min_width = fse->max_width = supported_modes[fse->index].width;
	fse->min_height = fse->max_height = supported_modes[fse->index].height;
	return 0;
}

static int imx766_get_selection(struct v4l2_subdev *sd, struct v4l2_subdev_state *sd_state,
				struct v4l2_subdev_selection *sel)
{
	switch (sel->target) {
	case V4L2_SEL_TGT_CROP:
	case V4L2_SEL_TGT_CROP_DEFAULT:
	case V4L2_SEL_TGT_CROP_BOUNDS:
	case V4L2_SEL_TGT_NATIVE_SIZE:
		sel->r.left = 0;
		sel->r.top = 0;
		sel->r.width = IMX766_NATIVE_WIDTH;
		sel->r.height = IMX766_NATIVE_HEIGHT;
		return 0;
	default:
		return -EINVAL;
	}
}

static int imx766_set_fmt(struct v4l2_subdev *sd, struct v4l2_subdev_state *sd_state,
			  struct v4l2_subdev_format *fmt)
{
	struct imx766 *imx = to_imx766(sd);
	const struct imx766_mode *mode;

	mutex_lock(&imx->mutex);
	mode = v4l2_find_nearest_size(supported_modes, ARRAY_SIZE(supported_modes),
				      width, height, fmt->format.width, fmt->format.height);
	imx766_fill_fmt(mode, &fmt->format);
	*v4l2_subdev_state_get_format(sd_state, fmt->pad) = fmt->format;
	if (fmt->which == V4L2_SUBDEV_FORMAT_ACTIVE) {
		imx->cur_mode = mode;
		__v4l2_ctrl_modify_range(imx->hblank,
					 mode->hts - mode->width,
					 mode->hts - mode->width,
					 1, mode->hts - mode->width);
		__v4l2_ctrl_modify_range(imx->vblank,
					 mode->vts_min - mode->height,
					 IMX766_VTS_MAX - mode->height,
					 1, mode->vts_def - mode->height);
		__v4l2_ctrl_s_ctrl(imx->vblank, mode->vts_def - mode->height);
	}
	mutex_unlock(&imx->mutex);
	return 0;
}

static int imx766_ois_write_reg(struct i2c_adapter *adap, u16 reg, u8 val)
{
	u8 buf[3] = { reg >> 8, reg & 0xff, val };
	struct i2c_msg msg = {
		.addr = BU24618_I2C_ADDR,
		.flags = 0,
		.len = sizeof(buf),
		.buf = buf,
	};
	return i2c_transfer(adap, &msg, 1) == 1 ? 0 : -EIO;
}

static int imx766_ois_write_reg16(struct i2c_adapter *adap, u16 reg, u16 val)
{
	u8 buf[4] = { reg >> 8, reg & 0xff, val >> 8, val & 0xff };
	struct i2c_msg msg = {
		.addr = BU24618_I2C_ADDR,
		.flags = 0,
		.len = sizeof(buf),
		.buf = buf,
	};
	return i2c_transfer(adap, &msg, 1) == 1 ? 0 : -EIO;
}

static int imx766_ois_read_regs(struct i2c_adapter *adap, u16 reg, u8 *val, size_t len)
{
	u8 addr_buf[2] = { reg >> 8, reg & 0xff };
	struct i2c_msg msgs[2] = {
		{ .addr = BU24618_I2C_ADDR, .flags = 0, .len = 2, .buf = addr_buf },
		{ .addr = BU24618_I2C_ADDR, .flags = I2C_M_RD, .len = len, .buf = val },
	};
	return i2c_transfer(adap, msgs, 2) == 2 ? 0 : -EIO;
}

static int imx766_ois_read_reg(struct i2c_adapter *adap, u16 reg, u8 *val)
{
	return imx766_ois_read_regs(adap, reg, val, 1);
}

static bool imx766_ois_wait_ready(struct i2c_adapter *adap, int timeout_ms)
{
	u8 status = 0;
	int i;

	for (i = 0; i < timeout_ms / 5; i++) {
		if (!imx766_ois_read_reg(adap, 0x6024, &status) && status == 0x01)
			return true;
		usleep_range(5000, 6000);
	}
	return false;
}

static int imx766_ois_load_fw_part(struct imx766 *imx, struct i2c_adapter *adap,
				   const char *name, u16 base_addr)
{
	const struct firmware *fw;
	u8 buf[10]; /* 2-byte addr + up to 8-byte payload (CCI FIFO safe) */
	struct i2c_msg msg = {
		.addr = BU24618_I2C_ADDR,
		.flags = 0,
		.buf = buf,
	};
	size_t i;
	int ret;

	ret = request_firmware(&fw, name, imx->dev);
	if (ret)
		return ret;

	for (i = 0; i < fw->size; i += 8) {
		size_t chunk = min_t(size_t, 8, fw->size - i);
		u16 addr = base_addr + i;

		buf[0] = addr >> 8;
		buf[1] = addr & 0xff;
		memcpy(&buf[2], fw->data + i, chunk);
		msg.len = 2 + chunk;
		if (i2c_transfer(adap, &msg, 1) != 1) {
			ret = -EIO;
			break;
		}
	}

	release_firmware(fw);
	return ret;
}

static int imx766_eeprom_read(struct i2c_adapter *adap, u16 reg, u8 *buf, size_t len)
{
	size_t i;

	for (i = 0; i < len; i += 8) {
		size_t chunk = min_t(size_t, 8, len - i);
		u16 addr = reg + i;
		u8 addr_buf[2] = { addr >> 8, addr & 0xff };
		struct i2c_msg msgs[2] = {
			{ .addr = IMX766_EEPROM_I2C_ADDR, .flags = 0, .len = 2, .buf = addr_buf },
			{ .addr = IMX766_EEPROM_I2C_ADDR, .flags = I2C_M_RD, .len = chunk, .buf = buf + i },
		};
		if (i2c_transfer(adap, msgs, 2) != 2)
			return -EIO;
	}
	return 0;
}

static bool imx766_ois_load_eeprom_calib(struct i2c_adapter *adap)
{
	u8 flag = 0;
	u8 cal[IMX766_EEPROM_OIS_CAL_LEN];
	size_t i;

	if (imx766_eeprom_read(adap, IMX766_EEPROM_OIS_FLAG_ADDR, &flag, 1) || flag != 0x01)
		return false;

	if (imx766_eeprom_read(adap, IMX766_EEPROM_OIS_CAL_ADDR, cal, sizeof(cal)))
		return false;

	/* Write 19 factory 16-bit OIS calibration registers to BU24618 0x1dc0..0x1de4 */
	for (i = 0; i < sizeof(cal); i += 2) {
		u16 val = (cal[i] << 8) | cal[i + 1];

		if (imx766_ois_write_reg16(adap, 0x1dc0 + i, val))
			return false;
	}
	return true;
}

static void imx766_ois_work_fn(struct work_struct *work)
{
	struct imx766 *imx = container_of(work, struct imx766, ois_work);
	struct i2c_client *client = v4l2_get_subdevdata(&imx->sd);
	struct i2c_adapter *adap = client->adapter;
	u8 r6020_27[8] = { 0 };
	bool cal_ok;
	int ret;

	if (!imx->streaming)
		return;

	/* Verify BU24618 responds on i2c-20 @ 0x3e */
	if (!imx766_ois_wait_ready(adap, 100))
		return;

	imx766_ois_write_reg(adap, 0xf010, 0x00);
	usleep_range(500, 1000);

	ret = imx766_ois_load_fw_part(imx, adap, BU24618_FW_PROG, 0x0000);
	if (ret)
		return;
	ret = imx766_ois_load_fw_part(imx, adap, BU24618_FW_COEFF, 0x1b40);
	if (ret)
		return;
	cal_ok = imx766_ois_load_eeprom_calib(adap);
	imx766_ois_load_fw_part(imx, adap, BU24618_FW_MEM, 0x4000);

	/* Start DSP and wait READY */
	imx766_ois_write_reg(adap, 0xf006, 0x00);
	usleep_range(1000, 1500);
	if (!imx766_ois_wait_ready(adap, 300) || !imx->streaming)
		return;

	/* Exact BU24618 init + Servo ON (takes ~1.07s to center/calibrate) */
	imx766_ois_write_reg(adap, 0x614f, 0x01);
	imx766_ois_wait_ready(adap, 200);
	imx766_ois_write_reg(adap, 0x6020, 0x01); /* Servo ON */
	msleep(20);
	if (!imx766_ois_wait_ready(adap, 2000) || !imx->streaming)
		return;

	imx766_ois_write_reg(adap, 0x617c, 0x00);
	imx766_ois_wait_ready(adap, 200);
	imx766_ois_write_reg(adap, 0x617d, 0x5e);
	imx766_ois_wait_ready(adap, 200);
	imx766_ois_write_reg16(adap, 0x617e, 0x0048);
	imx766_ois_wait_ready(adap, 200);

	/* Configure auxiliary OIS gyro (LSM6DSO OIS SPI) via BU24618 bridge */
	imx766_ois_write_reg(adap, 0x6023, 0x02);
	imx766_ois_wait_ready(adap, 200);
	imx766_ois_write_reg(adap, 0x602c, 0x70);
	imx766_ois_write_reg(adap, 0x602d, 0x21);
	imx766_ois_write_reg(adap, 0x602c, 0x71);
	imx766_ois_write_reg(adap, 0x602d, 0x00);
	imx766_ois_write_reg(adap, 0x602c, 0x72);
	imx766_ois_write_reg(adap, 0x602d, 0x00);
	imx766_ois_wait_ready(adap, 200);
	imx766_ois_write_reg(adap, 0x602a, 0x00);
	imx766_ois_wait_ready(adap, 200);
	imx766_ois_write_reg(adap, 0x6023, 0x00);
	imx766_ois_wait_ready(adap, 200);

	/* Enable OIS stabilization mode (Servo + Gyro OIS ON) */
	imx766_ois_write_reg(adap, 0x6021, 0x6b);
	imx766_ois_wait_ready(adap, 200);
	imx766_ois_write_reg(adap, 0x618e, 0x38);
	imx766_ois_wait_ready(adap, 200);
	imx766_ois_write_reg(adap, 0x6025, 0x90);
	imx766_ois_wait_ready(adap, 200);
	imx766_ois_write_reg(adap, 0x6020, 0x02);
	if (imx766_ois_wait_ready(adap, 500)) {
		imx766_ois_read_regs(adap, 0x6020, r6020_27, 8);
		dev_info(imx->dev,
			 "BU24618 OIS active (cal=%d): mode=%02x gyro=%02x ready=%02x state=%02x\n",
			 cal_ok, r6020_27[1], r6020_27[3], r6020_27[4], r6020_27[5]);
	}
}

static int imx766_set_stream(struct v4l2_subdev *sd, int enable)
{
	struct imx766 *imx = to_imx766(sd);
	int ret = 0;

	mutex_lock(&imx->mutex);
	if (imx->streaming == !!enable) {
		mutex_unlock(&imx->mutex);
		return 0;
	}

	if (enable) {
		ret = pm_runtime_resume_and_get(imx->dev);
		if (ret < 0)
			goto err_unlock;
		ret = imx766_write_regs(imx, imx766_init_regs, ARRAY_SIZE(imx766_init_regs));
		if (ret)
			goto err_pm;
		ret = imx766_write_regs(imx, imx->cur_mode->regs, imx->cur_mode->num_regs);
		if (ret)
			goto err_pm;
		/* Tuned 4096x3072 PLL (IVT=256 / IOP=304, 1.19x ratio) with VFE0 @ 680MHz -> 26 fps */
		if (imx->cur_mode->width == 4096) {
			imx766_write_reg(imx, 0x0306, 0x01);
			imx766_write_reg(imx, 0x0307, 0x00);
			imx766_write_reg(imx, 0x030e, 0x01);
			imx766_write_reg(imx, 0x030f, 0x30);
		}
		/* 4K UHD 16:9 3840x2160 (centered crop from 4096x3072 2x2 QBC mode) */
		if (imx->cur_mode->width == 3840) {
			imx766_write_reg(imx, 0x0408, 0x00);
			imx766_write_reg(imx, 0x0409, 0x80); /* x_offset = 128 */
			imx766_write_reg(imx, 0x040a, 0x01);
			imx766_write_reg(imx, 0x040b, 0xc8); /* y_offset = 456 */
			imx766_write_reg(imx, 0x040c, 0x0f);
			imx766_write_reg(imx, 0x040d, 0x00); /* 3840 */
			imx766_write_reg(imx, 0x040e, 0x08);
			imx766_write_reg(imx, 0x040f, 0x70); /* 2160 */
			imx766_write_reg(imx, 0x034c, 0x0f);
			imx766_write_reg(imx, 0x034d, 0x00);
			imx766_write_reg(imx, 0x034e, 0x08);
			imx766_write_reg(imx, 0x034f, 0x70);
		}
		/* Full-FOV 4:3 2048x1536 mode (uncropped 4x4 binning from 8192x6144) */
		if (imx->cur_mode->width == 2048) {
			imx766_write_reg(imx, 0x0346, 0x00);
			imx766_write_reg(imx, 0x0347, 0x00);
			imx766_write_reg(imx, 0x034a, 0x17);
			imx766_write_reg(imx, 0x034b, 0xff);
			imx766_write_reg(imx, 0x0408, 0x00);
			imx766_write_reg(imx, 0x0409, 0x00);
			imx766_write_reg(imx, 0x040a, 0x00);
			imx766_write_reg(imx, 0x040b, 0x00);
			imx766_write_reg(imx, 0x040c, 0x08);
			imx766_write_reg(imx, 0x040d, 0x00);
			imx766_write_reg(imx, 0x040e, 0x06);
			imx766_write_reg(imx, 0x040f, 0x00);
			imx766_write_reg(imx, 0x034c, 0x08);
			imx766_write_reg(imx, 0x034d, 0x00);
			imx766_write_reg(imx, 0x034e, 0x06);
			imx766_write_reg(imx, 0x034f, 0x00);
		}
		/* Run Sony IMX766 in factory 3-trio MIPI C-PHY mode (0x0111=0x03, 0x0114=0x02) */
		ret = __v4l2_ctrl_handler_setup(&imx->ctrl_handler);
		if (ret)
			goto err_pm;
		ret = imx766_write_reg(imx, IMX766_REG_MODE_SELECT, IMX766_MODE_STREAMING);
		if (ret)
			goto err_pm;
		imx->streaming = true;
		schedule_work(&imx->ois_work);
		{
			u8 r0100 = 0, r0111 = 0, r0114 = 0, r030b = 0, r030f = 0;
			imx766_read_reg(imx, 0x0100, &r0100);
			imx766_read_reg(imx, 0x0111, &r0111);
			imx766_read_reg(imx, 0x0114, &r0114);
			imx766_read_reg(imx, 0x030b, &r030b);
			imx766_read_reg(imx, 0x030f, &r030f);
			dev_info(imx->dev, "IMX766 C-PHY stream ON %ux%u: 0100=%02x 0111=%02x 0114=%02x 030b=%02x 030f=%02x\n",
				 imx->cur_mode->width, imx->cur_mode->height,
				 r0100, r0111, r0114, r030b, r030f);
		}
	} else {
		imx->streaming = false;
		mutex_unlock(&imx->mutex);
		cancel_work_sync(&imx->ois_work);
		mutex_lock(&imx->mutex);
		imx766_write_reg(imx, IMX766_REG_MODE_SELECT, IMX766_MODE_STANDBY);
		pm_runtime_put(imx->dev);
	}

	mutex_unlock(&imx->mutex);
	return 0;

err_pm:
	pm_runtime_put(imx->dev);
err_unlock:
	mutex_unlock(&imx->mutex);
	return ret;
}

static const struct v4l2_subdev_video_ops imx766_video_ops = {
	.s_stream = imx766_set_stream,
};

static const struct v4l2_subdev_pad_ops imx766_pad_ops = {
	.enum_mbus_code = imx766_enum_mbus_code,
	.enum_frame_size = imx766_enum_frame_size,
	.get_fmt = v4l2_subdev_get_fmt,
	.set_fmt = imx766_set_fmt,
	.get_selection = imx766_get_selection,
};

static const struct v4l2_subdev_ops imx766_subdev_ops = {
	.video = &imx766_video_ops,
	.pad = &imx766_pad_ops,
};

static const struct v4l2_subdev_internal_ops imx766_internal_ops = {
	.init_state = imx766_init_state,
};

static int imx766_probe(struct i2c_client *client)
{
	struct device *dev = &client->dev;
	struct imx766 *imx;
	unsigned int i;
	int ret;

	imx = devm_kzalloc(dev, sizeof(*imx), GFP_KERNEL);
	if (!imx)
		return -ENOMEM;

	imx->dev = dev;
	imx->cur_mode = &supported_modes[0];
	mutex_init(&imx->mutex);
	INIT_WORK(&imx->ois_work, imx766_ois_work_fn);

	imx->xclk = devm_clk_get(dev, NULL);
	if (IS_ERR(imx->xclk))
		return dev_err_probe(dev, PTR_ERR(imx->xclk), "xclk\n");
	clk_set_rate(imx->xclk, IMX766_XCLK_FREQ);

	imx->reset_gpio = devm_gpiod_get_optional(dev, "reset", GPIOD_OUT_HIGH);
	if (IS_ERR(imx->reset_gpio))
		return dev_err_probe(dev, PTR_ERR(imx->reset_gpio), "reset\n");

	for (i = 0; i < IMX766_NUM_SUPPLIES; i++)
		imx->supplies[i].supply = imx766_supply_names[i];
	ret = devm_regulator_bulk_get(dev, IMX766_NUM_SUPPLIES, imx->supplies);
	if (ret)
		return dev_err_probe(dev, ret, "regulators\n");

	v4l2_i2c_subdev_init(&imx->sd, client, &imx766_subdev_ops);
	imx->sd.internal_ops = &imx766_internal_ops;
	imx->sd.flags |= V4L2_SUBDEV_FL_HAS_DEVNODE;
	imx->sd.entity.function = MEDIA_ENT_F_CAM_SENSOR;
	imx->pad.flags = MEDIA_PAD_FL_SOURCE;

	ret = imx766_power_on(dev);
	if (ret)
		return ret;
	ret = imx766_identify(imx);
	if (ret)
		goto err_pwr;
	ret = imx766_init_controls(imx);
	if (ret)
		goto err_pwr;
	ret = media_entity_pads_init(&imx->sd.entity, 1, &imx->pad);
	if (ret)
		goto err_ctrl;
	ret = v4l2_subdev_init_finalize(&imx->sd);
	if (ret)
		goto err_media;

	pm_runtime_set_active(dev);
	pm_runtime_enable(dev);
	pm_runtime_idle(dev);

	ret = v4l2_async_register_subdev_sensor(&imx->sd);
	if (ret)
		goto err_pm;
	return 0;

err_pm:
	pm_runtime_disable(dev);
	pm_runtime_set_suspended(dev);
	v4l2_subdev_cleanup(&imx->sd);
err_media:
	media_entity_cleanup(&imx->sd.entity);
err_ctrl:
	v4l2_ctrl_handler_free(&imx->ctrl_handler);
err_pwr:
	imx766_power_off(dev);
	return ret;
}

static void imx766_remove(struct i2c_client *client)
{
	struct v4l2_subdev *sd = i2c_get_clientdata(client);
	struct imx766 *imx = to_imx766(sd);

	cancel_work_sync(&imx->ois_work);
	v4l2_async_unregister_subdev(sd);
	v4l2_subdev_cleanup(sd);
	media_entity_cleanup(&sd->entity);
	v4l2_ctrl_handler_free(&imx->ctrl_handler);
	pm_runtime_disable(imx->dev);
	if (!pm_runtime_status_suspended(imx->dev))
		imx766_power_off(imx->dev);
	pm_runtime_set_suspended(imx->dev);
	mutex_destroy(&imx->mutex);
}

static DEFINE_RUNTIME_DEV_PM_OPS(imx766_pm_ops, imx766_power_off, imx766_power_on, NULL);

static const struct of_device_id imx766_of_match[] = {
	{ .compatible = "sony,imx766" },
	{ /* sentinel */ }
};
MODULE_DEVICE_TABLE(of, imx766_of_match);

static struct i2c_driver imx766_i2c_driver = {
	.driver = {
		.name = "imx766",
		.pm = pm_ptr(&imx766_pm_ops),
		.of_match_table = imx766_of_match,
	},
	.probe = imx766_probe,
	.remove = imx766_remove,
};
module_i2c_driver(imx766_i2c_driver);

MODULE_AUTHOR("Xiaomi 12X Mainline Port");
MODULE_DESCRIPTION("Sony IMX766 50MP Main Camera V4L2 Driver");
MODULE_LICENSE("GPL");
