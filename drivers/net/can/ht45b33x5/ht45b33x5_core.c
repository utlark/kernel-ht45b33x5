//SPDX-License-Identifier: GPL-2.0-only
/*
 * CAN bus driver for Holtek HT45B33x5 CAN Controller with SPI/I2C Interfaces
 *
 * Copyright (C) 2025 Yuriy Zubkov <utlark@ya.ru>
 *
 * Based on CAN bus driver for Holt HI3110 CAN Controller (hi311x)
 *
 * Copyright(C) Timesys Corporation 2016
 *
 * Based on CAN bus driver for Microchip 251x/25625 CAN Controller (mcp251x)
 *
 * Copyright 2009 Christian Pellegrin EVOL S.r.l.
 *
 * Copyright 2007 Raymarine UK, Ltd. All Rights Reserved.
 * Written under contract by:
 *   Chris Elston, Katalix Systems, Ltd.
 *
 * Based on Microchip MCP251x CAN controller driver written by
 * David Vrabel, Copyright 2006 Arcom Control Systems Ltd.
 *
 * Based on CAN bus driver for the CCAN controller written by
 * - Sascha Hauer, Marc Kleine-Budde, Pengutronix
 * - Simon Kallweit, intefo AG
 * Copyright 2007
 */

#include <linux/bitfield.h>
#include <linux/can/core.h>
#include <linux/can/dev.h>
#include <linux/clk.h>
#include <linux/completion.h>
#include <linux/delay.h>
#include <linux/device.h>
#include <linux/ethtool.h>
#include <linux/freezer.h>
#include <linux/gpio.h>
#include <linux/gpio/driver.h>
#include <linux/interrupt.h>
#include <linux/io.h>
#include <linux/iopoll.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/netdevice.h>
#include <linux/platform_device.h>
#include <linux/property.h>
#include <linux/regulator/consumer.h>
#include <linux/slab.h>
#include <linux/spi/spi.h>
#include <linux/uaccess.h>

#include <linux/bits.h>
#include <linux/regmap.h>
#include <linux/of_irq.h>

#include "ht45b33x5.h"

static const struct can_bittiming_const ht45b33x5_bittiming_const = {
	.name = DEVICE_NAME,
	.tseg1_min = 2,
	.tseg1_max = 16,
	.tseg2_min = 1,
	.tseg2_max = 8,
	.sjw_max = 4,
	.brp_min = 1,
	.brp_max = 64,
	.brp_inc = 1,
};

struct ht45b33x5_priv {
	struct can_priv can;
	struct net_device *net;
	enum ht45b33x5_model model;

	struct regmap *map;
	struct device *dev;
	int irq;

	struct mutex lock;

	struct sk_buff *tx_skb;

	struct workqueue_struct *wq;
	struct work_struct tx_work;
	struct work_struct restart_work;

	int force_quit;
	int after_suspend;
#define AFTER_SUSPEND_UP 1
#define AFTER_SUSPEND_DOWN 2
#define AFTER_SUSPEND_POWER 4
#define AFTER_SUSPEND_RESTART 8
	int restart_tx;
	bool tx_busy;

	struct regulator *power;
	struct regulator *transceiver;
	struct clk *clk;
};

static void ht45b33x5_clean(struct net_device *net)
{
	struct ht45b33x5_priv *priv = netdev_priv(net);

	if (priv->tx_skb || priv->tx_busy)
		net->stats.tx_errors++;
	dev_kfree_skb(priv->tx_skb);
	if (priv->tx_busy)
		can_free_echo_skb(priv->net, 0, NULL);
	priv->tx_skb = NULL;
	priv->tx_busy = false;
}

static void ht45b33x5_hw_tx(struct device *dev, const struct can_frame *frame)
{
	struct ht45b33x5_priv *priv = dev_get_drvdata(dev);
	u32 id = frame->can_id;
	u8 buf[14] = { 0 };

	if (id & CAN_EFF_FLAG) {
		id &= CAN_EFF_MASK;

		buf[0] = id & 0xFF;
		buf[1] = id >> 8;
		buf[2] = id >> 16;
		buf[3] = (id >> 24) | IF1ARB2H_XTD1;
	} else {
		id &= CAN_SFF_MASK;

		buf[2] = id << 2;
		buf[3] = (id >> 6);
	}

	buf[3] |= IF1ARB2H_DIR1 | IF1ARB2H_MSG1VA;
	buf[4] = (frame->len & 0xF) | IF1MCTRL_EOB1;
	buf[5] = IF1MCTRH_TX1IEN | IF1MCTRH_T1REQ;

	memcpy(&buf[6], frame->data, frame->len);

	regmap_raw_write(priv->map, IF1ARB1L, buf, sizeof(buf));

	regmap_write(priv->map, IF1CMSKL,
		     IF1CMSKL_TD1DIR | IF1CMSKL_ARB1 | IF1CMSKL_CTRL1 |
			     IF1CMSKL_DATA1A | IF1CMSKL_DATA1B);

	regmap_write(priv->map, IF1CREQL, 0x01);
}

