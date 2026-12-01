/* SPDX-License-Identifier: Apache-2.0 */
/*
 * The Oasis 1's accelerometer, a Bosch BMA2x2 (patches/android-core/1061).
 *
 * The samples are read from the driver's bst class device rather than from its
 * input device: /dev/input/eventN is root:input and the HIDL service runs as
 * system without the input group, while the sysfs files are at one fixed path
 * that init can hand to system (init.duet.hardware.rc) and policy can label
 * (sepolicy-duet). "value" reads the chip at that moment; "enable" moves it
 * between normal and suspend mode and "delay" sets the driver's own polling.
 *
 * The axes are the chip's, as the stock system set them (place 0). Which way
 * the chip sits under this panel has not been measured, so the mapping onto
 * Android's axes is Bosch's placement table P0-P7, chosen by
 * ro.vendor.pw3.accel.place and, for trying them out on a device,
 * debug.pw3.accel.place.
 */

#define _GNU_SOURCE /* pipe2 */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <cutils/properties.h>
#include <hardware/hardware.h>
#include <hardware/sensors.h>
#include <log/log.h>

#define ACC_DIR "/sys/devices/virtual/bst/ACC/"
#define ACC_HANDLE 1
/* The driver clamps its polling delay to 200 ms (BMA2X2_MAX_DELAY). */
#define MIN_DELAY_MS 20
#define MAX_DELAY_MS 200

/* bst_axis_remap_tab_dft in the driver: target axis i = sign[i] * source[src[i]]. */
static const struct { int src[3]; int sign[3]; } places[8] = {
    {{0, 1, 2}, { 1,  1,  1}}, {{1, 0, 2}, { 1, -1,  1}},
    {{0, 1, 2}, {-1, -1,  1}}, {{1, 0, 2}, {-1,  1,  1}},
    {{0, 1, 2}, {-1,  1, -1}}, {{1, 0, 2}, {-1, -1, -1}},
    {{0, 1, 2}, { 1, -1, -1}}, {{1, 0, 2}, { 1,  1, -1}},
};

static struct sensor_t accel = {
    .name = "BMA2x2 3-axis Accelerometer",
    .vendor = "Bosch Sensortec",
    .version = 1,
    .handle = ACC_HANDLE,
    .type = SENSOR_TYPE_ACCELEROMETER,
    .maxRange = 2.0f * GRAVITY_EARTH,
    .resolution = GRAVITY_EARTH / 1024.0f,
    .power = 0.13f,
    .minDelay = MIN_DELAY_MS * 1000,
    .stringType = SENSOR_STRING_TYPE_ACCELEROMETER,
    .maxDelay = MAX_DELAY_MS * 1000,
    .flags = SENSOR_FLAG_CONTINUOUS_MODE,
};

struct accel_device {
    sensors_poll_device_1_t device;
    pthread_mutex_t lock;
    int wake[2];
    int enabled;
    int delay_ms;
    int pending_flushes;
    float scale; /* m/s^2 per LSB */
    int place;
};

static int read_text(const char *name, char *buf, size_t size) {
    int fd = open(name, O_RDONLY | O_CLOEXEC);
    if (fd < 0) return -errno;
    ssize_t n = read(fd, buf, size - 1);
    int err = errno;
    close(fd);
    if (n < 0) return -err;
    buf[n] = '\0';
    return 0;
}

static int write_int(const char *name, int value) {
    char buf[16];
    int fd = open(name, O_WRONLY | O_CLOEXEC);
    if (fd < 0) return -errno;
    int len = snprintf(buf, sizeof(buf), "%d", value);
    int ok = write(fd, buf, len) == len;
    int err = errno;
    close(fd);
    return ok ? 0 : -err;
}

/* LSB per g, and the range in g, from the chip and its range setting
 * (bma2x2_sensor_bitwidth and BMA2X2_RANGE_* in the driver). */
