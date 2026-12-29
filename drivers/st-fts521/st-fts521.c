// SPDX-License-Identifier: GPL-2.0-only
/*
 * STMicroelectronics FTS521 / FTM5 SPI Touchscreen Driver
 * Brought up for Xiaomi 12X (psyche / SM8250-AC)
 */

#include <linux/delay.h>
#include <linux/gpio/consumer.h>
#include <linux/input.h>
#include <linux/input/mt.h>
#include <linux/input/touchscreen.h>
#include <linux/interrupt.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/spi/spi.h>

/* Official ST FTM5 / FTS521 SPI 4-wire opcodes */
#define FTS_CMD_HW_REG_W	0xFA
#define FTS_CMD_HW_REG_R	0xFB
#define FTS_CMD_FIFO_READ	0x87 /* SPI 4-wire FIFO_CMD_READALL */
#define FTS_CMD_SCAN_MODE	0xA0
#define SCAN_MODE_ACTIVE	0x00

#define FTS_EVT_SIZE		8
#define FTS_MAX_EVENTS		32
#define FTS_MAX_SLOTS		10

#define EVT_NIBBLE_NONE		0x0
#define EVT_NIBBLE_ENTER	0x1
#define EVT_NIBBLE_MOTION	0x2
#define EVT_NIBBLE_LEAVE	0x3

#define FTS_DEFAULT_X_MAX	10800
#define FTS_DEFAULT_Y_MAX	24000

#define FTS_SPI_BUF_SIZE	(2 + FTS_EVT_SIZE * FTS_MAX_EVENTS)

struct fts521_data {
	struct spi_device *spi;
	struct input_dev *input;
	struct gpio_desc *reset_gpio;
	struct touchscreen_properties prop;
	struct mutex lock;
	u8 tx_buf[FTS_SPI_BUF_SIZE] ____cacheline_aligned;
	u8 rx_buf[FTS_SPI_BUF_SIZE] ____cacheline_aligned;
};

static int fts521_spi_xfer(struct fts521_data *ts, size_t len)
{
	struct spi_transfer xfer = {
		.tx_buf = ts->tx_buf,
		.rx_buf = ts->rx_buf,
		.len = len,
	};

	return spi_sync_transfer(ts->spi, &xfer, 1);
}

static int fts521_read_hw_reg(struct fts521_data *ts, u32 addr, u8 *out, size_t len)
{
	int err;

	if (len + 6 > FTS_SPI_BUF_SIZE)
		return -EINVAL;

	memset(ts->tx_buf, 0, 6 + len);
	ts->tx_buf[0] = FTS_CMD_HW_REG_R;
	ts->tx_buf[1] = (addr >> 24) & 0xFF;
	ts->tx_buf[2] = (addr >> 16) & 0xFF;
	ts->tx_buf[3] = (addr >> 8) & 0xFF;
	ts->tx_buf[4] = addr & 0xFF;
	ts->tx_buf[5] = 0x00; /* dummy byte */

	err = fts521_spi_xfer(ts, 6 + len);
	if (err)
		return err;

	memcpy(out, ts->rx_buf + 6, len);
	return 0;
}

static int fts521_set_scan_active(struct fts521_data *ts)
{
	ts->tx_buf[0] = FTS_CMD_SCAN_MODE;
	ts->tx_buf[1] = SCAN_MODE_ACTIVE;
	ts->tx_buf[2] = 0x01;

	return fts521_spi_xfer(ts, 3);
}

static int fts521_read_fifo(struct fts521_data *ts, u8 *out, size_t nbytes)
{
	int err;

	if (nbytes > FTS_EVT_SIZE * FTS_MAX_EVENTS)
		nbytes = FTS_EVT_SIZE * FTS_MAX_EVENTS;

	memset(ts->tx_buf, 0, 2 + nbytes);
	ts->tx_buf[0] = FTS_CMD_FIFO_READ;
	ts->tx_buf[1] = 0x00; /* dummy byte */

	err = fts521_spi_xfer(ts, 2 + nbytes);
	if (err)
		return err;

	memcpy(out, ts->rx_buf + 2, nbytes);
	return 0;
}