//static void ht45b33x5_hw_tx2(struct device *dev, const struct can_frame *frame)
//{
//	struct ht45b33x5_priv *priv = dev_get_drvdata(dev);
//	u32 id = frame->can_id;
//
//	u8 arb_buf[4] = { 0 };
//	u8 data_buf[8] = { 0 };
//
//	if (id & CAN_EFF_FLAG) {
//		/* Extended ID (29-bit) */
//		id &= CAN_EFF_MASK;
//
//		arb_buf[0] = id & 0xFF;
//		arb_buf[1] = (id >> 8) & 0xFF;
//		arb_buf[2] = (id >> 16) & 0xFF;
//		arb_buf[3] = ((id >> 24) & 0x1F) | IF1ARB2H_XTD1;
//	} else {
//		/* Standard ID (11-bit) */
//		id &= CAN_SFF_MASK;
//
//		arb_buf[0] = 0x00;
//		arb_buf[1] = 0x00;
//		arb_buf[2] = (id << 2) & 0xFF;
//		arb_buf[3] = ((id >> 6) & 0x1F);
//	}
//	arb_buf[3] |= IF1ARB2H_DIR1;
//
//	regmap_raw_write(priv->map, IF1ARB1L, arb_buf, sizeof(arb_buf));
//
//	memcpy(data_buf, frame->data, frame->len);
//	regmap_raw_write(priv->map, IF1DTA1L, data_buf, sizeof(data_buf));
//
//	regmap_write(priv->map, IF1MCTRH, IF1MCTRH_TX1IEN | IF1MCTRH_T1REQ);
//	regmap_write(priv->map, IF1MCTRL, (frame->len & 0xF) | IF1MCTRL_EOB1);
//
//	regmap_write(priv->map, IF1ARB2H, arb_buf[3] | IF1ARB2H_MSG1VA);
//
//	regmap_write(priv->map, IF1CMSKL,
//		     IF1CMSKL_TD1DIR | IF1CMSKL_ARB1 | IF1CMSKL_CTRL1 |
//			     IF1CMSKL_DATA1A | IF1CMSKL_DATA1B);
//
//	regmap_write(priv->map, IF1CREQL, 0x01);
//}

static void ht45b33x5_hw_rx_frame(struct device *dev, struct can_frame *cf)
{
	struct ht45b33x5_priv *priv = dev_get_drvdata(dev);
	u8 raw[14];
	u32 arb;
	u8 dlc;

	regmap_bulk_read(priv->map, IF2ARB1L, raw, sizeof(raw));

	arb = raw[0] | (raw[1] << 8) | (raw[2] << 16) | (raw[3] << 24);

	if (raw[3] & IF2ARB2H_XTD2)
		cf->can_id = (arb & 0x1FFFFFFF) | CAN_EFF_FLAG;
	else
		cf->can_id = ((arb >> 18) & CAN_SFF_MASK);

	if (raw[3] & IF2ARB2H_DIR2)
		cf->can_id |= CAN_RTR_FLAG;

	dlc = raw[4] & 0x0F;
	cf->len = dlc > 8 ? 8 : dlc;

	if (!(cf->can_id & CAN_RTR_FLAG))
		memcpy(cf->data, &raw[6], cf->len);
}

static void ht45b33x5_hw_rx(struct device *dev, u8 obj)
{
	struct ht45b33x5_priv *priv = dev_get_drvdata(dev);
	struct sk_buff *skb;
	struct can_frame *cf;
	//u32 busy;

	regmap_write(priv->map, IF2CMSKL,
		     IF2CMSKL_MASK2 | IF2CMSKL_ARB2 | IF2CMSKL_CTRL2 |
			     IF2CMSKL_TQ2DTA | IF2CMSKL_DATA2A |
			     IF2CMSKL_DATA2B | IF2CMSKL_CINTPND2);

	regmap_write(priv->map, IF2CREQL, obj);

	//regmap_read_poll_timeout_atomic(priv->map, IF2CREQH, busy,
	//				!(busy & IF2CREQL_BUSY2), 1, 100);

	skb = alloc_can_skb(priv->net, &cf);
	if (!skb) {
		priv->net->stats.rx_dropped++;
		return;
	}

	ht45b33x5_hw_rx_frame(priv->dev, cf);

	if (!(cf->can_id & CAN_RTR_FLAG))
		priv->net->stats.rx_bytes += cf->len;

	priv->net->stats.rx_packets++;
	netif_rx(skb);
}

