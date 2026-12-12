// SPDX-License-Identifier: GPL-2.0-only
/*
 * Read-only MAX77775 fuel-gauge and charger status for e3q.
 *
 * Copyright 2026 Eltun Mamedov
 *
 * The MAX77775 MFD core owns the I2C clients and provides charger and
 * fuel-gauge regmaps. This driver reads those maps and reports a limited set
 * of values through the power-supply class; it does not write registers or
 * control charging.
 */

#include <linux/bitops.h>
#include <linux/err.h>
#include <linux/kernel.h>
#include <linux/math64.h>
#include <linux/mfd/max77775.h>
#include <linux/module.h>
#include <linux/platform_device.h>
#include <linux/power_supply.h>
#include <linux/regmap.h>
#include <linux/slab.h>

#define MAX77775_FG_REG_STATUS             0x00
#define MAX77775_FG_REG_REPSOC             0x06
#define MAX77775_FG_REG_VCELL              0x09
#define MAX77775_FG_STATUS_BAT_ABSENT      BIT(3)

#define MAX77775_CHG_REG_DETAILS_00        0xb3
#define MAX77775_CHG_DETAILS_CHGIN_MASK    GENMASK(6, 5)
#define MAX77775_CHG_DETAILS_CHGIN_SHIFT   5
#define MAX77775_CHG_DETAILS_CHGIN_VALID   0x3
#define MAX77775_CHG_REG_DETAILS_01        0xb4
#define MAX77775_CHG_DETAILS_CHG_MASK      GENMASK(3, 0)

struct max77775_battery {
	struct max77775 *chip;
};

struct max77775_charger {
	struct max77775 *chip;
};

static int max77775_battery_read_word(struct regmap *map, unsigned int reg,
				      u16 *value)
{
	u8 data[2];
	int ret;

	ret = regmap_bulk_read(map, reg, data, sizeof(data));
	if (ret)
		return ret;

	*value = data[0] | ((u16)data[1] << 8);
	return 0;
}

static int max77775_battery_get_status(struct max77775_battery *battery,
				       union power_supply_propval *value)
{
	unsigned int details;
	int ret;

	ret = regmap_read(battery->chip->regmap_charger,
			  MAX77775_CHG_REG_DETAILS_01, &details);
	if (ret)
		return ret;

	switch (details & MAX77775_CHG_DETAILS_CHG_MASK) {
	case 0x0:
	case 0x1:
	case 0x2:
		value->intval = POWER_SUPPLY_STATUS_CHARGING;
		break;
	case 0x3:
	case 0x4:
		value->intval = POWER_SUPPLY_STATUS_FULL;
		break;
	case 0x5:
	case 0x6:
		value->intval = POWER_SUPPLY_STATUS_NOT_CHARGING;
		break;
	case 0x7:
	case 0x8:
	case 0xa:
	case 0xb:
		value->intval = POWER_SUPPLY_STATUS_DISCHARGING;
		break;
	default:
		value->intval = POWER_SUPPLY_STATUS_UNKNOWN;
		break;
	}

	return 0;
}

static int max77775_charger_get_property(struct power_supply *psy,
					 enum power_supply_property psp,
					 union power_supply_propval *value)
{
	struct max77775_charger *charger = power_supply_get_drvdata(psy);
	unsigned int details;
	int ret;

	if (psp != POWER_SUPPLY_PROP_ONLINE)
		return -EINVAL;

	ret = regmap_read(charger->chip->regmap_charger,
			  MAX77775_CHG_REG_DETAILS_00, &details);
	if (ret)
		return ret;

	value->intval = ((details & MAX77775_CHG_DETAILS_CHGIN_MASK) >>
			 MAX77775_CHG_DETAILS_CHGIN_SHIFT) ==
			MAX77775_CHG_DETAILS_CHGIN_VALID;
	return 0;
}

static const enum power_supply_property max77775_charger_properties[] = {
	POWER_SUPPLY_PROP_ONLINE,
};

static const struct power_supply_desc max77775_charger_desc = {
	.name = "max77775-usb",
	.type = POWER_SUPPLY_TYPE_USB,
	.properties = max77775_charger_properties,
	.num_properties = ARRAY_SIZE(max77775_charger_properties),
	.get_property = max77775_charger_get_property,
};