static float lsb_per_g(int *range_g) {
    char buf[32];
    int bits = 12, g = 2;
    if (read_text(ACC_DIR "chip_id", buf, sizeof(buf)) == 0) {
        switch (strtol(buf, NULL, 10)) {
            case 0xfb: bits = 14; break; /* BMA280 */
            case 0xf9: bits = 10; break; /* BMA250E */
            case 0xf8: bits = 8; break;  /* BMA222E */
            default: bits = 12; break;   /* BMA255, BMA355 */
        }
    }
    if (read_text(ACC_DIR "range", buf, sizeof(buf)) == 0) {
        switch (strtol(buf, NULL, 10)) {
            case 5: g = 4; break;
            case 8: g = 8; break;
            case 12: g = 16; break;
            default: g = 2; break;
        }
    }
    *range_g = g;
    return (float)(1 << (bits - 1)) / g;
}

static int current_place(void) {
    char value[PROPERTY_VALUE_MAX];
    if (property_get("debug.pw3.accel.place", value, NULL) <= 0)
        property_get("ro.vendor.pw3.accel.place", value, "0");
    int place = atoi(value);
    return place >= 0 && place < 8 ? place : 0;
}

static void wake_poll(struct accel_device *dev) {
    char c = 0;
    if (write(dev->wake[1], &c, 1) < 0 && errno != EAGAIN)
        ALOGW("wake: %s", strerror(errno));
}

static int64_t now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_BOOTTIME, &ts);
    return (int64_t)ts.tv_sec * 1000000000LL + ts.tv_nsec;
}

static int set_delay_locked(struct accel_device *dev, int64_t ns) {
    int ms = (int)(ns / 1000000);
    if (ms < MIN_DELAY_MS) ms = MIN_DELAY_MS;
    if (ms > MAX_DELAY_MS) ms = MAX_DELAY_MS;
    dev->delay_ms = ms;
    return write_int(ACC_DIR "delay", ms);
}

static int accel_activate(struct sensors_poll_device_t *d, int handle, int enabled) {
    struct accel_device *dev = (struct accel_device *)d;
    if (handle != ACC_HANDLE) return -EINVAL;
    pthread_mutex_lock(&dev->lock);
    int err = 0;
    if (enabled) {
        dev->place = current_place();
        err = write_int(ACC_DIR "delay", dev->delay_ms);
    }
    if (err == 0) err = write_int(ACC_DIR "enable", enabled ? 1 : 0);
    if (err == 0) dev->enabled = enabled != 0;
    else ALOGE("activate %d: %s", enabled, strerror(-err));
    pthread_mutex_unlock(&dev->lock);
    wake_poll(dev);
    return err;
}

static int accel_set_delay(struct sensors_poll_device_t *d, int handle, int64_t ns) {
    struct accel_device *dev = (struct accel_device *)d;
    if (handle != ACC_HANDLE) return -EINVAL;
    pthread_mutex_lock(&dev->lock);
    int err = set_delay_locked(dev, ns);
    pthread_mutex_unlock(&dev->lock);
    wake_poll(dev);
    return err;
}

static int accel_batch(struct sensors_poll_device_1 *d, int handle, int flags,
                       int64_t period_ns, int64_t timeout) {
    (void)flags;
    (void)timeout;
    return accel_set_delay((struct sensors_poll_device_t *)d, handle, period_ns);
}

static int accel_flush(struct sensors_poll_device_1 *d, int handle) {
    struct accel_device *dev = (struct accel_device *)d;
    if (handle != ACC_HANDLE) return -EINVAL;
    pthread_mutex_lock(&dev->lock);
    int enabled = dev->enabled;
    if (enabled) dev->pending_flushes++;
    pthread_mutex_unlock(&dev->lock);
    if (!enabled) return -EINVAL;
    wake_poll(dev);
    return 0;
}