static void ht45b33x5_hw_sleep(struct device *dev)
{
	struct ht45b33x5_priv *priv = dev_get_drvdata(dev);

	/* Set CLKOUT/MISO Pin Ouptut High State for HALT Mode */
	regmap_update_bits(priv->map, SFIOSTC, SFIOSTC_MISOHST | SFIOSTC_CLKHST,
			   SFIOSTC_MISOHST | SFIOSTC_CLKHST);

	regmap_update_bits(priv->map, FOCFG, FOCFG_HXTEN, 0x00);
}

static int ht45b33x5_hw_wake(struct device *dev)
{
	struct ht45b33x5_priv *priv = dev_get_drvdata(dev);
	u32 value;

	regmap_write(priv->map, INSTRUCTION_WAKE_UP, 0x00);

	mdelay(OST_DELAY_MS);

	return regmap_read_poll_timeout(priv->map, CRHH, value,
					value == CAN_HXT_READY,
					OST_DELAY_MS * 1000, USEC_PER_SEC);
}

static netdev_tx_t ht45b33x5_hard_start_xmit(struct sk_buff *skb,
					     struct net_device *net)
{
	struct ht45b33x5_priv *priv = netdev_priv(net);

	if (priv->tx_skb || priv->tx_busy) {
		dev_err(priv->dev, "hard_xmit called while tx busy\n");
		return NETDEV_TX_BUSY;
	}

	if (can_dev_dropped_skb(net, skb))
		return NETDEV_TX_OK;

	netif_stop_queue(net);
	priv->tx_skb = skb;
	queue_work(priv->wq, &priv->tx_work);

	return NETDEV_TX_OK;
}

static int ht45b33x5_do_set_mode(struct net_device *net, enum can_mode mode)
{
	struct ht45b33x5_priv *priv = netdev_priv(net);

	switch (mode) {
	case CAN_MODE_START:
		ht45b33x5_clean(net);
		/* We have to delay work since SPI I/O may sleep */
		priv->can.state = CAN_STATE_ERROR_ACTIVE;
		priv->restart_tx = 1;
		if (priv->can.restart_ms == 0)
			priv->after_suspend = AFTER_SUSPEND_RESTART;
		queue_work(priv->wq, &priv->restart_work);
		break;
	default:
		return -EOPNOTSUPP;
	}

	return 0;
}

static int ht45b33x5_get_berr_counter(const struct net_device *net,
				      struct can_berr_counter *bec)
{
	struct ht45b33x5_priv *priv = netdev_priv(net);
	u32 txerr, rxerr = 0;

	mutex_lock(&priv->lock);
	regmap_read(priv->map, ERRCNTL, &txerr);
	regmap_read(priv->map, ERRCNTH, &rxerr);

	bec->txerr = txerr;
	bec->rxerr = rxerr & 0x7F;
	mutex_unlock(&priv->lock);

	return 0;
}

static int ht45b33x5_set_normal_mode(struct device *dev)
{
	struct ht45b33x5_priv *priv = dev_get_drvdata(dev);

	if (priv->can.ctrlmode & CAN_CTRLMODE_LOOPBACK) {
		regmap_update_bits(priv->map, CTRLRL, CTRLRL_TEST, CTRLRL_TEST);

		regmap_update_bits(priv->map, TESTRL, TESTRL_LBACK,
				   TESTRL_LBACK);
	} else if (priv->can.ctrlmode & CAN_CTRLMODE_LISTENONLY) {
		regmap_update_bits(priv->map, CTRLRL, CTRLRL_TEST, CTRLRL_TEST);

		regmap_update_bits(priv->map, TESTRL, TESTRL_LBACK,
				   TESTRL_SILENT);
	} else {
		regmap_write(priv->map, TESTRL, 0x00);

		regmap_update_bits(priv->map, CTRLRL, CTRLRL_TEST, 0x00);
	}

	priv->can.state = CAN_STATE_ERROR_ACTIVE;
	return 0;
}

