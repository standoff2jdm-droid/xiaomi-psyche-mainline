#include <errno.h>
#include <fcntl.h>
#include <linux/gpio.h>
#include <linux/spi/spidev.h>
#include <linux/uinput.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

/* Official Xiaomi SM8250 fts_spi (FTM5 / FTS521) SPI 4-wire opcodes */
#define FTS_CMD_HW_REG_W    0xFA
#define FTS_CMD_HW_REG_R    0xFB
#define FTS_CMD_FIFO_READ   0x87  /* SPI 4-wire FIFO_CMD_READALL (0x86 is I2C!) */
#define FTS_CMD_SCAN_MODE   0xA0
#define SCAN_MODE_ACTIVE    0x00
#define FTS_EVT_SIZE        8
#define FTS_MAX_EVENTS      32

/* High nibble (ev[0] >> 4) dispatch IDs */
#define EVT_NIBBLE_NONE     0x0
#define EVT_NIBBLE_ENTER    0x1
#define EVT_NIBBLE_MOTION   0x2
#define EVT_NIBBLE_LEAVE    0x3

/* Xiaomi 12X (psyche) DTBO: fts,support-super-resolution = <1>; x-max = 10800; y-max = 24000 */
#define PSYCHE_X_MAX        10800
#define PSYCHE_Y_MAX        24000

/* Find Qualcomm TLMM gpiochip (lines >= 150) and pulse GPIO 33 (fts_rst) */
static int fts_tlmm_gpio_reset(uint32_t gpio_num) {
  char path[32];
  for (int i = 0; i < 8; i++) {
    snprintf(path, sizeof(path), "/dev/gpiochip%d", i);
    int cfd = open(path, O_RDWR);
    if (cfd < 0) continue;
    struct gpiochip_info info;
    memset(&info, 0, sizeof(info));
    if (ioctl(cfd, GPIO_GET_CHIPINFO_IOCTL, &info) == 0) {
      if (info.lines >= 150) {
        struct gpio_v2_line_request req;
        memset(&req, 0, sizeof(req));
        req.offsets[0] = gpio_num;
        req.num_lines = 1;
        req.config.flags = GPIO_V2_LINE_FLAG_OUTPUT;
        snprintf(req.consumer, sizeof(req.consumer), "psyche-fts-rst");
        if (ioctl(cfd, GPIO_V2_GET_LINE_IOCTL, &req) == 0) {
          close(cfd);
          struct gpio_v2_line_values vals;
          vals.mask = 1;
          vals.bits = 0;
          ioctl(req.fd, GPIO_V2_LINE_SET_VALUES_IOCTL, &vals);
          usleep(12000);
          vals.bits = 1;
          ioctl(req.fd, GPIO_V2_LINE_SET_VALUES_IOCTL, &vals);
          usleep(80000);
          printf("[touch] TLMM %s (%s, %u lines): GPIO %u reset pulse OK\n",
                 path, info.label, info.lines, gpio_num);
          fflush(stdout);
          return req.fd;
        }
      }
    }
    close(cfd);
  }
  fprintf(stderr, "[touch] Warning: TLMM gpiochip not found, skipping GPIO reset\n");
  return -1;
}

static int spi_xfer(int fd, const uint8_t *tx, uint8_t *rx, size_t len) {
  struct spi_ioc_transfer tr;
  memset(&tr, 0, sizeof(tr));
  tr.tx_buf = (unsigned long)tx;
  tr.rx_buf = (unsigned long)rx;
  tr.len = (uint32_t)len;
  tr.speed_hz = 8000000;
  tr.bits_per_word = 8;
  return ioctl(fd, SPI_IOC_MESSAGE(1), &tr);
}

static int fts_read_hw_reg(int fd, uint32_t addr, uint8_t *out, size_t len) {
  uint8_t tx[64] = {0}, rx[64] = {0};
  if (len + 6 > sizeof(tx)) return -1;
  tx[0] = FTS_CMD_HW_REG_R;
  tx[1] = (addr >> 24) & 0xFF;
  tx[2] = (addr >> 16) & 0xFF;
  tx[3] = (addr >> 8) & 0xFF;
  tx[4] = addr & 0xFF;
  tx[5] = 0x00; /* DUMMY_HW_REG = 1 */
  if (spi_xfer(fd, tx, rx, 6 + len) < 0) return -1;
  memcpy(out, rx + 6, len);
  return 0;
}

static int fts_set_scan_active(int fd) {
  uint8_t tx[3] = {FTS_CMD_SCAN_MODE, SCAN_MODE_ACTIVE, 0x01};
  uint8_t rx[3] = {0};
  return spi_xfer(fd, tx, rx, sizeof(tx));
}

static int fts_read_fifo(int fd, uint8_t *buf, size_t nbytes) {
  uint8_t tx[2 + FTS_EVT_SIZE * FTS_MAX_EVENTS];
  uint8_t rx[2 + FTS_EVT_SIZE * FTS_MAX_EVENTS];
  if (nbytes > FTS_EVT_SIZE * FTS_MAX_EVENTS) nbytes = FTS_EVT_SIZE * FTS_MAX_EVENTS;
  memset(tx, 0, 2 + nbytes);
  tx[0] = FTS_CMD_FIFO_READ; /* 0x87 for SPI 4-wire */
  tx[1] = 0x00;              /* DUMMY_FIFO = 1 */
  if (spi_xfer(fd, tx, rx, 2 + nbytes) < 0) return -1;
  memcpy(buf, rx + 2, nbytes);
  return 0;
}

