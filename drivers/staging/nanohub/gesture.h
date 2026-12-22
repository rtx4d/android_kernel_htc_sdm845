/* SPDX-License-Identifier: GPL-2.0 */
/* SPDX-FileCopyrightText: The LineageOS Project */

#ifndef _NANOHUB_GESTURE_H
#define _NANOHUB_GESTURE_H

#include <linux/types.h>

struct device;
struct nanohub_data;

int nanohub_gesture_init(struct nanohub_data *data, struct device *dev);
void nanohub_gesture_report(const u8 *buf, int len);
void nanohub_gesture_restore(void);
void nanohub_gesture_panel(bool on_hub);

/* Provided by main.c */
int nanohub_set_eza_setting(struct nanohub_data *data, u32 setting);
int nanohub_set_sensor_enabled(struct nanohub_data *data, u8 sens_type,
			       bool enable);

#endif /* _NANOHUB_GESTURE_H */