static int ht45b33x5_do_set_bittiming(struct net_device *net)
{
	struct ht45b33x5_priv *priv = netdev_priv(net);
	struct can_bittiming *bt = &priv->can.bittiming;
	u32 btrl, btrh, brpe;

	regmap_write(priv->map, BTRL,
		     ((bt->sjw - 1) << BTRL_SJW_SHIFT) |
			     ((bt->brp - 1) << BTRL_BRP_SHIFT));

	regmap_write(priv->map, BTRH,
		     ((bt->phase_seg2 - 1) << BTRH_TSEG2_SHIFT) |
			     ((bt->prop_seg + bt->phase_seg1 - 1)
			      << BTRH_TSEG1_SHIFT));

	regmap_write(priv->map, BRPERL, (bt->brp - 1) >> 6);

	regmap_read(priv->map, BTRL, &btrl);
	regmap_read(priv->map, BTRH, &btrh);
	regmap_read(priv->map, BRPERL, &brpe);

	dev_dbg(priv->dev, "BT: 0x%02x 0x%02x 0x%02x\n", btrl, btrh, brpe);

	return 0;
}

static int ht45b33x5_set_unused_msg(struct net_device *net)
{
	struct ht45b33x5_priv *priv = netdev_priv(net);
	u32 reg;

	for (u8 n = 1; n <= MSGOBJ_NUMBER; n++) {
		regmap_update_bits(priv->map, IF1ARB2H, IF1ARB2H_MSG1VA, 0x00);

		regmap_write(priv->map, IF1CREQL, n);

		reg = 0;
		regmap_read_poll_timeout(priv->map, IF1CREQH, reg,
					 reg != IF1CREQH_BUSY1,
					 OST_DELAY_MS * 1000, USEC_PER_SEC);
	}
	return 0;
}

static int ht45b33x5_setup_rx_fifo(struct net_device *net)
{
	struct ht45b33x5_priv *priv = netdev_priv(net);
	u32 reg;

	regmap_write(priv->map, IF2MSK1L, 0x00);
	regmap_write(priv->map, IF2MSK1H, 0x00);
	regmap_write(priv->map, IF2MSK2L, 0x00);
	regmap_write(priv->map, IF2MSK2H, IF2MSK2H_MDIR2);

	regmap_write(priv->map, IF2ARB1L, 0x00);
	regmap_write(priv->map, IF2ARB1H, 0x00);
	regmap_write(priv->map, IF2ARB2L, 0x00);

	for (int n = 0; n < MSGOBJ_NUMBER - TX_ECHO_SKB_MAX; n++) {
		if (n == MSGOBJ_NUMBER - TX_ECHO_SKB_MAX - 1)
			regmap_write(priv->map, IF2MCTRL, IF2MCTRL_EOB2);
		else
			regmap_update_bits(priv->map, IF2MCTRL, IF2MCTRL_EOB2,
					   0x00);

		regmap_write(priv->map, IF2MCTRH,
			     IF2MCTRH_RX2IEN | IF2MCTRH_UMASK2);

		regmap_update_bits(priv->map, IF2ARB2H, IF2ARB2H_MSG2VA,
				   IF2ARB2H_MSG2VA);

		regmap_write(priv->map, IF2CMSKL,
			     IF2CMSKL_TD2DIR | IF2CMSKL_MASK2 | IF2CMSKL_ARB2 |
				     IF2CMSKL_CTRL2 | IF2CMSKL_CINTPND2);

		regmap_write(priv->map, IF2CREQL, n + 1 + TX_ECHO_SKB_MAX);

		reg = 0;
		regmap_read_poll_timeout(priv->map, IF2CREQH, reg,
					 !(reg & IF1CREQH_BUSY1),
					 OST_DELAY_MS * 1000, USEC_PER_SEC);
	}
	return 0;
}

static int ht45b33x5_setup(struct net_device *net)
{
	struct ht45b33x5_priv *priv = netdev_priv(net);

	/* CAN Core Enable */
	regmap_write(priv->map, CANCFG, CANCFG_D7 | CANCFG_CANEN);

	/* Enter Initial Mode. */
	regmap_update_bits(priv->map, CTRLRL, CTRLRL_CCE | CTRLRL_INIT,
			   CTRLRL_CCE | CTRLRL_INIT);

	ht45b33x5_do_set_bittiming(net);

	ht45b33x5_set_unused_msg(net);

	/* Exit Initial Mode. */
	regmap_update_bits(priv->map, CTRLRL, CTRLRL_CCE | CTRLRL_INIT, 0x00);

	/* Enable Error/Module Interrupts */
	regmap_update_bits(priv->map, CTRLRL,
			   CTRLRL_CANIE | CTRLRL_SIE | CTRLRL_EIE,
			   CTRLRL_CANIE | CTRLRL_SIE | CTRLRL_EIE);

	/* Set Active Low Interrupt Output Level */
	regmap_update_bits(priv->map, FOCFG,
			   FOCFG_CANIV | FOCFG_RM1FIV | FOCFG_RMXFIV, 0x00);

	/* Set CLKOUT/MISO Pin Ouptut High State for HALT Mode */
	regmap_update_bits(priv->map, SFIOSTC, SFIOSTC_MISOHST | SFIOSTC_CLKHST,
			   SFIOSTC_MISOHST | SFIOSTC_CLKHST);

	/* Setting RX Message MASK/ARB/CTRL/DATA Field via RX_IFn(IF2) access */
	ht45b33x5_setup_rx_fifo(net);

	return 0;
}