static int setup_uinput(void) {
  int fd = open("/dev/uinput", O_WRONLY | O_NONBLOCK);
  if (fd < 0) return -1;
  ioctl(fd, UI_SET_EVBIT, EV_KEY);
  ioctl(fd, UI_SET_KEYBIT, BTN_TOUCH);
  ioctl(fd, UI_SET_KEYBIT, BTN_TOOL_FINGER);
  ioctl(fd, UI_SET_EVBIT, EV_ABS);
  ioctl(fd, UI_SET_PROPBIT, INPUT_PROP_DIRECT);

  struct uinput_abs_setup abs;
  memset(&abs, 0, sizeof(abs));
  abs.code = ABS_MT_SLOT; abs.absinfo.minimum = 0; abs.absinfo.maximum = 9;
  ioctl(fd, UI_ABS_SETUP, &abs);
  abs.code = ABS_MT_TRACKING_ID; abs.absinfo.minimum = 0; abs.absinfo.maximum = 65535;
  ioctl(fd, UI_ABS_SETUP, &abs);
  abs.code = ABS_MT_POSITION_X; abs.absinfo.minimum = 0; abs.absinfo.maximum = PSYCHE_X_MAX;
  ioctl(fd, UI_ABS_SETUP, &abs);
  abs.code = ABS_MT_POSITION_Y; abs.absinfo.minimum = 0; abs.absinfo.maximum = PSYCHE_Y_MAX;
  ioctl(fd, UI_ABS_SETUP, &abs);
  abs.code = ABS_X; abs.absinfo.minimum = 0; abs.absinfo.maximum = PSYCHE_X_MAX;
  ioctl(fd, UI_ABS_SETUP, &abs);
  abs.code = ABS_Y; abs.absinfo.minimum = 0; abs.absinfo.maximum = PSYCHE_Y_MAX;
  ioctl(fd, UI_ABS_SETUP, &abs);

  struct uinput_setup us;
  memset(&us, 0, sizeof(us));
  snprintf(us.name, UINPUT_MAX_NAME_SIZE, "Xiaomi 12X ST FTS Touchscreen");
  us.id.bustype = BUS_SPI;
  us.id.vendor  = 0x0483;
  us.id.product = 0x5210;
  us.id.version = 2;
  ioctl(fd, UI_DEV_SETUP, &us);
  ioctl(fd, UI_DEV_CREATE);
  return fd;
}

static void emit(int fd, uint16_t type, uint16_t code, int32_t val) {
  struct input_event ev;
  memset(&ev, 0, sizeof(ev));
  ev.type = type; ev.code = code; ev.value = val;
  (void)write(fd, &ev, sizeof(ev));
}

