// SPDX-License-Identifier: GPL-2.0
/*
 * Texas Instruments TUSB2E11 eUSB2 to USB 2.0 repeater driver
 */

#include <linux/delay.h>
#include <linux/gpio/consumer.h>
#include <linux/i2c.h>
#include <linux/module.h>
#include <linux/phy/phy.h>
#include <linux/property.h>
#include <linux/regmap.h>
#include <linux/regulator/consumer.h>

#define TUSB2E11_U_TX_ADJUST_PORT1		0x70
#define TUSB2E11_U_HS_TX_PRE_EMPHASIS_P1	0x71
#define TUSB2E11_U_DISCONNECT_SQUELCH_PORT1	0x73
#define TUSB2E11_E_RX_ADJUST_PORT1		0x79
#define TUSB2E11_REV_ID				0xb0

#define TUSB2E11_REV_A0				0x01
#define TUSB2E11_REV_B0				0x02
#define TUSB2E11_REV_B1				0x03

#define TUSB2E11_READY_US			3000

struct tusb2e11_tuning {
	const char *property;
	unsigned int reg;
};

static const struct tusb2e11_tuning tusb2e11_tuning[] = {
	{
		.property = "ti,usb2-tx-adjust",
		.reg = TUSB2E11_U_TX_ADJUST_PORT1,
	}, {
		.property = "ti,usb2-tx-pre-emphasis",
		.reg = TUSB2E11_U_HS_TX_PRE_EMPHASIS_P1,
	}, {
		.property = "ti,usb2-disconnect-squelch",
		.reg = TUSB2E11_U_DISCONNECT_SQUELCH_PORT1,
	}, {
		.property = "ti,eusb2-rx-adjust",
		.reg = TUSB2E11_E_RX_ADJUST_PORT1,
	},
};

static const char * const tusb2e11_supply_names[] = {
	"vdd18",
	"vdd33",
};

struct tusb2e11 {
	struct device *dev;
	struct regmap *regmap;
	struct gpio_desc *reset_gpio;
	struct regulator_bulk_data supplies[ARRAY_SIZE(tusb2e11_supply_names)];
};

static const struct regmap_config tusb2e11_regmap_config = {
	.reg_bits = 8,
	.val_bits = 8,
	.max_register = 0xff,
};

static int tusb2e11_apply_tuning(struct tusb2e11 *tusb)
{
	int ret;
	int i;
	u8 val;

	for (i = 0; i < ARRAY_SIZE(tusb2e11_tuning); i++) {
		if (!device_property_present(tusb->dev, tusb2e11_tuning[i].property))
			continue;

		ret = device_property_read_u8(tusb->dev,
					      tusb2e11_tuning[i].property, &val);
		if (ret)
			return ret;

		ret = regmap_write(tusb->regmap, tusb2e11_tuning[i].reg, val);
		if (ret)
			return ret;
	}

	return 0;
}

static int tusb2e11_init(struct phy *phy)
{
	struct tusb2e11 *tusb = phy_get_drvdata(phy);
	unsigned int revision;
	int ret;

	ret = regulator_bulk_enable(ARRAY_SIZE(tusb->supplies), tusb->supplies);
	if (ret)
		return ret;

	usleep_range(TUSB2E11_READY_US, TUSB2E11_READY_US + 500);

	ret = regmap_read(tusb->regmap, TUSB2E11_REV_ID, &revision);
	if (ret)
		goto disable_supplies;

	if (revision < TUSB2E11_REV_A0 || revision > TUSB2E11_REV_B1)
		dev_warn(tusb->dev, "unknown revision 0x%02x\n", revision);
	else
		dev_info(tusb->dev, "revision 0x%02x\n", revision);

	ret = tusb2e11_apply_tuning(tusb);
	if (!ret)
		return 0;

disable_supplies:
	/* Leave the TUSB reset level unchanged on init failure. */
	regulator_bulk_disable(ARRAY_SIZE(tusb->supplies), tusb->supplies);

	return ret;
}

static int tusb2e11_exit(struct phy *phy)
{
	struct tusb2e11 *tusb = phy_get_drvdata(phy);

	/* Preserve the firmware-selected reset level during PHY exit. */

	return regulator_bulk_disable(ARRAY_SIZE(tusb->supplies),
				      tusb->supplies);
}

static int tusb2e11_set_mode(struct phy *phy, enum phy_mode mode, int submode)
{
	switch (mode) {
	case PHY_MODE_USB_HOST:
	case PHY_MODE_USB_DEVICE:
		return 0;
	default:
		return -EINVAL;
	}
}

static const struct phy_ops tusb2e11_phy_ops = {
	.init = tusb2e11_init,
	.exit = tusb2e11_exit,
	.set_mode = tusb2e11_set_mode,
	.owner = THIS_MODULE,
};

static int tusb2e11_probe(struct i2c_client *client)
{
	struct device *dev = &client->dev;
	struct phy_provider *provider;
	struct tusb2e11 *tusb;
	struct phy *phy;
	int ret;
	int i;

	tusb = devm_kzalloc(dev, sizeof(*tusb), GFP_KERNEL);
	if (!tusb)
		return -ENOMEM;

	tusb->dev = dev;
	tusb->regmap = devm_regmap_init_i2c(client, &tusb2e11_regmap_config);
	if (IS_ERR(tusb->regmap))
		return dev_err_probe(dev, PTR_ERR(tusb->regmap),
				     "failed to initialize regmap\n");

	for (i = 0; i < ARRAY_SIZE(tusb->supplies); i++)
		tusb->supplies[i].supply = tusb2e11_supply_names[i];

	ret = devm_regulator_bulk_get(dev, ARRAY_SIZE(tusb->supplies),
				      tusb->supplies);
	if (ret)
		return dev_err_probe(dev, ret, "failed to get supplies\n");

	/* Acquisition must not change GPIO direction or value. */
	tusb->reset_gpio = devm_gpiod_get_optional(dev, "reset", GPIOD_ASIS);
	if (IS_ERR(tusb->reset_gpio))
		return dev_err_probe(dev, PTR_ERR(tusb->reset_gpio),
				     "failed to get reset GPIO\n");

	phy = devm_phy_create(dev, dev->of_node, &tusb2e11_phy_ops);
	if (IS_ERR(phy))
		return PTR_ERR(phy);

	phy_set_drvdata(phy, tusb);

	provider = devm_of_phy_provider_register(dev, of_phy_simple_xlate);

	return PTR_ERR_OR_ZERO(provider);
}

static const struct of_device_id tusb2e11_of_match[] = {
	{ .compatible = "ti,tusb2e11" },
	{ }
};
MODULE_DEVICE_TABLE(of, tusb2e11_of_match);

static struct i2c_driver tusb2e11_driver = {
	.driver = {
		.name = "tusb2e11",
		.of_match_table = tusb2e11_of_match,
	},
	.probe = tusb2e11_probe,
};
module_i2c_driver(tusb2e11_driver);

MODULE_DESCRIPTION("TI TUSB2E11 eUSB2 repeater driver");
MODULE_LICENSE("GPL");
