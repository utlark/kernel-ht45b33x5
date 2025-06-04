// SPDX-License-Identifier: GPL-2.0-only
/*
 * CAN bus driver for Holtek HT45B33x5 CAN Controller with SPI/I2C Interfaces
 *
 * Copyright (C) 2025 Yuriy Zubkov <utlark@ya.ru>
 */

#include <linux/i2c.h>
#include <linux/module.h>
#include <linux/regmap.h>

#include "ht45b33x5.h"

static int ht45b33x5_i2c_read(void *context, const void *reg_buf,
			      size_t reg_size, void *val_buf, size_t val_size)
{
	struct i2c_client *i2c = context;
	const u8 *reg = reg_buf;
	u8 *val = val_buf;
	int ret;

	u8 control = (0b101 << 5) | (val_size & 0x1F);
	u8 address = *reg;
	u8 control_checksum = control ^ address;
	u8 tx_buf[3] = { control, address, control_checksum };
	u8 rx_buf[1 + 31 + 1];

	struct i2c_msg msgs[2] = {
		{
			.addr = i2c->addr,
			.flags = 0, // Запись
			.len = 3,
			.buf = tx_buf,
		},
		{
			.addr = i2c->addr,
			.flags = I2C_M_RD,
			.len = 1 + val_size + 1,
			.buf = rx_buf,
		},
	};

	ret = i2c_transfer(i2c->adapter, msgs, 2);
	if (ret < 0)
		return ret;

	// Проверка статуса
	if (rx_buf[0] == 0xFD)
		return -EIO;
	if (rx_buf[0] == 0xFE)
		return -EBUSY;

	// Проверка суммы данных
	u8 calc_checksum = 0;
	for (size_t i = 0; i < val_size; i++)
		calc_checksum ^= rx_buf[1 + i];
	if (calc_checksum != rx_buf[1 + val_size])
		return -EIO;

	memcpy(val, rx_buf + 1, val_size);
	return 0;
}

static int ht45b33x5_i2c_write(void *context, const void *data, size_t count)
{
	struct i2c_client *i2c = context;
	const u8 *buf = data;
	u8 tx_buf[3 + 31 + 1];
	int ret;

	u8 control = buf[0];
	u8 address = buf[1];
	size_t val_size = count - 2;
	u8 control_checksum = control ^ address;
	u8 data_checksum = 0;
	for (size_t i = 0; i < val_size; i++)
		data_checksum ^= buf[2 + i];

	tx_buf[0] = control;
	tx_buf[1] = address;
	tx_buf[2] = control_checksum;
	memcpy(tx_buf + 3, buf + 2, val_size);
	tx_buf[3 + val_size] = data_checksum;

	struct i2c_msg msg = {
		.addr = i2c->addr,
		.flags = 0,
		.len = 3 + val_size + 1,
		.buf = tx_buf,
	};

	ret = i2c_transfer(i2c->adapter, &msg, 1);
	return ret < 0 ? ret : 0;
}

static const struct regmap_bus ht45b33x5_i2c_regmap_bus = {
	.read = ht45b33x5_i2c_read,
	.write = ht45b33x5_i2c_write,
	.reg_format_endian_default = REGMAP_ENDIAN_BIG,
	.val_format_endian_default = REGMAP_ENDIAN_BIG,
};

static const struct regmap_config ht45b33x5_regmap_config = {
	.reg_bits = 8,
	.val_bits = 8,
};

static int ht45b33x5_probe(struct i2c_client *i2c)
{
	struct regmap *map;

	map = devm_regmap_init(&i2c->dev, &ht45b33x5_i2c_regmap_bus, i2c,
			       &ht45b33x5_regmap_config);
	if (IS_ERR(map)) {
		dev_err(&i2c->dev, "Failed to initialize regmap: %ld\n",
			PTR_ERR(map));
		return PTR_ERR(map);
	}

	return ht45b33x5_core_probe(map, i2c->name);
}

static void ht45b33x5_remove(struct i2c_client *i2c)
{
	ht45b33x5_core_remove(&i2c->dev);
}

static const struct i2c_device_id ht45b33x5_id[] = {
	{
		.name = "ht45b33x5",
	},
	{},
};
MODULE_DEVICE_TABLE(i2c, ht45b33x5_id);

static struct i2c_driver ht45b33x5_driver = {
	.driver = {
		.name = "ht45b33x5",
		.of_match_table = ht45b33x5_of_match,
		.pm = pm_sleep_ptr(&ht45b33x5_pm_ops),
	},
	.probe = ht45b33x5_probe,
	.remove = ht45b33x5_remove,
	.id_table = ht45b33x5_id,
};
module_i2c_driver(ht45b33x5_driver);

MODULE_AUTHOR("Yuriy Zubkov <utlark@ya.ru>");
MODULE_DESCRIPTION("Holtek HT45B33x5 CAN Controller over I2C");
MODULE_LICENSE("GPL v2");