static int ht45b33x5_hw_reset(struct device *dev)
{
	struct ht45b33x5_priv *priv = dev_get_drvdata(dev);
	u32 value;

	/* Wait for oscillator startup timer after power up */
	mdelay(OST_DELAY_MS);

	regmap_write(priv->map, INSTRUCTION_RESET, 0x00);

	/* Wait for oscillator startup timer after reset */
	mdelay(OST_DELAY_MS);

	/* Wait for reset to finish */
	return regmap_read_poll_timeout(priv->map, CRHH, value,
					value == CAN_HXT_READY,
					OST_DELAY_MS * 1000, USEC_PER_SEC);
}

static int ht45b33x5_hw_probe(struct device *dev)
{
	ht45b33x5_hw_wake(dev);
	return ht45b33x5_hw_reset(dev);
}

static int ht45b33x5_power_enable(struct regulator *reg, int enable)
{
	if (IS_ERR_OR_NULL(reg))
		return 0;

	if (enable)
		return regulator_enable(reg);
	else
		return regulator_disable(reg);
}

static int ht45b33x5_stop(struct net_device *net)
{
	struct ht45b33x5_priv *priv = netdev_priv(net);

	close_candev(net);

	priv->force_quit = 1;
	free_irq(priv->irq, priv);
	destroy_workqueue(priv->wq);
	priv->wq = NULL;

	mutex_lock(&priv->lock);

	/* Disable Error/Module Interrupts */
	regmap_update_bits(priv->map, CTRLRL,
			   CTRLRL_CANIE | CTRLRL_SIE | CTRLRL_EIE, 0x00);

	/* CAN Core Disable */
	regmap_write(priv->map, CANCFG, CANCFG_D7);

	ht45b33x5_clean(net);

	ht45b33x5_hw_sleep(priv->dev);

	ht45b33x5_power_enable(priv->transceiver, 0);

	priv->can.state = CAN_STATE_STOPPED;

	mutex_unlock(&priv->lock);

	return 0;
}

static void ht45b33x5_tx_work_handler(struct work_struct *ws)
{
	struct ht45b33x5_priv *priv =
		container_of(ws, struct ht45b33x5_priv, tx_work);
	struct net_device *net = priv->net;
	struct can_frame *frame;

	mutex_lock(&priv->lock);
	if (priv->tx_skb) {
		if (priv->can.state == CAN_STATE_BUS_OFF) {
			ht45b33x5_clean(net);
		} else {
			frame = (struct can_frame *)priv->tx_skb->data;
			ht45b33x5_hw_tx(priv->dev, frame);
			priv->tx_busy = true;
			can_put_echo_skb(priv->tx_skb, net, 0, 0);
			priv->tx_skb = NULL;
		}
	}
	mutex_unlock(&priv->lock);
}

static void ht45b33x5_restart_work_handler(struct work_struct *ws)
{
	struct ht45b33x5_priv *priv =
		container_of(ws, struct ht45b33x5_priv, restart_work);
	struct net_device *net = priv->net;

	mutex_lock(&priv->lock);
	if (priv->after_suspend) {
		ht45b33x5_hw_wake(priv->dev);
		ht45b33x5_hw_reset(priv->dev);
		ht45b33x5_setup(net);
		if (priv->after_suspend & AFTER_SUSPEND_RESTART) {
			ht45b33x5_set_normal_mode(priv->dev);
		} else if (priv->after_suspend & AFTER_SUSPEND_UP) {
			netif_device_attach(net);
			ht45b33x5_clean(net);
			ht45b33x5_set_normal_mode(priv->dev);
			netif_wake_queue(net);
		} else {
			ht45b33x5_hw_sleep(priv->dev);
		}
		priv->after_suspend = 0;
		priv->force_quit = 0;
	}

	if (priv->restart_tx) {
		priv->restart_tx = 0;
		ht45b33x5_hw_wake(priv->dev);
		ht45b33x5_hw_reset(priv->dev);
		ht45b33x5_setup(net);
		ht45b33x5_clean(net);
		ht45b33x5_set_normal_mode(priv->dev);
		netif_wake_queue(net);
	}
	mutex_unlock(&priv->lock);
}

