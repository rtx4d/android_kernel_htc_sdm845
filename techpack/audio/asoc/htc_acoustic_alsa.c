/* htc_acoustic_alsa.c
 *
 * Copyright (C) 2012 HTC Corporation.
 *
 * This software is licensed under the terms of the GNU General Public
 * License version 2, as published by the Free Software Foundation, and
 * may be copied, distributed, and modified under those terms.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 */

#include <linux/fs.h>
#include <linux/miscdevice.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/pm_wakeup.h>
#include <linux/slab.h>
#include <linux/uaccess.h>
#include <asoc/htc_acoustic_alsa.h>

#define D(fmt, args...) pr_info("[AUD] htc-acoustic: " fmt, ##args)
#define E(fmt, args...) pr_err("[AUD] htc-acoustic: " fmt, ##args)

static DEFINE_MUTEX(api_lock);
static struct acoustic_ops *the_ops;
static struct wakeup_source htc_acoustic_wakelock;
static struct wakeup_source htc_acoustic_wakelock_timeout;

void htc_acoustic_register_ops(struct acoustic_ops *ops)
{
	mutex_lock(&api_lock);
	the_ops = ops;
	mutex_unlock(&api_lock);
}
EXPORT_SYMBOL(htc_acoustic_register_ops);

void htc_set_q6_effect(int port_id, int topology)
{
	if (the_ops && the_ops->set_q6_effect)
		the_ops->set_q6_effect(port_id, topology);
}
EXPORT_SYMBOL(htc_set_q6_effect);

static long acoustic_ioctl(struct file *file, unsigned int cmd,
			   unsigned long arg)
{
	void __user *argp = (void __user *)arg;
	unsigned int size = _IOC_SIZE(cmd);
	unsigned char *buf;
	int s32_value = 0;
	int rc = 0;

	if (_IOC_TYPE(cmd) != ACOUSTIC_IOCTL_MAGIC)
		return -ENOTTY;

	buf = kzalloc(size, GFP_KERNEL);
	if (!buf)
		return -ENOMEM;

	if ((_IOC_DIR(cmd) & _IOC_WRITE) && copy_from_user(buf, argp, size)) {
		kfree(buf);
		return -EFAULT;
	}

	mutex_lock(&api_lock);
	switch (cmd) {
	case ACOUSTIC_GET_HW_COMPONENT:
		if (the_ops && the_ops->get_hw_component)
			s32_value = the_ops->get_hw_component();
		if (sizeof(s32_value) <= size)
			memcpy(buf, &s32_value, sizeof(s32_value));
		else
			rc = -EINVAL;
		break;
	case ACOUSTIC_UPDATE_BEATS_STATUS:
	case ACOUSTIC_UPDATE_DQ_STATUS:
		/* Only reported to the HTC apps through extcon on stock */
		break;
	case ACOUSTIC_CONTROL_WAKELOCK:
		if (sizeof(s32_value) > size) {
			rc = -EINVAL;
			break;
		}
		memcpy(&s32_value, buf, sizeof(s32_value));
		if (s32_value == 1) {
			__pm_wakeup_event(&htc_acoustic_wakelock,
					  jiffies_to_msecs(60 * HZ));
		} else if (s32_value == 0 || s32_value == -1) {
			__pm_wakeup_event(&htc_acoustic_wakelock_timeout,
					  jiffies_to_msecs(HZ));
			__pm_relax(&htc_acoustic_wakelock);
		} else {
			rc = -EINVAL;
		}
		break;
	case ACOUSTIC_GET_HEADSET_TYPE:
		if (the_ops && the_ops->get_headsetType)
			s32_value = the_ops->get_headsetType();
		if (sizeof(s32_value) <= size)
			memcpy(buf, &s32_value, sizeof(s32_value));
		else
			rc = -EINVAL;
		break;
	case ACOUSTIC_MSM_SETPARAM:
		if (sizeof(htc_adsp_params_ioctl_t) == size &&
		    the_ops && the_ops->msm_setparam)
			the_ops->msm_setparam((htc_adsp_params_ioctl_t *)buf);
		break;
	default:
		rc = -EINVAL;
		break;
	}
	mutex_unlock(&api_lock);

	if (!rc && (_IOC_DIR(cmd) & _IOC_READ) && copy_to_user(argp, buf, size))
		rc = -EFAULT;

	kfree(buf);
	return rc;
}

static const struct file_operations acoustic_fops = {
	.owner = THIS_MODULE,
	.unlocked_ioctl = acoustic_ioctl,
	.compat_ioctl = acoustic_ioctl,
};

static struct miscdevice acoustic_misc = {
	.minor = MISC_DYNAMIC_MINOR,
	.name = "htc-acoustic",
	.fops = &acoustic_fops,
};

static int __init acoustic_init(void)
{
	int ret;

	wakeup_source_init(&htc_acoustic_wakelock, "htc_acoustic");
	wakeup_source_init(&htc_acoustic_wakelock_timeout,
			   "htc_acoustic_timeout");

	ret = misc_register(&acoustic_misc);
	if (ret < 0)
		E("failed to register misc device: %d\n", ret);

	return ret;
}

static void __exit acoustic_exit(void)
{
	misc_deregister(&acoustic_misc);
	wakeup_source_trash(&htc_acoustic_wakelock);
	wakeup_source_trash(&htc_acoustic_wakelock_timeout);
}

module_init(acoustic_init);
module_exit(acoustic_exit);
MODULE_LICENSE("GPL v2");