int main(int argc, char **argv) {
  const char *dev = "/dev/spidev4.0";
  int probe = 0;
  int do_reset = 1;
  for (int i = 1; i < argc; i++) {
    if (strcmp(argv[i], "--probe") == 0) probe = 1;
    else if (strcmp(argv[i], "--no-reset") == 0) do_reset = 0;
    else dev = argv[i];
  }

  int rst_fd = -1;
  if (do_reset) {
    rst_fd = fts_tlmm_gpio_reset(33);
  }

  int sfd = open(dev, O_RDWR);
  if (sfd < 0) {
    fprintf(stderr, "[touch] Cannot open %s: %s\n", dev, strerror(errno));
    return 1;
  }
  uint8_t mode = SPI_MODE_0, bits = 8;
  uint32_t speed = 8000000;
  ioctl(sfd, SPI_IOC_WR_MODE, &mode);
  ioctl(sfd, SPI_IOC_WR_BITS_PER_WORD, &bits);
  ioctl(sfd, SPI_IOC_WR_MAX_SPEED_HZ, &speed);

  /* Read ST FTM5 Chip ID at HW reg 0x20000000 (0xFB) */
  uint8_t id[8] = {0};
  if (fts_read_hw_reg(sfd, 0x20000000, id, 8) == 0) {
    printf("[touch] FTS HW_ID [0xFB]: %02x %02x %02x %02x %02x %02x %02x %02x\n",
           id[0], id[1], id[2], id[3], id[4], id[5], id[6], id[7]);
  }

  /* Drain initial FIFO events (expect EVT_ID_CONTROLLER_READY = 0x03 after reset!) */
  for (int i = 0; i < 8; i++) {
    uint8_t ev[FTS_EVT_SIZE] = {0};
    if (fts_read_fifo(sfd, ev, FTS_EVT_SIZE) == 0 && ev[0] != 0x00 && ev[0] != 0xFF) {
      printf("[touch] INIT_EVT[%d]: %02x %02x %02x %02x %02x %02x %02x %02x\n",
             i, ev[0], ev[1], ev[2], ev[3], ev[4], ev[5], ev[6], ev[7]);
    } else {
      break;
    }
  }

  /* Enable active multi-touch scanning (FTS_CMD_SCAN_MODE = 0xA0, ACTIVE = 0x00, 0x01) */
  fts_set_scan_active(sfd);
  usleep(20000);
  fflush(stdout);

  if (probe) {
    printf("[touch] Probing SPI FIFO (0x87) for 5 seconds — touch the screen now!\n");
    fflush(stdout);
    int count = 0;
    for (int t = 0; t < 500; t++) {
      uint8_t ev[FTS_EVT_SIZE] = {0};
      if (fts_read_fifo(sfd, ev, FTS_EVT_SIZE) == 0 && ev[0] != 0x00 && ev[0] != 0xFF) {
        int x = ev[2] | (ev[3] << 8);
        int y = ev[4] | (ev[5] << 8);
        printf("[touch] EVT: %02x %02x %02x %02x %02x %02x %02x %02x  (id=%x slot=%d x=%d y=%d)\n",
               ev[0], ev[1], ev[2], ev[3], ev[4], ev[5], ev[6], ev[7],
               ev[0] >> 4, (ev[1] & 0xF0) >> 4, x, y);
        fflush(stdout);
        if (++count >= 30) break;
      }
      usleep(10000);
    }
    if (count == 0) printf("[touch] (no non-empty FIFO events received)\n");
    if (rst_fd >= 0) close(rst_fd);
    return 0;
  }

  int ufd = setup_uinput();
  if (ufd < 0) {
    fprintf(stderr, "[touch] Cannot open /dev/uinput: %s\n", strerror(errno));
    return 1;
  }
  printf("[touch] psyche-fts-touch v2 active on %s (SPI 0x87, 10800x24000) -> /dev/uinput\n", dev);
  fflush(stdout);

  int active_mask = 0;
  int tid_counter = 1;
  int slot_tid[10] = {0};
  int logged = 0;
  uint8_t buf[FTS_EVT_SIZE * FTS_MAX_EVENTS];

  while (1) {
    memset(buf, 0, FTS_EVT_SIZE);
    if (fts_read_fifo(sfd, buf, FTS_EVT_SIZE) < 0) {
      usleep(20000);
      continue;
    }
    if (buf[0] == 0x00 || buf[0] == 0xFF) {
      usleep(5000); /* 200 Hz poll when idle */
      continue;
    }
    int rem = buf[7] & 0x1F;
    if (rem > FTS_MAX_EVENTS - 1) rem = FTS_MAX_EVENTS - 1;
    if (rem > 0) {
      if (fts_read_fifo(sfd, buf + FTS_EVT_SIZE, (size_t)rem * FTS_EVT_SIZE) < 0) {
        rem = 0;
      }
    }

    int dirty = 0;
    for (int i = 0; i < rem + 1; i++) {
      uint8_t *ev = buf + i * FTS_EVT_SIZE;
      if (ev[0] == 0x00 || ev[0] == 0xFF) break;
      uint8_t nibble = ev[0] >> 4;
      int slot = (ev[1] & 0xF0) >> 4;
      int x = ev[2] | (ev[3] << 8);
      int y = ev[4] | (ev[5] << 8);
      if (logged < 25) {
        printf("[touch] RAW: %02x %02x %02x %02x %02x %02x %02x %02x (n=%x s=%d x=%d y=%d)\n",
               ev[0], ev[1], ev[2], ev[3], ev[4], ev[5], ev[6], ev[7],
               nibble, slot, x, y);
        fflush(stdout);
        logged++;
      }
      if ((nibble == EVT_NIBBLE_ENTER || nibble == EVT_NIBBLE_MOTION || nibble == EVT_NIBBLE_LEAVE) && slot < 10) {
        if (x > PSYCHE_X_MAX) x = PSYCHE_X_MAX;
        if (y > PSYCHE_Y_MAX) y = PSYCHE_Y_MAX;
        emit(ufd, EV_ABS, ABS_MT_SLOT, slot);
        if (nibble == EVT_NIBBLE_LEAVE) {
          emit(ufd, EV_ABS, ABS_MT_TRACKING_ID, -1);
          slot_tid[slot] = 0;
          active_mask &= ~(1 << slot);
        } else {
          if (!slot_tid[slot]) slot_tid[slot] = tid_counter++;
          emit(ufd, EV_ABS, ABS_MT_TRACKING_ID, slot_tid[slot]);
          emit(ufd, EV_ABS, ABS_MT_POSITION_X, x);
          emit(ufd, EV_ABS, ABS_MT_POSITION_Y, y);
          emit(ufd, EV_ABS, ABS_X, x);
          emit(ufd, EV_ABS, ABS_Y, y);
          active_mask |= (1 << slot);
        }
        emit(ufd, EV_KEY, BTN_TOUCH, active_mask ? 1 : 0);
        emit(ufd, EV_KEY, BTN_TOOL_FINGER, active_mask ? 1 : 0);
        dirty = 1;
      }
    }
    if (dirty) emit(ufd, EV_SYN, SYN_REPORT, 0);
  }
  return 0;
}
