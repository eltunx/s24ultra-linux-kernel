/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Maxim MAX77775 core definitions
 *
 * Copyright 2026 Eltun Mamedov
 */

#ifndef __LINUX_MFD_MAX77775_H
#define __LINUX_MFD_MAX77775_H

#include <linux/bits.h>
#include <linux/mutex.h>
#include <linux/types.h>

#define MAX77775_I2C_ADDR_USBC			0x25
#define MAX77775_I2C_ADDR_FUEL_GAUGE		0x36
#define MAX77775_I2C_ADDR_TOP			0x66
#define MAX77775_I2C_ADDR_CHARGER		0x69

#define MAX77775_PMIC_REG_ID			0x00
#define MAX77775_PMIC_REG_REVISION		0x01
#define MAX77775_PMIC_REG_MAINCTRL1		0x02
#define MAX77775_PMIC_REG_INTSRC			0x22
#define MAX77775_PMIC_REG_INTSRC_MASK		0x23
#define MAX77775_PMIC_REG_SYSTEM_INT		0x24
#define MAX77775_PMIC_REG_SYSTEM_INT_MASK	0x26
#define MAX77775_PMIC_REG_SW_RESET		0x50

#define MAX77775_PMIC_REVISION_MASK		GENMASK(2, 0)

#define MAX77775_USBC_REG_FW_REVISION		0x01
#define MAX77775_USBC_REG_PRODUCT_ID		0x10
#define MAX77775_USBC_REG_FW_REVISION_MINOR	0x0b
#define MAX77775_USBC_REG_AP_DATAOUT0		0x21
#define MAX77775_USBC_REG_AP_DATAOUT32		0x41
#define MAX77775_USBC_REG_AP_DATAIN0		0x51
#define MAX77775_USBC_REG_AP_DATAIN32		0x71
#define MAX77775_USBC_REG_SW_RESET		0x80

#define MAX77775_USBC_OPCODE_CTRL1_WRITE	0x06
#define MAX77775_USBC_CTRL1_COM_USB		0x09

struct regmap;

/**
 * struct max77775 - MAX77775 core state
 * @regmap_top: top-level PMIC register map
 * @regmap_usbc: firmware-managed USB-C controller register map
 * @regmap_charger: charger register map
 * @regmap_fuel_gauge: fuel-gauge byte register map
 * @mailbox_lock: serializes USB-C firmware mailbox transactions
 * @revision: detected PMIC hardware revision
 * @firmware_product_id: detected USB-C firmware product identifier
 *
 * Register writes are limited to the USB-C AP mailbox data-out window.
 * Firmware update, interrupts and general USB Type-C policy are out of scope.
 */
struct max77775 {
	struct regmap *regmap_top;
	struct regmap *regmap_usbc;
	struct regmap *regmap_charger;
	struct regmap *regmap_fuel_gauge;
	struct mutex mailbox_lock; /* Serializes USB-C mailbox transactions. */
	u8 revision;
	u8 firmware_product_id;
};

#endif /* __LINUX_MFD_MAX77775_H */
