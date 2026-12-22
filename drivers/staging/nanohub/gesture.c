// SPDX-License-Identifier: GPL-2.0
// SPDX-FileCopyrightText: The LineageOS Project
/*
 * Screen-off gestures detected by the sensor hub ("Motion Launch").
 *
 * The hub watches the touch panel while the display is off. It reports a
 * gesture only for the bits set in the easy access setting, and only while
 * its easy access sensor is enabled. Enable that sensor whenever the hub
 * takes over the panel and any gesture is wanted, and turn the reports into
 * key events, so the gestures work like the ones from a touch controller.
 *
 * The hub only looks for gestures for a few seconds after its accelerometer
 * sees the phone move, with the phone upright and the proximity sensor far.
 */

#define pr_fmt(fmt) "nanohub: gesture: " fmt

#include <linux/device.h>
#include <linux/input.h>
#include <linux/kernel.h>
#include <linux/mutex.h>
#include <linux/nanohub_htc.h>
#include <linux/sysfs.h>
#include <linux/workqueue.h>

#include "main.h"
#include "gesture.h"

/* Bits of the easy access setting */
#define EZA_SWIPE_UP		BIT(2)
#define EZA_SWIPE_DOWN		BIT(3)
#define EZA_SWIPE_LEFT		BIT(4)
#define EZA_SWIPE_RIGHT		BIT(5)
#define EZA_DOUBLE_SWIPE_DOWN	BIT(6)
#define EZA_DOUBLE_TAP		BIT(15)

/* Scan codes of the gestures other than double tap */
#define GESTURE_SWIPE_LEFT	0x280
#define GESTURE_SWIPE_RIGHT	0x281
#define GESTURE_SWIPE_UP	0x282
#define GESTURE_SWIPE_DOWN	0x283
#define GESTURE_DOUBLE_SWIPE_DOWN	0x284

/*
 * Offset of the gesture id in an easy access event: event type (4),
 * reference time (8) and first sample (4).
 */
#define EZA_EVENT_GESTURE	16

static const struct {
	u32 id;
	u32 bit;
	unsigned int code;
} gesture_map[] = {
	{ 2,  EZA_SWIPE_UP,	GESTURE_SWIPE_UP },
	{ 24, EZA_SWIPE_UP,	GESTURE_SWIPE_UP },
	{ 3,  EZA_SWIPE_DOWN,	GESTURE_SWIPE_DOWN },
	{ 25, EZA_SWIPE_DOWN,	GESTURE_SWIPE_DOWN },
	{ 4,  EZA_SWIPE_LEFT,	GESTURE_SWIPE_LEFT },
	{ 26, EZA_SWIPE_LEFT,	GESTURE_SWIPE_LEFT },
	{ 5,  EZA_SWIPE_RIGHT,	GESTURE_SWIPE_RIGHT },
	{ 27, EZA_SWIPE_RIGHT,	GESTURE_SWIPE_RIGHT },
	{ 6,  EZA_DOUBLE_SWIPE_DOWN,	GESTURE_DOUBLE_SWIPE_DOWN },
	{ 15, EZA_DOUBLE_TAP,	KEY_WAKEUP },
};

static struct {
	struct mutex lock;
	struct nanohub_data *data;
	struct input_dev *input;
	struct work_struct update;
	struct work_struct rearm;
	u32 mask;
	bool panel_on_hub;
	bool enabled;
} gs = {
	.lock = __MUTEX_INITIALIZER(gs.lock),
};

/* Called with gs.lock held */
static void gesture_set_enabled(bool enable)
{
	int ret;

	ret = nanohub_set_sensor_enabled(gs.data, SENS_TYPE_HTC_EASY_ACCESS,
					 enable);
	if (ret) {
		pr_err("failed to %s sensor: %d\n",
		       enable ? "enable" : "disable", ret);
		return;
	}

	gs.enabled = enable;
}

/*
 * Called with gs.lock held. The sensor is only enabled while the hub owns
 * the touch panel, like HTC's userspace did on every screen off. The hub
 * stops looking for gestures after it reports one until the sensor is
 * enabled again, so reenable it after each report with rearm set.
 */
static void gesture_apply(bool rearm)
{
	bool enable = gs.mask && gs.panel_on_hub;
	int ret;

	ret = nanohub_set_eza_setting(gs.data, gs.mask);
	if (ret)
		pr_err("failed to set mask 0x%x: %d\n", gs.mask, ret);

	if (rearm && enable && gs.enabled)
		gesture_set_enabled(false);

	if (enable != gs.enabled)
		gesture_set_enabled(enable);
}

static ssize_t gesture_control_show(struct device *dev,
				    struct device_attribute *attr, char *buf)
{
	ssize_t ret;

	mutex_lock(&gs.lock);
	ret = scnprintf(buf, PAGE_SIZE, "%x\n", gs.mask & ~EZA_DOUBLE_TAP);
	mutex_unlock(&gs.lock);

