/* SPDX-License-Identifier: GPL-2.0-only */
/* Private to cam_sensor_util.c: shared by sensor, EEPROM and I2C flash. */
#ifndef CAM_XIAOMI_COMPAT_H
#define CAM_XIAOMI_COMPAT_H

#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of_gpio.h>

struct cam_xiaomi_gpio_vote {
	struct list_head list;
	struct device *dev;
	bool high;
};

struct cam_xiaomi_gpio {
	struct list_head list;
	struct list_head votes;
	unsigned int gpio;
	bool owned;
};

static DEFINE_MUTEX(cam_xiaomi_gpio_lock);
static LIST_HEAD(cam_xiaomi_gpios);

static struct cam_xiaomi_gpio *cam_xiaomi_gpio_find(unsigned int gpio)
{
	struct cam_xiaomi_gpio *pin;

	list_for_each_entry(pin, &cam_xiaomi_gpios, list)
		if (pin->gpio == gpio)
			return pin;
	return NULL;
}

static bool cam_xiaomi_gpio_high(struct cam_xiaomi_gpio *pin)
{
	struct cam_xiaomi_gpio_vote *vote;

	list_for_each_entry(vote, &pin->votes, list)
		if (vote->high)
			return true;
	return false;
}

static bool cam_xiaomi_is_custom1(struct device *dev, unsigned int gpio)
{
	u32 index;
	int number;

	if (!dev || !dev->of_node ||
		of_property_read_u32(dev->of_node, "gpio-custom1", &index))
		return false;
	number = of_get_named_gpio(dev->of_node, "gpios", index);
	return number >= 0 && number == gpio;
}

static int cam_xiaomi_gpio_request(struct device *dev, unsigned int gpio,
	unsigned long flags, const char *label)
{
	struct cam_xiaomi_gpio *pin;
	struct cam_xiaomi_gpio_vote *vote;
	int rc = 0;

	if (!cam_xiaomi_is_custom1(dev, gpio))
		return cam_res_mgr_gpio_request(dev, gpio, flags, label);
	mutex_lock(&cam_xiaomi_gpio_lock);
	pin = cam_xiaomi_gpio_find(gpio);
	if (pin) {
		list_for_each_entry(vote, &pin->votes, list)
			if (vote->dev == dev)
				goto out;
	}
	vote = kzalloc(sizeof(*vote), GFP_KERNEL);
	if (!vote) {
		rc = -ENOMEM;
		goto out;
	}
	if (!pin) {
		pin = kzalloc(sizeof(*pin), GFP_KERNEL);
		if (!pin) {
			kfree(vote);
			rc = -ENOMEM;
			goto out;
		}
		/* Do not reapply output-low when joining an existing owner. */
		rc = gpio_request_one(gpio, flags, label);
		if (rc && rc != -EBUSY) {
			kfree(pin);
			kfree(vote);
			goto out;
		}
		pin->owned = !rc;
		if (rc)
			CAM_WARN(CAM_SENSOR, "shared custom1 GPIO %u busy; continuing", gpio);
		rc = 0;
		pin->gpio = gpio;
		INIT_LIST_HEAD(&pin->votes);
		list_add_tail(&pin->list, &cam_xiaomi_gpios);
	}
	vote->dev = dev;
	list_add_tail(&vote->list, &pin->votes);
out:
	mutex_unlock(&cam_xiaomi_gpio_lock);
	return rc;
}

static int cam_xiaomi_gpio_set(struct device *dev, unsigned int gpio, int value)
{
	struct cam_xiaomi_gpio *pin;
	struct cam_xiaomi_gpio_vote *vote;
	int rc = 0;

	mutex_lock(&cam_xiaomi_gpio_lock);
	pin = cam_xiaomi_gpio_find(gpio);
	if (!pin) {
		mutex_unlock(&cam_xiaomi_gpio_lock);
		return cam_res_mgr_gpio_set_value(gpio, value);
	}
	rc = -EINVAL;
	list_for_each_entry(vote, &pin->votes, list) {
		if (vote->dev == dev) {
			/* One vote per device: repeated highs and custom2 aliases are idempotent. */
			vote->high = !!value;
			gpiod_set_raw_value_cansleep(gpio_to_desc(gpio), cam_xiaomi_gpio_high(pin));
			rc = 0;
			break;
		}
	}
	mutex_unlock(&cam_xiaomi_gpio_lock);
	return rc;
}