static irqreturn_t ht45b33x5_can_ist(int irq, void *dev_id)
{
	struct ht45b33x5_priv *priv = dev_id;
	struct net_device *net = priv->net;

	mutex_lock(&priv->lock);
	while (!priv->force_quit) {
		enum can_state new_state;
		u32 pending, tec, rec, lec, nd1l;
		u8 nd[4], ip[4];

		regmap_bulk_read(priv->map, NEWDT1L, nd, 4);
		regmap_bulk_read(priv->map, INTPND1L, ip, 4);

		pending = (nd[0] | ip[0]) | ((nd[1] | ip[1]) << 8) |
			  ((nd[2] | ip[2]) << 16) | ((nd[3] | ip[3]) << 24);
		pending &= ~1u;

		pending = nd[0] | (nd[1] << 8) | (nd[2] << 16) | (nd[3] << 24);
		pending &= ~1u;

		while (pending) {
			ht45b33x5_hw_rx(priv->dev, __ffs(pending) + 1);
			pending &= pending - 1;
		}

		regmap_read(priv->map, ERRCNTL, &tec);
		regmap_read(priv->map, ERRCNTH, &rec);
		regmap_read(priv->map, STATRL, &lec);
		lec &= 0x07;

		if (tec >= 255)
			new_state = CAN_STATE_BUS_OFF;
		else if (tec >= 128 || rec >= 128)
			new_state = CAN_STATE_ERROR_PASSIVE;
		else if (tec >= 96 || rec >= 96)
			new_state = CAN_STATE_ERROR_WARNING;
		else
			new_state = CAN_STATE_ERROR_ACTIVE;

		if ((lec != 0x7) &&
		    (priv->can.ctrlmode & CAN_CTRLMODE_BERR_REPORTING)) {
			struct sk_buff *skb;
			struct can_frame *cf;

			skb = alloc_can_err_skb(net, &cf);
			if (skb) {
				priv->can.can_stats.bus_error++;
				cf->can_id |= CAN_ERR_PROT | CAN_ERR_BUSERROR;
				switch (lec) {
				case 0x1:
					cf->data[2] |= CAN_ERR_PROT_STUFF;
					net->stats.rx_errors++;
					break;
				case 0x2:
					cf->data[2] |= CAN_ERR_PROT_FORM;
					net->stats.tx_errors++;
					break;
				case 0x3:
					cf->data[3] |= CAN_ERR_PROT_LOC_ACK;
					net->stats.tx_errors++;
					break;
				case 0x4:
					cf->data[2] |= CAN_ERR_PROT_BIT;
					net->stats.tx_errors++;
					break;
				case 0x5:
					cf->data[2] |= CAN_ERR_PROT_BIT;
					net->stats.tx_errors++;
					break;
				case 0x6:
					cf->data[3] |= CAN_ERR_PROT_LOC_CRC_SEQ;
					net->stats.rx_errors++;
					break;
				default:
					break;
				}
				netdev_dbg(priv->net, "Bus Error\n");
				cf->data[6] = tec;
				cf->data[7] = rec;
				netif_rx(skb);
			}
		}

		if (new_state != priv->can.state) {
			struct sk_buff *skb;
			struct can_frame *cf;

			enum can_state txs = tec >= rec ? new_state : 0;
			enum can_state rxs = tec <= rec ? new_state : 0;

			skb = alloc_can_err_skb(net, &cf);
			if (skb) {
				can_change_state(net, cf, txs, rxs);
				cf->can_id |= CAN_ERR_CNT;
				cf->data[6] = tec;
				cf->data[7] = rec;
				netif_rx(skb);
			}

			if (new_state == CAN_STATE_BUS_OFF) {
				priv->force_quit = true;
				can_bus_off(net);
				break;
			}
		}

		if (priv->tx_busy) {
			u32 busy;

			regmap_read(priv->map, IF1CREQH, &busy);
			if (!(busy & IF1CREQH_BUSY1)) {
				net->stats.tx_packets++;
				net->stats.tx_bytes +=
					can_get_echo_skb(net, 0, NULL);
				priv->tx_busy = false;
				netif_wake_queue(net);

				regmap_write(priv->map, IF1CMSKL,
					     IF1CMSKL_CINTPND1);
				regmap_write(priv->map, IF1CREQL, 0x01);

				//regmap_read_poll_timeout_atomic(
				//	priv->map, IF1CREQH, busy,
				//	!(busy & IF1CREQH_BUSY1), 1, 100);
			}
		}

		regmap_read(priv->map, NEWDT1L, &nd1l);
		if (!nd1l && !priv->tx_busy)
			break;
	}

	mutex_unlock(&priv->lock);
	return IRQ_HANDLED;
}