static void fts521_hw_reset(struct fts521_data *ts)
{
	if (!ts->reset_gpio)
		return;

	/* DT uses GPIO_ACTIVE_LOW: 1 asserts reset (low), 0 releases (high) */
	gpiod_set_value_cansleep(ts->reset_gpio, 1);
	usleep_range(12000, 15000);
	gpiod_set_value_cansleep(ts->reset_gpio, 0);
	msleep(80);
}

static irqreturn_t fts521_irq_handler(int irq, void *dev_id)
{
	struct fts521_data *ts = dev_id;
	u8 buf[FTS_EVT_SIZE * FTS_MAX_EVENTS];
	int rem, i, err;
	bool dirty = false;

	mutex_lock(&ts->lock);

	err = fts521_read_fifo(ts, buf, FTS_EVT_SIZE);
	if (err) {
		dev_err_ratelimited(&ts->spi->dev, "FIFO read failed: %d\n", err);
		goto out_unlock;
	}

	if (buf[0] == 0x00 || buf[0] == 0xFF)
		goto out_unlock;

	rem = buf[7] & 0x1F;
	if (rem > FTS_MAX_EVENTS - 1)
		rem = FTS_MAX_EVENTS - 1;

	if (rem > 0) {
		err = fts521_read_fifo(ts, buf + FTS_EVT_SIZE, rem * FTS_EVT_SIZE);
		if (err)
			rem = 0;
	}

	for (i = 0; i < rem + 1; i++) {
		u8 *ev = buf + i * FTS_EVT_SIZE;
		u8 nibble = ev[0] >> 4;
		int slot = (ev[1] & 0xF0) >> 4;
		u16 x, y;

		if (ev[0] == 0x00 || ev[0] == 0xFF)
			break;

		if (slot >= FTS_MAX_SLOTS)
			continue;

		if (nibble == EVT_NIBBLE_LEAVE) {
			input_mt_slot(ts->input, slot);
			input_mt_report_slot_state(ts->input, MT_TOOL_FINGER, false);
			dirty = true;
		} else if (nibble == EVT_NIBBLE_ENTER || nibble == EVT_NIBBLE_MOTION) {
			x = ev[2] | (ev[3] << 8);
			y = ev[4] | (ev[5] << 8);
			if (x > ts->prop.max_x)
				x = ts->prop.max_x;
			if (y > ts->prop.max_y)
				y = ts->prop.max_y;

			input_mt_slot(ts->input, slot);
			input_mt_report_slot_state(ts->input, MT_TOOL_FINGER, true);
			touchscreen_report_pos(ts->input, &ts->prop, x, y, true);
			dirty = true;
		}
	}

	if (dirty) {
		input_mt_sync_frame(ts->input);
		input_sync(ts->input);
	}

out_unlock:
	mutex_unlock(&ts->lock);
	return IRQ_HANDLED;
}

