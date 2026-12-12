// SPDX-License-Identifier: GPL-2.0-only
/* One-shot e3q MAX77775 USB-C COM_USB route request. */

#include <linux/array_size.h>
#include <linux/device.h>
#include <linux/err.h>
#include <linux/mfd/max77775.h>
#include <linux/module.h>
#include <linux/platform_device.h>
#include <linux/regmap.h>

static int max77775_usbc_route_probe(struct platform_device *pdev)
{
	struct max77775 *max77775;
	static const u8 frame[] = {
		MAX77775_USBC_OPCODE_CTRL1_WRITE,
		0x00,
		MAX77775_USBC_CTRL1_COM_USB,
	};
	int ret;

	if (!pdev->dev.parent)
		return dev_err_probe(&pdev->dev, -ENODEV,
				     "MAX77775 parent device is unavailable\n");

	max77775 = dev_get_drvdata(pdev->dev.parent);
	if (!max77775 || !max77775->regmap_usbc)
		return dev_err_probe(&pdev->dev, -ENODEV,
				     "MAX77775 USB-C regmap is unavailable\n");

	mutex_lock(&max77775->mailbox_lock);
	ret = regmap_bulk_write(max77775->regmap_usbc,
				MAX77775_USBC_REG_AP_DATAOUT0,
				frame, ARRAY_SIZE(frame));
	if (!ret)
		ret = regmap_write(max77775->regmap_usbc,
				   MAX77775_USBC_REG_AP_DATAOUT32, 0);
	mutex_unlock(&max77775->mailbox_lock);

	if (ret)
		return dev_err_probe(&pdev->dev, ret,
				     "failed to request COM_USB route\n");

	return 0;
}

static struct platform_driver max77775_usbc_route_driver = {
	.probe = max77775_usbc_route_probe,
	.driver = {
		.name = "max77775-usbc",
	},
};
module_platform_driver(max77775_usbc_route_driver);

MODULE_DESCRIPTION("MAX77775 e3q COM_USB route request");
MODULE_LICENSE("GPL");