static int ht45b33x5_open(struct net_device *net)
{
	struct ht45b33x5_priv *priv = netdev_priv(net);
	unsigned long flags = IRQF_ONESHOT | IRQF_TRIGGER_FALLING;
	int ret;

	ret = open_candev(net);
	if (ret)
		return ret;

	mutex_lock(&priv->lock);
	ht45b33x5_power_enable(priv->transceiver, 1);

	priv->force_quit = 0;
	priv->tx_skb = NULL;
	priv->tx_busy = false;

	ret = request_threaded_irq(priv->irq, NULL, ht45b33x5_can_ist, flags,
				   DEVICE_NAME, priv);
	if (ret) {
		dev_err(priv->dev, "failed to acquire irq %d\n", priv->irq);
		goto out_close;
	}

	priv->wq = alloc_workqueue("ht45b33x5_wq",
				   WQ_FREEZABLE | WQ_MEM_RECLAIM, 0);
	if (!priv->wq) {
		ret = -ENOMEM;
		goto out_free_irq;
	}
	INIT_WORK(&priv->tx_work, ht45b33x5_tx_work_handler);
	INIT_WORK(&priv->restart_work, ht45b33x5_restart_work_handler);

	ret = ht45b33x5_hw_wake(priv->dev);
	if (ret)
		goto out_free_wq;

	ret = ht45b33x5_hw_reset(priv->dev);
	if (ret)
		goto out_free_wq;

	ret = ht45b33x5_setup(net);
	if (ret)
		goto out_free_wq;

	ret = ht45b33x5_set_normal_mode(priv->dev);
	if (ret)
		goto out_free_wq;

	netif_wake_queue(net);
	mutex_unlock(&priv->lock);

	return 0;

out_free_wq:
	destroy_workqueue(priv->wq);
out_free_irq:
	free_irq(priv->irq, priv);
	ht45b33x5_hw_sleep(priv->dev);
out_close:
	ht45b33x5_power_enable(priv->transceiver, 0);
	close_candev(net);
	mutex_unlock(&priv->lock);
	return ret;
}

static const struct net_device_ops ht45b33x5_netdev_ops = {
	.ndo_open = ht45b33x5_open,
	.ndo_stop = ht45b33x5_stop,
	.ndo_start_xmit = ht45b33x5_hard_start_xmit,
	.ndo_change_mtu = can_change_mtu,
};

static const struct ethtool_ops ht45b33x5_ethtool_ops = {
	.get_ts_info = ethtool_op_get_ts_info,
};