static int max77775_battery_get_property(struct power_supply *psy,
					 enum power_supply_property psp,
					 union power_supply_propval *value)
{
	struct max77775_battery *battery = power_supply_get_drvdata(psy);
	unsigned int status;
	u16 raw;
	int ret;

	switch (psp) {
	case POWER_SUPPLY_PROP_PRESENT:
		ret = regmap_read(battery->chip->regmap_fuel_gauge,
				  MAX77775_FG_REG_STATUS, &status);
		if (ret)
			return ret;
		value->intval = !(status & MAX77775_FG_STATUS_BAT_ABSENT);
		return 0;
	case POWER_SUPPLY_PROP_CAPACITY:
		ret = max77775_battery_read_word(battery->chip->regmap_fuel_gauge,
						 MAX77775_FG_REG_REPSOC, &raw);
		if (ret)
			return ret;
		/* REPSOC is an unsigned 8.8 fixed-point percentage. */
		value->intval = min_t(unsigned int,
				      raw / 256, 100);
		return 0;
	case POWER_SUPPLY_PROP_VOLTAGE_NOW:
		ret = max77775_battery_read_word(battery->chip->regmap_fuel_gauge,
						 MAX77775_FG_REG_VCELL, &raw);
		if (ret)
			return ret;
		/* VCELL has a 78.125 uV/LSB resolution. */
		value->intval = div_u64((u64)raw * 78125, 1000);
		return 0;
	case POWER_SUPPLY_PROP_STATUS:
		return max77775_battery_get_status(battery, value);
	default:
		return -EINVAL;
	}
}

static const enum power_supply_property max77775_battery_properties[] = {
	POWER_SUPPLY_PROP_PRESENT,
	POWER_SUPPLY_PROP_CAPACITY,
	POWER_SUPPLY_PROP_VOLTAGE_NOW,
	POWER_SUPPLY_PROP_STATUS,
};

static const struct power_supply_desc max77775_battery_desc = {
	.name = "max77775-battery",
	.type = POWER_SUPPLY_TYPE_BATTERY,
	.properties = max77775_battery_properties,
	.num_properties = ARRAY_SIZE(max77775_battery_properties),
	.get_property = max77775_battery_get_property,
};

static int max77775_battery_probe(struct platform_device *pdev)
{
	struct power_supply_config psy_cfg = {};
	struct max77775_battery *battery;
	struct max77775_charger *charger;
	struct max77775 *chip;
	struct power_supply *psy;

	chip = dev_get_drvdata(pdev->dev.parent);
	if (!chip || !chip->regmap_charger || !chip->regmap_fuel_gauge)
		return dev_err_probe(&pdev->dev, -EPROBE_DEFER,
				     "MAX77775 regmaps are not ready\n");

	battery = devm_kzalloc(&pdev->dev, sizeof(*battery), GFP_KERNEL);
	if (!battery)
		return -ENOMEM;

	battery->chip = chip;
	psy_cfg.drv_data = battery;
	psy = devm_power_supply_register(&pdev->dev, &max77775_battery_desc,
					 &psy_cfg);
	if (IS_ERR(psy))
		return dev_err_probe(&pdev->dev, PTR_ERR(psy),
				     "failed to register battery supply\n");

	charger = devm_kzalloc(&pdev->dev, sizeof(*charger), GFP_KERNEL);
	if (!charger)
		return -ENOMEM;

	charger->chip = chip;
	psy_cfg.drv_data = charger;
	psy = devm_power_supply_register(&pdev->dev, &max77775_charger_desc,
					 &psy_cfg);
	if (IS_ERR(psy))
		return dev_err_probe(&pdev->dev, PTR_ERR(psy),
				     "failed to register USB input supply\n");

	dev_info(&pdev->dev,
		 "read-only battery and USB input supplies registered\n");
	return 0;
}

static struct platform_driver max77775_battery_driver = {
	.probe = max77775_battery_probe,
	.driver = {
		.name = "max77775-fuel-gauge",
	},
};
module_platform_driver(max77775_battery_driver);

MODULE_ALIAS("platform:max77775-fuel-gauge");
MODULE_DESCRIPTION("Read-only MAX77775 battery and USB input supplies");
MODULE_LICENSE("GPL");