	return ret;
}

static ssize_t gesture_control_store(struct device *dev,
				     struct device_attribute *attr,
				     const char *buf, size_t count)
{
	u32 mask;
	int ret;

	ret = kstrtou32(buf, 16, &mask);
	if (ret)
		return ret;

	mutex_lock(&gs.lock);
	gs.mask = (gs.mask & EZA_DOUBLE_TAP) | (mask & ~EZA_DOUBLE_TAP);
	gesture_apply(false);
	mutex_unlock(&gs.lock);

	return count;
}
static DEVICE_ATTR_RW(gesture_control);

static ssize_t double_tap_show(struct device *dev,
			       struct device_attribute *attr, char *buf)
{
	return scnprintf(buf, PAGE_SIZE, "%d\n", !!(gs.mask & EZA_DOUBLE_TAP));
}

static ssize_t double_tap_store(struct device *dev,
				struct device_attribute *attr,
				const char *buf, size_t count)
{
	bool enable;
	int ret;

	ret = strtobool(buf, &enable);
	if (ret)
		return ret;

	mutex_lock(&gs.lock);
	if (enable)
		gs.mask |= EZA_DOUBLE_TAP;
	else
		gs.mask &= ~EZA_DOUBLE_TAP;
	gesture_apply(false);
	mutex_unlock(&gs.lock);

	return count;
}
static DEVICE_ATTR_RW(double_tap);

static struct attribute *gesture_attrs[] = {
	&dev_attr_gesture_control.attr,
	&dev_attr_double_tap.attr,
	NULL,
};

static const struct attribute_group gesture_group = {
	.attrs = gesture_attrs,
};

static void gesture_update_work(struct work_struct *work)
{
	mutex_lock(&gs.lock);
	gesture_apply(false);
	mutex_unlock(&gs.lock);
}

static void gesture_rearm_work(struct work_struct *work)
{
	mutex_lock(&gs.lock);
	gesture_apply(true);
	mutex_unlock(&gs.lock);
}

void nanohub_gesture_panel(bool on_hub)
{
	if (!gs.input)
		return;

	mutex_lock(&gs.lock);
	gs.panel_on_hub = on_hub;
	mutex_unlock(&gs.lock);

	schedule_work(&gs.update);
}

void nanohub_gesture_report(const u8 *buf, int len)
{
	unsigned int code = 0;
	u32 id, mask;
	int i;

	print_hex_dump_debug("nanohub: gesture: event ", DUMP_PREFIX_OFFSET,
			     16, 1, buf, min(len, 48), false);

	if (gs.input)
		schedule_work(&gs.rearm);

	if (!gs.input || len < EZA_EVENT_GESTURE + sizeof(u32)) {
		pr_debug("short event, len %d\n", len);
		return;
	}

	id = le32_to_cpup((const __le32 *)(buf + EZA_EVENT_GESTURE));

	mutex_lock(&gs.lock);
	mask = gs.mask;
	mutex_unlock(&gs.lock);

	for (i = 0; i < ARRAY_SIZE(gesture_map); i++) {
		if (gesture_map[i].id == id && (mask & gesture_map[i].bit)) {
			code = gesture_map[i].code;
			break;
		}
	}

	if (!code) {
		pr_info("ignore gesture %u [mask 0x%x]\n", id, mask);
		return;
	}

	pr_info("report gesture %u as 0x%x\n", id, code);
	input_report_key(gs.input, code, 1);
	input_sync(gs.input);
	input_report_key(gs.input, code, 0);
	input_sync(gs.input);
}

void nanohub_gesture_restore(void)
{
	mutex_lock(&gs.lock);
	if (gs.data) {
		gs.enabled = false;
		gesture_apply(false);
	}
	mutex_unlock(&gs.lock);
}

int nanohub_gesture_init(struct nanohub_data *data, struct device *dev)
{
	struct input_dev *input;
	int i, ret;

	input = input_allocate_device();
	if (!input)
		return -ENOMEM;

	input->name = "nanohub-gesture";
	input->id.bustype = BUS_VIRTUAL;
	for (i = 0; i < ARRAY_SIZE(gesture_map); i++)
		input_set_capability(input, EV_KEY, gesture_map[i].code);

	ret = input_register_device(input);
	if (ret) {
		input_free_device(input);
		return ret;
	}

	ret = sysfs_create_group(&dev->kobj, &gesture_group);
	if (ret) {
		input_unregister_device(input);
		return ret;
	}

	INIT_WORK(&gs.update, gesture_update_work);
	INIT_WORK(&gs.rearm, gesture_rearm_work);

	mutex_lock(&gs.lock);
	gs.data = data;
	gs.input = input;
	mutex_unlock(&gs.lock);

	return 0;
}
