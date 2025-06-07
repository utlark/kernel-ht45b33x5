// SPDX-License-Identifier: GPL-2.0-only
/*
 * CAN bus driver for Holtek HT45B33x5 CAN Controller with SPI/I2C Interfaces
 *
 * Copyright (C) 2025 Yuriy Zubkov <utlark@ya.ru>
 */

#include <linux/i2c.h>
#include <linux/regmap.h>

#include "ht45b33x5.h"

#define MAX_DATA_LEN 31

static int ht45b33x5_i2c_read(void *context, const void *reg_buf,
			      size_t reg_size, void *val_buf, size_t val_size)
{
	struct i2c_client *i2c = context;
	const u8 *buf = reg_buf;
	const u8 reg = buf[0];
	u8 *value = val_buf;
	int ret;

	if (val_size < 1 || val_size > MAX_DATA_LEN)
		return -EINVAL;

	if (reg == INSTRUCTION_READ_STATUS) {
		u8 tx_buf[1] = { ((reg << 4) & 0xF0) };
		u8 rx_buf[1] = { 0x00 };

		struct i2c_msg msgs[2] = {
			{
				.addr = i2c->addr,
				.flags = 0,
				.len = 1,
				.buf = tx_buf,
			},
			{
				.addr = i2c->addr,
				.flags = I2C_M_RD,
				.len = 1,
				.buf = rx_buf,
			},
		};

		ret = i2c_transfer(i2c->adapter, msgs, 2);
		if (ret < 0)
			return ret;

		memcpy(value, rx_buf, 1);
	} else {
		// control + address + checksum + status + data + checksum
		u8 tx_buf[3];
		u8 rx_buf[1 + MAX_DATA_LEN + 1];
		u8 crc = 0;

		tx_buf[0] = INSTRUCTION_READ_DATA | (val_size & 0x1F);
		tx_buf[1] = reg;
		tx_buf[2] = tx_buf[0] ^ tx_buf[1];

		struct i2c_msg msgs[2] = {
			{
				.addr = i2c->addr,
				.flags = 0,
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

		if (rx_buf[0] != tx_buf[1] || rx_buf[0] == 0xFD)
			return -EIO;
		if (rx_buf[0] == 0xFE)
			return -EBUSY;

		for (u8 i = 0; i < val_size; i++)
			crc ^= rx_buf[1 + i];

		if (crc != rx_buf[1 + val_size])
			return -EIO;

		memcpy(value, rx_buf + 1, val_size);
	}

	return 0;
}

static int ht45b33x5_i2c_write(void *context, const void *data, size_t count)
{
	struct i2c_client *i2c = context;
	const u8 *data_buf = data;
	const u8 reg = data_buf[0];
	size_t data_len = count - 1;
	u8 crc = 0;
	int ret;

	if (data_len < 1 || data_len > MAX_DATA_LEN)
		return -EINVAL;

	if (reg == INSTRUCTION_WAKE_UP || reg == INSTRUCTION_RESET) {
		u8 tx_buf[1] = { ((reg << 4) & 0xF0) };

		struct i2c_msg msg = {
			.addr = i2c->addr,
			.flags = 0,
			.buf = tx_buf,
			.len = 1,
		};

		ret = i2c_transfer(i2c->adapter, &msg, 1);
	} else {
		// control + address + checksum + data + checksum
		u8 tx_buf[3 + MAX_DATA_LEN + 1];

		tx_buf[0] = INSTRUCTION_WRITE_DATA | (data_len & 0x1F);
		tx_buf[1] = reg;
		tx_buf[2] = tx_buf[0] ^ tx_buf[1];

		for (u8 i = 0; i < data_len; i++)
			crc ^= data_buf[1 + i];

		memcpy(tx_buf + 3, data_buf + 1, data_len);
		tx_buf[3 + data_len] = crc;

		struct i2c_msg msg = {
			.addr = i2c->addr,
			.flags = 0,
			.buf = tx_buf,
			.len = 3 + data_len + 1,
		};

		ret = i2c_transfer(i2c->adapter, &msg, 1);
	}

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
	.zero_flag_mask = true,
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