static void cam_xiaomi_gpio_free(struct device *dev, unsigned int gpio)
{
	struct cam_xiaomi_gpio *pin;
	struct cam_xiaomi_gpio_vote *vote, *tmp;

	mutex_lock(&cam_xiaomi_gpio_lock);
	pin = cam_xiaomi_gpio_find(gpio);
	if (!pin) {
		mutex_unlock(&cam_xiaomi_gpio_lock);
		/* A failed custom1 request must not free someone else's GPIO. */
		if (!cam_xiaomi_is_custom1(dev, gpio))
			cam_res_mgr_gpio_free(dev, gpio);
		return;
	}
	list_for_each_entry_safe(vote, tmp, &pin->votes, list) {
		if (vote->dev == dev) {
			list_del(&vote->list);
			kfree(vote);
			break;
		}
	}
	gpiod_set_raw_value_cansleep(gpio_to_desc(gpio), cam_xiaomi_gpio_high(pin));
	if (list_empty(&pin->votes)) {
		if (pin->owned)
			gpio_free(gpio);
		list_del(&pin->list);
		kfree(pin);
	}
	mutex_unlock(&cam_xiaomi_gpio_lock);
}

static int cam_xiaomi_pinctrl_suspend(struct cam_sensor_power_ctrl_t *ctrl)
{
	struct cam_xiaomi_gpio *pin;
	int rc = 0;

	/* Serialize the check with all high/low votes (no output-low glitch). */
	mutex_lock(&cam_xiaomi_gpio_lock);
	list_for_each_entry(pin, &cam_xiaomi_gpios, list)
		if (cam_xiaomi_gpio_high(pin))
			goto out;
	rc = pinctrl_select_state(ctrl->pinctrl_info.pinctrl,
		ctrl->pinctrl_info.gpio_state_suspend);
out:
	mutex_unlock(&cam_xiaomi_gpio_lock);
	return rc;
}

extern int wl2866d_camera_power_up(int out_iotype);
extern int wl2866d_camera_power_down(int out_iotype);

struct cam_xiaomi_ldo_rail {
	unsigned int users;
	int (*up)(int);
	int (*down)(int);
};

static DEFINE_MUTEX(cam_xiaomi_ldo_lock);
static struct cam_xiaomi_ldo_rail cam_xiaomi_rails[4];

static int cam_xiaomi_ldo(struct cam_sensor_power_ctrl_t *ctrl, int type, bool on)
{
	int output = type - SENSOR_WL2866D_DVDD1;
	struct cam_xiaomi_ldo_rail *rail;
	int rc = 0;

	if (output < 0 || output >= ARRAY_SIZE(cam_xiaomi_rails))
		return -EINVAL;
	rail = &cam_xiaomi_rails[output];

	mutex_lock(&cam_xiaomi_ldo_lock);
	if (on) {
		if (ctrl->xiaomi_ldo_mask & BIT(output))
			goto out;
		if (!rail->users) {
			rail->up = symbol_get(wl2866d_camera_power_up);
			rail->down = symbol_get(wl2866d_camera_power_down);
			if (!rail->up || !rail->down) {
				rc = -EPROBE_DEFER;
				goto put;
			}
			rc = rail->up(output);
			if (rc < 0)
				goto put;
		}
		rail->users++;
		ctrl->xiaomi_ldo_mask |= BIT(output);
	} else {
		if (!(ctrl->xiaomi_ldo_mask & BIT(output)))
			goto out;
		if (rail->users == 1) {
			rc = rail->down(output);
			if (rc < 0)
				goto out; /* Preserve the vote and module pins for retry. */
		}
		ctrl->xiaomi_ldo_mask &= ~BIT(output);
		if (!--rail->users)
			goto put;
	}
	goto out;
put:
	if (rail->up)
		symbol_put(wl2866d_camera_power_up);
	if (rail->down)
		symbol_put(wl2866d_camera_power_down);
	rail->up = NULL;
	rail->down = NULL;
out:
	mutex_unlock(&cam_xiaomi_ldo_lock);
	return rc;
}

#endif