int ht45b33x5_core_probe(struct regmap *map, const char *name)
{
	struct device *dev = regmap_get_device(map);
	struct net_device *net;
	struct ht45b33x5_priv *priv;
	struct clk *clk;
	u32 freq;
	u32 irq;
	int ret;

	clk = devm_clk_get_optional(dev, NULL);
	if (IS_ERR(clk))
		return dev_err_probe(dev, PTR_ERR(clk),
				     "no CAN clock source defined\n");

	if (clk) {
		freq = clk_get_rate(clk);
	} else {
		ret = device_property_read_u32(dev, "clock-frequency", &freq);
		if (ret)
			return dev_err_probe(
				dev, ret, "Failed to get clock-frequency!\n");
	}

	/* Sanity check */
	if (freq < 800000 || freq > 24000000)
		return -ERANGE;

	/* Allocate can/net device */
	net = alloc_candev(sizeof(struct ht45b33x5_priv), 1);
	if (!net)
		return -ENOMEM;

	ret = clk_prepare_enable(clk);
	if (ret)
		goto out_free;

	irq = of_irq_get(dev->of_node, 0);
	if (irq < 0)
		goto out_free;

	net->netdev_ops = &ht45b33x5_netdev_ops;
	net->ethtool_ops = &ht45b33x5_ethtool_ops;
	net->flags |= IFF_ECHO;

	priv = netdev_priv(net);
	priv->can.bittiming_const = &ht45b33x5_bittiming_const;
	priv->can.do_set_mode = ht45b33x5_do_set_mode;
	priv->can.do_get_berr_counter = ht45b33x5_get_berr_counter;
	priv->can.clock.freq = freq;
	priv->can.ctrlmode_supported =
		CAN_CTRLMODE_3_SAMPLES | CAN_CTRLMODE_LOOPBACK |
		CAN_CTRLMODE_LISTENONLY | CAN_CTRLMODE_BERR_REPORTING;

	priv->model =
		(enum ht45b33x5_model)(uintptr_t)of_device_get_match_data(dev);
	priv->net = net;
	priv->clk = clk;

	priv->map = map;
	priv->dev = dev;
	priv->irq = irq;

	dev_set_drvdata(dev, priv);

	priv->power = devm_regulator_get_optional(dev, "vdd");
	priv->transceiver = devm_regulator_get_optional(dev, "xceiver");
	if ((PTR_ERR(priv->power) == -EPROBE_DEFER) ||
	    (PTR_ERR(priv->transceiver) == -EPROBE_DEFER)) {
		ret = -EPROBE_DEFER;
		goto out_clk;
	}

	ret = ht45b33x5_power_enable(priv->power, TX_ECHO_SKB_MAX);
	if (ret)
		goto out_clk;

	mutex_init(&priv->lock);

	SET_NETDEV_DEV(net, dev);

	ret = ht45b33x5_hw_probe(dev);
	if (ret) {
		dev_err_probe(dev, ret, "Cannot initialize %x. Wrong wiring?\n",
			      priv->model);
		goto error_probe;
	}
	ht45b33x5_hw_sleep(dev);

	ret = register_candev(net);
	if (ret)
		goto error_probe;

	netdev_info(net, "%x successfully initialized.\n", priv->model);

	return 0;

error_probe:
	ht45b33x5_power_enable(priv->power, 0);

out_clk:
	clk_disable_unprepare(clk);

out_free:
	free_candev(net);

	return dev_err_probe(dev, ret, "Probe failed\n");
}
EXPORT_SYMBOL_GPL(ht45b33x5_core_probe);

void ht45b33x5_core_remove(struct device *dev)
{
	struct ht45b33x5_priv *priv = dev_get_drvdata(dev);
	struct net_device *net = priv->net;

	unregister_candev(net);

	ht45b33x5_power_enable(priv->power, 0);

	clk_disable_unprepare(priv->clk);

	free_candev(net);
}
EXPORT_SYMBOL_GPL(ht45b33x5_core_remove);

static int __maybe_unused ht45b33x5_suspend(struct device *dev)
{
	struct ht45b33x5_priv *priv = dev_get_drvdata(dev);
	struct net_device *net = priv->net;

	priv->force_quit = 1;
	disable_irq(priv->irq);

	/* Note: at this point neither IST nor workqueues are running.
	 * open/stop cannot be called anyway so locking is not needed
	 */
	if (netif_running(net)) {
		netif_device_detach(net);

		ht45b33x5_hw_sleep(dev);
		ht45b33x5_power_enable(priv->transceiver, 0);
		priv->after_suspend = AFTER_SUSPEND_UP;
	} else {
		priv->after_suspend = AFTER_SUSPEND_DOWN;
	}

	if (!IS_ERR_OR_NULL(priv->power)) {
		regulator_disable(priv->power);
		priv->after_suspend |= AFTER_SUSPEND_POWER;
	}

	return 0;
}

static int __maybe_unused ht45b33x5_resume(struct device *dev)
{
	struct ht45b33x5_priv *priv = dev_get_drvdata(dev);

	if (priv->after_suspend & AFTER_SUSPEND_POWER)
		ht45b33x5_power_enable(priv->power, 1);

	if (priv->after_suspend & AFTER_SUSPEND_UP) {
		ht45b33x5_power_enable(priv->transceiver, 1);
		queue_work(priv->wq, &priv->restart_work);
	} else {
		priv->after_suspend = 0;
	}

	priv->force_quit = 0;
	enable_irq(priv->irq);
	return 0;
}

EXPORT_SIMPLE_DEV_PM_OPS(ht45b33x5_pm_ops, ht45b33x5_suspend, ht45b33x5_resume);

const struct of_device_id ht45b33x5_of_match[] = {
	{
		.compatible = "holtek,ht45b3305",
		.data = (void *)CAN_HT45B3305,
	},
	{
		.compatible = "holtek,ht45b3315",
		.data = (void *)CAN_HT45B3315,
	},
	{}
};
EXPORT_SYMBOL_GPL(ht45b33x5_of_match);
MODULE_DEVICE_TABLE(of, ht45b33x5_of_match);

MODULE_AUTHOR("Yuriy Zubkov <utlark@ya.ru>");
MODULE_DESCRIPTION("Holtek HT45B33x5 CAN Controller driver");
MODULE_LICENSE("GPL v2");
