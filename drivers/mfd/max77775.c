// SPDX-License-Identifier: GPL-2.0-only
/*
 * Core driver for the Maxim MAX77775 companion PMIC
 *
 * Copyright 2026 Eltun Mamedov
 */

#include <linux/array_size.h>
#include <linux/device.h>
#include <linux/err.h>
#include <linux/i2c.h>
#include <linux/mfd/core.h>
#include <linux/mfd/max77775.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/regmap.h>

#define MAX77775_DEVICE_ID		0x75
#define MAX77775_SUPPORTED_REVISION	0x02
#define MAX77775_SUPPORTED_PRODUCT_ID	0x02

enum max77775_i2c_subdev_id {
	MAX77775_I2C_SUBDEV_USBC,
	MAX77775_I2C_SUBDEV_CHARGER,
	MAX77775_I2C_SUBDEV_FUEL_GAUGE,
};

struct max77775_i2c_subdev {
	enum max77775_i2c_subdev_id id;
	const struct regmap_config *config;
	u16 address;
};

static bool max77775_read_only_reg(struct device *dev, unsigned int reg)
{
	return false;
}

static bool max77775_top_readable_reg(struct device *dev, unsigned int reg)
{
	switch (reg) {
	case MAX77775_PMIC_REG_ID ... MAX77775_PMIC_REG_MAINCTRL1:
	case MAX77775_PMIC_REG_INTSRC ... MAX77775_PMIC_REG_SYSTEM_INT:
	case MAX77775_PMIC_REG_SYSTEM_INT_MASK:
	case MAX77775_PMIC_REG_SW_RESET:
		return true;
	default:
		return false;
	}
}

static bool max77775_usbc_readable_reg(struct device *dev, unsigned int reg)
{
	return (reg >= MAX77775_USBC_REG_FW_REVISION && reg <= 0x16) ||
	       (reg >= MAX77775_USBC_REG_AP_DATAIN0 &&
		reg <= MAX77775_USBC_REG_AP_DATAIN32);
}

static bool max77775_usbc_mailbox_writeable_reg(struct device *dev,
						unsigned int reg)
{
	return reg >= MAX77775_USBC_REG_AP_DATAOUT0 &&
	       reg <= MAX77775_USBC_REG_AP_DATAOUT32;
}

static const struct regmap_config max77775_regmap_config_top = {
	.name = "top",
	.reg_bits = 8,
	.val_bits = 8,
	.max_register = MAX77775_PMIC_REG_SW_RESET,
	.readable_reg = max77775_top_readable_reg,
	.writeable_reg = max77775_read_only_reg,
	.cache_type = REGCACHE_NONE,
};

static const struct regmap_config max77775_regmap_config_usbc = {
	.name = "usbc",
	.reg_bits = 8,
	.val_bits = 8,
	.max_register = MAX77775_USBC_REG_SW_RESET,
	.readable_reg = max77775_usbc_readable_reg,
	.writeable_reg = max77775_usbc_mailbox_writeable_reg,
	.cache_type = REGCACHE_NONE,
};

static const struct regmap_config max77775_regmap_config_charger = {
	.name = "charger",
	.reg_bits = 8,
	.val_bits = 8,
	.max_register = 0xc8,
	.writeable_reg = max77775_read_only_reg,
	.cache_type = REGCACHE_NONE,
};

static const struct regmap_config max77775_regmap_config_fuel_gauge = {
	.name = "fuel-gauge",
	.reg_bits = 8,
	.val_bits = 8,
	.max_register = 0xff,
	.writeable_reg = max77775_read_only_reg,
	.cache_type = REGCACHE_NONE,
};

static const struct max77775_i2c_subdev max77775_i2c_subdevs[] = {
	{
		.id = MAX77775_I2C_SUBDEV_USBC,
		.config = &max77775_regmap_config_usbc,
		.address = MAX77775_I2C_ADDR_USBC,
	}, {
		.id = MAX77775_I2C_SUBDEV_CHARGER,
		.config = &max77775_regmap_config_charger,
		.address = MAX77775_I2C_ADDR_CHARGER,
	}, {
		.id = MAX77775_I2C_SUBDEV_FUEL_GAUGE,
		.config = &max77775_regmap_config_fuel_gauge,
		.address = MAX77775_I2C_ADDR_FUEL_GAUGE,
	},
};

static const struct mfd_cell max77775_cells[] = {
	{ .name = "max77775-usbc" },
	{ .name = "max77775-charger" },
	{ .name = "max77775-fuel-gauge" },
};

