// SPDX-License-Identifier: GPL-2.0-only
/*
 * CAN bus driver for Holtek HT45B33x5 CAN Controller with SPI/I2C Interfaces
 *
 * Copyright (C) 2025 Yuriy Zubkov <utlark@ya.ru>
 */

#include "linux/stddef.h"
#include <linux/module.h>
#include <linux/of.h>
#include <linux/regmap.h>
#include <linux/spi/spi.h>

#include "ht45b33x5.h"

#define MAX_DATA_LEN 31

static int ht45b33x5_spi_read(void *context, const void *reg_buf,
			      size_t reg_size, void *val_buf, size_t val_size)
{
	struct spi_device *spi = context;
	const u8 *buf = reg_buf;
	const u8 reg = buf[0];
	u8 *value = val_buf;
	int ret;

	if (val_size < 1 || val_size > MAX_DATA_LEN)
		return -EINVAL;

	if (reg == INSTRUCTION_READ_STATUS) {
		u8 tx_buf[2] = { ((reg << 4) & 0xF0), 0x00 };
		u8 rx_buf[2] = { 0x00, 0x00 };

		struct spi_transfer tr = {
			.tx_buf = tx_buf,
			.rx_buf = rx_buf,
			.len = 2,
		};

		ret = spi_sync_transfer(spi, &tr, 1);
		if (ret < 0)
			return ret;

		memcpy(value, rx_buf, 1);
	} else {
		// control + address + checksum + status + data + checksum
		u8 tx_buf[3 + 1 + MAX_DATA_LEN + 1];
		u8 rx_buf[sizeof(tx_buf)];
		u8 crc = 0;

		tx_buf[0] = INSTRUCTION_READ_DATA | (val_size & 0x1F);
		tx_buf[1] = reg;
		tx_buf[2] = tx_buf[0] ^ tx_buf[1];
		memset(tx_buf + 3, 0, 1 + val_size + 1);

		struct spi_transfer tr = {
			.tx_buf = tx_buf,
			.rx_buf = rx_buf,
			.len = 3 + 1 + val_size + 1,
		};

		ret = spi_sync_transfer(spi, &tr, 1);
		if (ret < 0)
			return ret;

		if (rx_buf[3] != tx_buf[1] || rx_buf[3] == 0xFD)
			return -EIO;
		if (rx_buf[3] == 0xFE)
			return -EBUSY;

		for (size_t i = 0; i < val_size; i++)
			crc ^= rx_buf[4 + i];

		if (crc != rx_buf[4 + val_size])
			return -EIO;

		memcpy(value, rx_buf + 4, val_size);
	}

	return 0;
}

static int ht45b33x5_spi_write(void *context, const void *data, size_t count)
{
	struct spi_device *spi = context;
	const u8 *data_buf = data;
	const u8 reg = data_buf[0];
	size_t data_len = count - 1;
	u8 crc = 0;
	int ret;

	if (data_len < 1 || data_len > MAX_DATA_LEN)
		return -EINVAL;

	if (reg == INSTRUCTION_WAKE_UP || reg == INSTRUCTION_RESET) {
		u8 tx_buf[1] = { ((reg << 4) & 0xF0) };

		struct spi_transfer tr = {
			.tx_buf = tx_buf,
			.len = 1,
		};

		ret = spi_sync_transfer(spi, &tr, 1);
	} else {
		// control + address + checksum + data + checksum
		u8 tx_buf[3 + MAX_DATA_LEN + 1];

		tx_buf[0] = INSTRUCTION_WRITE_DATA | (data_len & 0x1F);
		tx_buf[1] = reg;
		tx_buf[2] = tx_buf[0] ^ tx_buf[1];

		for (size_t i = 0; i < data_len; i++)
			crc ^= data_buf[1 + i];

		memcpy(tx_buf + 3, data_buf + 1, data_len);
		tx_buf[3 + data_len] = crc;

		struct spi_transfer tr = {
			.tx_buf = tx_buf,
			.len = 3 + data_len + 1,
		};

		ret = spi_sync_transfer(spi, &tr, 1);
	}

	return ret < 0 ? ret : 0;
}

static const struct regmap_bus ht45b33x5_spi_regmap_bus = {
	.read = ht45b33x5_spi_read,
	.write = ht45b33x5_spi_write,
	.reg_format_endian_default = REGMAP_ENDIAN_BIG,
	.val_format_endian_default = REGMAP_ENDIAN_BIG,
};

static const struct regmap_config ht45b33x5_regmap_config = {
	.reg_bits = 8,
	.val_bits = 8,
	.zero_flag_mask = true,
};

static int ht45b33x5_probe(struct spi_device *spi)
{
	struct regmap *map;

	map = devm_regmap_init(&spi->dev, &ht45b33x5_spi_regmap_bus, spi,
			       &ht45b33x5_regmap_config);
	if (IS_ERR(map)) {
		dev_err(&spi->dev, "Failed to initialize regmap: %ld\n",
			PTR_ERR(map));
		return PTR_ERR(map);
	}

	return ht45b33x5_core_probe(map, spi_get_device_id(spi)->name);
}

static void ht45b33x5_remove(struct spi_device *spi)
{
	ht45b33x5_core_remove(&spi->dev);
}

static const struct spi_device_id ht45b33x5_id[] = {
	{
		.name = "ht45b3305",
		.driver_data = (kernel_ulong_t)CAN_HT45B3305,
	},
	{
		.name = "ht45b3315",
		.driver_data = (kernel_ulong_t)CAN_HT45B3315,
	},
	{},
};
MODULE_DEVICE_TABLE(spi, ht45b33x5_id);

static struct spi_driver ht45b33x5_driver = {
	.driver = {
		.name = DEVICE_NAME,
		.of_match_table = ht45b33x5_of_match,
		.pm = pm_sleep_ptr(&ht45b33x5_pm_ops),
	},
	.id_table = ht45b33x5_id,
	.probe = ht45b33x5_probe,
	.remove = ht45b33x5_remove,
};
module_spi_driver(ht45b33x5_driver);

MODULE_AUTHOR("Yuriy Zubkov <utlark@ya.ru>");
MODULE_DESCRIPTION("Holtek HT45B33x5 CAN Controller over SPI");
MODULE_LICENSE("GPL v2");