static int accel_poll(struct sensors_poll_device_t *d, sensors_event_t *data, int count) {
    struct accel_device *dev = (struct accel_device *)d;
    if (count < 1) return -EINVAL;
    for (;;) {
        pthread_mutex_lock(&dev->lock);
        if (dev->pending_flushes > 0) {
            dev->pending_flushes--;
            pthread_mutex_unlock(&dev->lock);
            memset(data, 0, sizeof(*data));
            data->version = META_DATA_VERSION;
            data->type = SENSOR_TYPE_META_DATA;
            data->meta_data.what = META_DATA_FLUSH_COMPLETE;
            data->meta_data.sensor = ACC_HANDLE;
            return 1;
        }
        int enabled = dev->enabled;
        int timeout = enabled ? dev->delay_ms : -1;
        pthread_mutex_unlock(&dev->lock);

        struct pollfd pfd = { .fd = dev->wake[0], .events = POLLIN };
        int n = poll(&pfd, 1, timeout);
        if (n < 0 && errno != EINTR) return -errno;
        if (n > 0) {
            char drain[16];
            while (read(dev->wake[0], drain, sizeof(drain)) > 0) {}
            continue;
        }
        if (n != 0 || !enabled) continue;

        char buf[64];
        int raw[3];
        if (read_text(ACC_DIR "value", buf, sizeof(buf)) != 0 ||
            sscanf(buf, "%d %d %d", &raw[0], &raw[1], &raw[2]) != 3)
            continue;
        pthread_mutex_lock(&dev->lock);
        int place = dev->place;
        int still_enabled = dev->enabled;
        pthread_mutex_unlock(&dev->lock);
        if (!still_enabled) continue;

        memset(data, 0, sizeof(*data));
        data->version = sizeof(*data);
        data->sensor = ACC_HANDLE;
        data->type = SENSOR_TYPE_ACCELEROMETER;
        data->timestamp = now_ns();
        for (int i = 0; i < 3; i++)
            data->acceleration.v[i] =
                    places[place].sign[i] * raw[places[place].src[i]] * dev->scale;
        data->acceleration.status = SENSOR_STATUS_ACCURACY_MEDIUM;
        return 1;
    }
}

static int accel_close(struct hw_device_t *d) {
    struct accel_device *dev = (struct accel_device *)d;
    write_int(ACC_DIR "enable", 0);
    close(dev->wake[0]);
    close(dev->wake[1]);
    pthread_mutex_destroy(&dev->lock);
    free(dev);
    return 0;
}

static int sensors_list(struct sensors_module_t *module, struct sensor_t const **list) {
    (void)module;
    /* No sensor when the driver did not find the chip (or is not this kernel's). */
    if (access(ACC_DIR "value", F_OK) != 0) {
        *list = NULL;
        return 0;
    }
    *list = &accel;
    return 1;
}

static int accel_open(const struct hw_module_t *module, const char *id, struct hw_device_t **out) {
    if (strcmp(id, SENSORS_HARDWARE_POLL) != 0) return -EINVAL;
    struct accel_device *dev = calloc(1, sizeof(*dev));
    if (!dev) return -ENOMEM;
    if (pipe2(dev->wake, O_CLOEXEC | O_NONBLOCK) != 0) {
        int err = -errno;
        free(dev);
        return err;
    }
    pthread_mutex_init(&dev->lock, NULL);
    dev->delay_ms = MAX_DELAY_MS;
    int range_g;
    float lsb = lsb_per_g(&range_g);
    dev->scale = GRAVITY_EARTH / lsb;
    accel.resolution = dev->scale;
    accel.maxRange = range_g * GRAVITY_EARTH;
    dev->place = current_place();

    dev->device.common.tag = HARDWARE_DEVICE_TAG;
    dev->device.common.version = SENSORS_DEVICE_API_VERSION_1_3;
    dev->device.common.module = (struct hw_module_t *)module;
    dev->device.common.close = accel_close;
    dev->device.activate = accel_activate;
    dev->device.setDelay = accel_set_delay;
    dev->device.poll = accel_poll;
    dev->device.batch = accel_batch;
    dev->device.flush = accel_flush;
    *out = &dev->device.common;
    ALOGI("accelerometer: %.0f LSB/g, place %d", lsb, dev->place);
    return 0;
}

static struct hw_module_methods_t sensors_methods = {
    .open = accel_open,
};

struct sensors_module_t HAL_MODULE_INFO_SYM = {
    .common = {
        .tag = HARDWARE_MODULE_TAG,
        .module_api_version = SENSORS_MODULE_API_VERSION_0_1,
        .hal_api_version = HARDWARE_HAL_API_VERSION,
        .id = SENSORS_HARDWARE_MODULE_ID,
        .name = "Kindle Oasis 1 sensors",
        .author = "Kindle Oasis 1 port",
        .methods = &sensors_methods,
    },
    .get_sensors_list = sensors_list,
};