static int max77775_create_i2c_subdev(struct i2c_client *client,
				      struct max77775 *max77775,
				      const struct max77775_i2c_subdev *subdev)
{
	struct i2c_client *subclient;
	struct regmap *regmap;

	subclient = devm_i2c_new_dummy_device(&client->dev,
					      client->adapter,
					      subdev->address);
	if (IS_ERR(subclient))
		return dev_err_probe(&client->dev, PTR_ERR(subclient),
				     "failed to claim I2C address %#x\n",
				     subdev->address);

	regmap = devm_regmap_init_i2c(subclient, subdev->config);
	if (IS_ERR(regmap))
		return dev_err_probe(&subclient->dev, PTR_ERR(regmap),
				     "failed to initialize %s regmap\n",
				     subdev->config->name);

	switch (subdev->id) {
	case MAX77775_I2C_SUBDEV_USBC:
		max77775->regmap_usbc = regmap;
		break;
	case MAX77775_I2C_SUBDEV_CHARGER:
		max77775->regmap_charger = regmap;
		break;
	case MAX77775_I2C_SUBDEV_FUEL_GAUGE:
		max77775->regmap_fuel_gauge = regmap;
		break;
	}

	return 0;
}

static int max77775_probe(struct i2c_client *client)
{
	struct max77775 *max77775;
	unsigned int value;
	int ret;

	if (client->addr != MAX77775_I2C_ADDR_TOP)
		return dev_err_probe(&client->dev, -ENODEV,
				     "unsupported top-level I2C address %#x\n",
				     client->addr);

	max77775 = devm_kzalloc(&client->dev, sizeof(*max77775), GFP_KERNEL);
	if (!max77775)
		return -ENOMEM;

	i2c_set_clientdata(client, max77775);
	mutex_init(&max77775->mailbox_lock);

	max77775->regmap_top =
		devm_regmap_init_i2c(client, &max77775_regmap_config_top);
	if (IS_ERR(max77775->regmap_top))
		return dev_err_probe(&client->dev, PTR_ERR(max77775->regmap_top),
				     "failed to initialize top regmap\n");

	ret = regmap_read(max77775->regmap_top, MAX77775_PMIC_REG_ID, &value);
	if (ret)
		return dev_err_probe(&client->dev, ret,
				     "failed to read device ID\n");

	if (value != MAX77775_DEVICE_ID)
		return dev_err_probe(&client->dev, -ENODEV,
				     "unsupported device ID %#x\n", value);

	ret = regmap_read(max77775->regmap_top, MAX77775_PMIC_REG_REVISION,
			  &value);
	if (ret)
		return dev_err_probe(&client->dev, ret,
				     "failed to read hardware revision\n");

	max77775->revision = value & MAX77775_PMIC_REVISION_MASK;
	if (max77775->revision != MAX77775_SUPPORTED_REVISION)
		return dev_err_probe(&client->dev, -ENODEV,
				     "unsupported hardware revision %#x\n",
				     max77775->revision);

	for (int i = 0; i < ARRAY_SIZE(max77775_i2c_subdevs); i++) {
		ret = max77775_create_i2c_subdev(client, max77775,
						 &max77775_i2c_subdevs[i]);
		if (ret)
			return ret;
	}

	ret = regmap_read(max77775->regmap_usbc,
			  MAX77775_USBC_REG_PRODUCT_ID, &value);
	if (ret)
		return dev_err_probe(&client->dev, ret,
				     "failed to read firmware product ID\n");

	max77775->firmware_product_id = value;
	if (max77775->firmware_product_id != MAX77775_SUPPORTED_PRODUCT_ID)
		return dev_err_probe(&client->dev, -ENODEV,
				     "unsupported firmware product ID %#x\n",
				     max77775->firmware_product_id);

	dev_info(&client->dev, "MAX77775 pass%u firmware product %u\n",
		 max77775->revision, max77775->firmware_product_id);

	return devm_mfd_add_devices(&client->dev, PLATFORM_DEVID_AUTO,
				    max77775_cells, ARRAY_SIZE(max77775_cells),
				    NULL, 0, NULL);
}

static const struct i2c_device_id max77775_i2c_id[] = {
	{ "max77775" },
	{ }
};
MODULE_DEVICE_TABLE(i2c, max77775_i2c_id);

static const struct of_device_id max77775_of_match[] = {
	{ .compatible = "maxim,max77775" },
	{ }
};
MODULE_DEVICE_TABLE(of, max77775_of_match);

static struct i2c_driver max77775_driver = {
	.driver = {
		.name = "max77775",
		.of_match_table = max77775_of_match,
	},
	.probe = max77775_probe,
	.id_table = max77775_i2c_id,
};
module_i2c_driver(max77775_driver);

MODULE_AUTHOR("Eltun Mamedov");
MODULE_DESCRIPTION("Maxim MAX77775 core driver");
MODULE_LICENSE("GPL");