static int fts521_probe(struct spi_device *spi)
{
	struct fts521_data *ts;
	u8 id[8] = { 0 };
	u8 ev[FTS_EVT_SIZE];
	int i, err;

	spi->mode = SPI_MODE_0;
	spi->bits_per_word = 8;
	if (!spi->max_speed_hz)
		spi->max_speed_hz = 8000000;

	err = spi_setup(spi);
	if (err)
		return err;

	ts = devm_kzalloc(&spi->dev, sizeof(*ts), GFP_KERNEL);
	if (!ts)
		return -ENOMEM;

	ts->spi = spi;
	mutex_init(&ts->lock);
	spi_set_drvdata(spi, ts);

	ts->reset_gpio = devm_gpiod_get_optional(&spi->dev, "reset", GPIOD_OUT_LOW);
	if (IS_ERR(ts->reset_gpio))
		return dev_err_probe(&spi->dev, PTR_ERR(ts->reset_gpio),
				     "Failed to get reset GPIO\n");

	fts521_hw_reset(ts);

	err = fts521_read_hw_reg(ts, 0x20000000, id, sizeof(id));
	if (err) {
		dev_err(&spi->dev, "Failed to read FTS521 HW ID: %d\n", err);
		return err;
	}
	dev_info(&spi->dev, "ST FTS521 HW_ID: %8ph\n", id);

	/* Drain initial post-reset FIFO events */
	for (i = 0; i < 8; i++) {
		if (fts521_read_fifo(ts, ev, sizeof(ev)) || ev[0] == 0x00 || ev[0] == 0xFF)
			break;
	}

	err = fts521_set_scan_active(ts);
	if (err) {
		dev_err(&spi->dev, "Failed to enable active scan mode: %d\n", err);
		return err;
	}
	msleep(20);

	ts->input = devm_input_allocate_device(&spi->dev);
	if (!ts->input)
		return -ENOMEM;

	ts->input->name = "Xiaomi 12X ST FTS521 Touchscreen";
	ts->input->id.bustype = BUS_SPI;
	ts->input->id.vendor = 0x0483;
	ts->input->id.product = 0x5210;
	ts->input->id.version = 0x0001;

	input_set_abs_params(ts->input, ABS_MT_POSITION_X, 0, FTS_DEFAULT_X_MAX, 0, 0);
	input_set_abs_params(ts->input, ABS_MT_POSITION_Y, 0, FTS_DEFAULT_Y_MAX, 0, 0);
	touchscreen_parse_properties(ts->input, true, &ts->prop);
	if (!ts->prop.max_x)
		ts->prop.max_x = FTS_DEFAULT_X_MAX;
	if (!ts->prop.max_y)
		ts->prop.max_y = FTS_DEFAULT_Y_MAX;

	err = input_mt_init_slots(ts->input, FTS_MAX_SLOTS,
				  INPUT_MT_DIRECT | INPUT_MT_DROP_UNUSED);
	if (err)
		return err;

	err = input_register_device(ts->input);
	if (err)
		return err;

	if (spi->irq <= 0) {
		dev_err(&spi->dev, "No IRQ specified in Device Tree\n");
		return -EINVAL;
	}

	err = devm_request_threaded_irq(&spi->dev, spi->irq, NULL,
					fts521_irq_handler,
					IRQF_ONESHOT,
					dev_name(&spi->dev), ts);
	if (err) {
		dev_err(&spi->dev, "Failed to request IRQ %d: %d\n", spi->irq, err);
		return err;
	}

	dev_info(&spi->dev, "ST FTS521 ready (%ux%u, IRQ %d)\n",
		 ts->prop.max_x, ts->prop.max_y, spi->irq);
	return 0;
}

static int fts521_suspend(struct device *dev)
{
	struct fts521_data *ts = dev_get_drvdata(dev);
	int slot;

	disable_irq(ts->spi->irq);

	mutex_lock(&ts->lock);
	for (slot = 0; slot < FTS_MAX_SLOTS; slot++) {
		input_mt_slot(ts->input, slot);
		input_mt_report_slot_state(ts->input, MT_TOOL_FINGER, false);
	}
	input_mt_sync_frame(ts->input);
	input_sync(ts->input);
	mutex_unlock(&ts->lock);

	return 0;
}

static int fts521_resume(struct device *dev)
{
	struct fts521_data *ts = dev_get_drvdata(dev);
	u8 ev[FTS_EVT_SIZE];
	int i;

	mutex_lock(&ts->lock);
	for (i = 0; i < 8; i++) {
		if (fts521_read_fifo(ts, ev, sizeof(ev)) || ev[0] == 0x00 || ev[0] == 0xFF)
			break;
	}
	fts521_set_scan_active(ts);
	mutex_unlock(&ts->lock);

	enable_irq(ts->spi->irq);
	return 0;
}

static DEFINE_SIMPLE_DEV_PM_OPS(fts521_pm_ops, fts521_suspend, fts521_resume);

static const struct of_device_id fts521_of_match[] = {
	{ .compatible = "st,fts521" },
	{ }
};
MODULE_DEVICE_TABLE(of, fts521_of_match);

static const struct spi_device_id fts521_spi_id[] = {
	{ "fts521", 0 },
	{ }
};
MODULE_DEVICE_TABLE(spi, fts521_spi_id);

static struct spi_driver fts521_driver = {
	.driver = {
		.name = "st-fts521",
		.of_match_table = fts521_of_match,
		.pm = pm_sleep_ptr(&fts521_pm_ops),
	},
	.probe = fts521_probe,
	.id_table = fts521_spi_id,
};
module_spi_driver(fts521_driver);

MODULE_DESCRIPTION("STMicroelectronics FTS521 SPI Touchscreen Driver");
MODULE_AUTHOR("standoff2jdm-droid");
MODULE_LICENSE("GPL");
