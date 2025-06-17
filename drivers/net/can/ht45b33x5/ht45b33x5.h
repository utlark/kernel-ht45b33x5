// SPDX-License-Identifier: GPL-2.0-only
#ifndef LINUX_HT45B33X5_H
#define LINUX_HT45B33X5_H

#include <linux/device.h>

#define INSTRUCTION_WRITE_DATA 	0x40
#define INSTRUCTION_READ_DATA 	0xA0
#define INSTRUCTION_READ_STATUS ((0x80 >> 4) | 0xF0)
#define INSTRUCTION_WAKE_UP 	((0xC0 >> 4) | 0xF0)
#define INSTRUCTION_RESET 		((0xE0 >> 4) | 0xF0)

#define CAN_HXT_READY 			0x21

#define CTRLRL		0x00
#define 	CTRLRL_INIT			(1 << 0)
#define 	CTRLRL_CANIE		(1 << 1)
#define 	CTRLRL_SIE			(1 << 2)
#define 	CTRLRL_EIE			(1 << 3)
#define 	CTRLRL_DAR			(1 << 5)
#define 	CTRLRL_CCE			(1 << 6)
#define 	CTRLRL_TEST			(1 << 7)

#define STATRL		0x02
#define 	STATRL_LEC0			(1 << 0)
#define 	STATRL_LEC1			(1 << 1)
#define 	STATRL_LEC2			(1 << 2)
#define 	STATRL_TXOK			(1 << 3)
#define 	STATRL_RXOK			(1 << 4)
#define 	STATRL_EPASS		(1 << 5)
#define 	STATRL_EWARN		(1 << 6)
#define 	STATRL_BOFF			(1 << 7)

#define ERRCNTL		0x04

#define ERRCNTH		0x05

#define BTRL		0x06
#define 	BTRL_SJW_SHIFT 		6
#define 	BTRL_BRP_SHIFT 		0

#define BTRH		0x07
#define 	BTRH_TSEG2_SHIFT 	4
#define 	BTRH_TSEG1_SHIFT 	0

#define INTRL		0x08
#define 	INTRL_INTID0		(1 << 0)
#define 	INTRL_INTID1		(1 << 1)
#define 	INTRL_INTID2		(1 << 2)
#define 	INTRL_INTID3		(1 << 3)
#define 	INTRL_INTID4		(1 << 4)
#define 	INTRL_INTID5		(1 << 5)
#define 	INTRL_INTID6		(1 << 6)
#define 	INTRL_INTID7		(1 << 7)

#define INTRH		0x09
#define 	INTRH_INTID8		(1 << 0)
#define 	INTRH_INTID9		(1 << 1)
#define 	INTRH_INTID10		(1 << 2)
#define 	INTRH_INTID11		(1 << 3)
#define 	INTRH_INTID12		(1 << 4)
#define 	INTRH_INTID13		(1 << 5)
#define 	INTRH_INTID14		(1 << 6)
#define 	INTRH_INTID15		(1 << 7)

#define TESTRL		0x0A
#define 	TESTRL_BASIC		(1 << 2)
#define 	TESTRL_SILENT		(1 << 3)
#define 	TESTRL_LBACK		(1 << 4)
#define 	TESTRL_TX0			(1 << 5)
#define 	TESTRL_TX1			(1 << 6)
#define 	TESTRL_RX			(1 << 7)

#define BRPERL		0x0C
#define 	BRPERL_BRPE_SHIFT 	0

#define IF1CREQL	0x10
#define 	IF1CREQL_MSGnN0		(1 << 0)
#define 	IF1CREQL_MSGnN1		(1 << 1)
#define 	IF1CREQL_MSGnN2		(1 << 2)
#define 	IF1CREQL_MSGnN3		(1 << 3)
#define 	IF1CREQL_MSGnN4		(1 << 4)
#define 	IF1CREQL_MSGnN5		(1 << 5)

#define IF1CREQH	0x11
#define 	IF1CREQH_BUSY1		(1 << 7)

#define IF1CMSKL	0x12
#define 	IF1CMSKL_DATA1B		(1 << 0)
#define 	IF1CMSKL_DATA1A		(1 << 1)
#define 	IF1CMSKL_TQ1DTA		(1 << 2)
#define 	IF1CMSKL_CINTPND1	(1 << 3)
#define 	IF1CMSKL_CTRL1		(1 << 4)
#define 	IF1CMSKL_ARB1		(1 << 5)
#define 	IF1CMSKL_MASK1		(1 << 6)
#define 	IF1CMSKL_TD1DIR		(1 << 7)

#define IF1ARB1L	0x18
#define 	IF1ARB1L_ID100		(1 << 0)
#define 	IF1ARB1L_ID101		(1 << 1)
#define 	IF1ARB1L_ID102		(1 << 2)
#define 	IF1ARB1L_ID103		(1 << 3)
#define 	IF1ARB1L_ID104		(1 << 4)
#define 	IF1ARB1L_ID105		(1 << 5)
#define 	IF1ARB1L_ID106		(1 << 6)
#define 	IF1ARB1L_ID107		(1 << 7)

#define IF1ARB2H	0x1B
#define 	IF1ARB2H_IDn24		(1 << 0)
#define 	IF1ARB2H_IDn25		(1 << 1)
#define 	IF1ARB2H_IDn26		(1 << 2)
#define 	IF1ARB2H_IDn27		(1 << 3)
#define 	IF1ARB2H_IDn28		(1 << 4)
#define 	IF1ARB2H_DIR1		(1 << 5)
#define 	IF1ARB2H_XTD1		(1 << 6)
#define 	IF1ARB2H_MSG1VA		(1 << 7)

#define IF1MCTRL	0x1C
#define		IF1MCTRL_DLC10		(1 << 0)
#define		IF1MCTRL_DLC11		(1 << 1)
#define		IF1MCTRL_DLC12		(1 << 2)
#define		IF1MCTRL_DLC13		(1 << 3)
#define		IF1MCTRL_EOB1		(1 << 7)

#define IF1MCTRH	0x1D
#define 	IF1MCTRH_T1REQ		(1 << 0)
#define 	IF1MCTRH_RMT1EN		(1 << 1)
#define 	IF1MCTRH_RX1IEN		(1 << 2)
#define 	IF1MCTRH_TX1IEN		(1 << 3)
#define 	IF1MCTRH_UMASK1		(1 << 4)
#define 	IF1MCTRH_INT1PND	(1 << 5)
#define 	IF1MCTRH_MSG1LST	(1 << 6)
#define 	IF1MCTRH_N1DTA		(1 << 7)

#define IF1DTA1L	0x1E
#define 	IF1DTA1L_D0			(1 << 0)
#define 	IF1DTA1L_D1			(1 << 1)
#define 	IF1DTA1L_D2			(1 << 2)
#define 	IF1DTA1L_D3			(1 << 3)
#define 	IF1DTA1L_D4			(1 << 4)
#define 	IF1DTA1L_D5			(1 << 5)
#define 	IF1DTA1L_D6			(1 << 6)
#define 	IF1DTA1L_D7			(1 << 7)

#define CRHH 		0x3B

#define IF2CREQL 	0x40
#define 	IF2CREQL_MSG2N0		(1 << 0)
#define 	IF2CREQL_MSG2N1		(1 << 1)
#define 	IF2CREQL_MSG2N2		(1 << 2)
#define 	IF2CREQL_MSG2N3		(1 << 3)
#define 	IF2CREQL_MSG2N4		(1 << 4)
#define 	IF2CREQL_MSG2N5		(1 << 5)

#define IF2CREQH 	0x41
#define 	IF2CREQH_BUSY2		(1 << 7)

#define IF2CMSKL	0x42
#define 	IF2CMSKL_DATA2B		(1 << 0)
#define 	IF2CMSKL_DATA2A		(1 << 1)
#define 	IF2CMSKL_TQ2DTA		(1 << 2)
#define 	IF2CMSKL_CINTPND2	(1 << 3)
#define 	IF2CMSKL_CTRL2		(1 << 4)
#define 	IF2CMSKL_ARB2		(1 << 5)
#define 	IF2CMSKL_MASK2		(1 << 6)
#define 	IF2CMSKL_TD2DIR		(1 << 7)

#define IF2MSK1L	0x44
#define 	IF2MSK1L_MSK200		(1 << 0)
#define 	IF2MSK1L_MSK201		(1 << 1)
#define 	IF2MSK1L_MSK202		(1 << 2)
#define 	IF2MSK1L_MSK203		(1 << 3)
#define 	IF2MSK1L_MSK204		(1 << 4)
#define 	IF2MSK1L_MSK205		(1 << 5)
#define 	IF2MSK1L_MSK206		(1 << 6)
#define 	IF2MSK1L_MSK207		(1 << 7)

#define IF2MSK1H	0x45
#define 	IF2MSK1H_MSK208		(1 << 0)
#define 	IF2MSK1H_MSK209		(1 << 1)
#define 	IF2MSK1H_MSK210		(1 << 2)
#define 	IF2MSK1H_MSK211		(1 << 3)
#define 	IF2MSK1H_MSK212		(1 << 4)
#define 	IF2MSK1H_MSK213		(1 << 5)
#define 	IF2MSK1H_MSK214		(1 << 6)
#define 	IF2MSK1H_MSK215		(1 << 7)

#define IF2MSK2L	0x46
#define 	IF2MSK2L_MSK216		(1 << 0)
#define 	IF2MSK2L_MSK217		(1 << 1)
#define 	IF2MSK2L_MSK218		(1 << 2)
#define 	IF2MSK2L_MSK219		(1 << 3)
#define 	IF2MSK2L_MSK220		(1 << 4)
#define 	IF2MSK2L_MSK221		(1 << 5)
#define 	IF2MSK2L_MSK222		(1 << 6)
#define 	IF2MSK2L_MSK223		(1 << 7)

#define IF2MSK2H	0x47
#define 	IF2MSK2H_MSK224		(1 << 0)
#define 	IF2MSK2H_MSK225		(1 << 1)
#define 	IF2MSK2H_MSK226		(1 << 2)
#define 	IF2MSK2H_MSK227		(1 << 3)
#define 	IF2MSK2H_MSK228		(1 << 4)
#define 	IF2MSK2H_MDIR2		(1 << 6)
#define 	IF2MSK2H_MXTD2		(1 << 7)

#define IF2ARB1L	0x48
#define 	IF2ARB1L_ID200		(1 << 0)
#define 	IF2ARB1L_ID201		(1 << 1)
#define 	IF2ARB1L_ID202		(1 << 2)
#define 	IF2ARB1L_ID203		(1 << 3)
#define 	IF2ARB1L_ID204		(1 << 4)
#define 	IF2ARB1L_ID205		(1 << 5)
#define 	IF2ARB1L_ID206		(1 << 6)
#define 	IF2ARB1L_ID207		(1 << 7)

#define IF2ARB1H	0x49
#define 	IF2ARB1H_ID208		(1 << 0)
#define 	IF2ARB1H_ID209		(1 << 1)
#define 	IF2ARB1H_ID210		(1 << 2)
#define 	IF2ARB1H_ID211		(1 << 3)
#define 	IF2ARB1H_ID212		(1 << 4)
#define 	IF2ARB1H_ID213		(1 << 5)
#define 	IF2ARB1H_ID214		(1 << 6)
#define 	IF2ARB1H_ID215		(1 << 7)

#define IF2ARB2L	0x4A
#define 	IF2ARB2L_ID216		(1 << 0)
#define 	IF2ARB2L_ID217		(1 << 1)
#define 	IF2ARB2L_ID218		(1 << 2)
#define 	IF2ARB2L_ID219		(1 << 3)
#define 	IF2ARB2L_ID220		(1 << 4)
#define 	IF2ARB2L_ID221		(1 << 5)
#define 	IF2ARB2L_ID222		(1 << 6)
#define 	IF2ARB2L_ID223		(1 << 7)

#define IF2ARB2H	0x4B
#define 	IF2ARB2H_ID224		(1 << 0)
#define 	IF2ARB2H_ID225		(1 << 1)
#define 	IF2ARB2H_ID226		(1 << 2)
#define 	IF2ARB2H_ID227		(1 << 3)
#define 	IF2ARB2H_ID228		(1 << 4)
#define 	IF2ARB2H_DIR2		(1 << 5)
#define 	IF2ARB2H_XTD2		(1 << 6)
#define 	IF2ARB2H_MSG2VA		(1 << 7)

#define IF2MCTRL	0x4C
#define 	IF2MCTRL_DLC20		(1 << 0)
#define 	IF2MCTRL_DLC21		(1 << 1)
#define 	IF2MCTRL_DLC22		(1 << 2)
#define 	IF2MCTRL_DLC23		(1 << 3)
#define 	IF2MCTRL_EOB2		(1 << 7)

#define IF2MCTRH	0x4D
#define 	IF2MCTRH_T2REQ		(1 << 0)
#define 	IF2MCTRH_RMT2EN		(1 << 1)
#define 	IF2MCTRH_RX2IEN		(1 << 2)
#define 	IF2MCTRH_TX2IEN		(1 << 3)
#define 	IF2MCTRH_UMASK2		(1 << 4)
#define 	IF2MCTRH_INT2PND	(1 << 5)
#define 	IF2MCTRH_MSG2LST	(1 << 6)
#define 	IF2MCTRH_N2DTA		(1 << 7)

#define IF2DTA1L	0x4E
#define 	IF2DTA1L_D0			(1 << 0)
#define 	IF2DTA1L_D1			(1 << 1)
#define 	IF2DTA1L_D2			(1 << 2)
#define 	IF2DTA1L_D3			(1 << 3)
#define 	IF2DTA1L_D4			(1 << 4)
#define 	IF2DTA1L_D5			(1 << 5)
#define 	IF2DTA1L_D6			(1 << 6)
#define 	IF2DTA1L_D7			(1 << 7)

#define NEWDT1L		0x90
#define 	NEWDT1L_NDTA1		(1 << 0)
#define 	NEWDT1L_NDTA2		(1 << 1)
#define 	NEWDT1L_NDTA3		(1 << 2)
#define 	NEWDT1L_NDTA4		(1 << 3)
#define 	NEWDT1L_NDTA5		(1 << 4)
#define 	NEWDT1L_NDTA6		(1 << 5)
#define 	NEWDT1L_NDTA7		(1 << 6)
#define 	NEWDT1L_NDTA8		(1 << 7)

#define NEWDT1H		0x91
#define 	NEWDT1H_NDTA9		(1 << 0)
#define 	NEWDT1H_NDTA10		(1 << 1)
#define 	NEWDT1H_NDTA11		(1 << 2)
#define 	NEWDT1H_NDTA12		(1 << 3)
#define 	NEWDT1H_NDTA13		(1 << 4)
#define 	NEWDT1H_NDTA14		(1 << 5)
#define 	NEWDT1H_NDTA15		(1 << 6)
#define 	NEWDT1H_NDTA16		(1 << 7)

#define NEWDT2L		0x92
#define 	NEWDT2L_NDTA17		(1 << 0)
#define 	NEWDT2L_NDTA18		(1 << 1)
#define 	NEWDT2L_NDTA19		(1 << 2)
#define 	NEWDT2L_NDTA20		(1 << 3)
#define 	NEWDT2L_NDTA21		(1 << 4)
#define 	NEWDT2L_NDTA22		(1 << 5)
#define 	NEWDT2L_NDTA23		(1 << 6)
#define 	NEWDT2L_NDTA24		(1 << 7)

#define NEWDT2H		0x93
#define 	NEWDT2H_NDTA25		(1 << 0)
#define 	NEWDT2H_NDTA26		(1 << 1)
#define 	NEWDT2H_NDTA27		(1 << 2)
#define 	NEWDT2H_NDTA28		(1 << 3)
#define 	NEWDT2H_NDTA29		(1 << 4)
#define 	NEWDT2H_NDTA30		(1 << 5)
#define 	NEWDT2H_NDTA31		(1 << 6)
#define 	NEWDT2H_NDTA32		(1 << 7)

#define INTPND1L	0xA0
#define 	INTPND1L_INTPND1	(1 << 0)
#define 	INTPND1L_INTPND2	(1 << 1)
#define 	INTPND1L_INTPND3	(1 << 2)
#define 	INTPND1L_INTPND4	(1 << 3)
#define 	INTPND1L_INTPND5	(1 << 4)
#define 	INTPND1L_INTPND6	(1 << 5)
#define 	INTPND1L_INTPND7	(1 << 6)
#define 	INTPND1L_INTPND8	(1 << 7)

#define INTPND1H	0xA1
#define 	INTPND1H_INTPND9	(1 << 0)
#define 	INTPND1H_INTPND10	(1 << 1)
#define 	INTPND1H_INTPND11	(1 << 2)
#define 	INTPND1H_INTPND12	(1 << 3)
#define 	INTPND1H_INTPND13	(1 << 4)
#define 	INTPND1H_INTPND14	(1 << 5)
#define 	INTPND1H_INTPND15	(1 << 6)
#define 	INTPND1H_INTPND16	(1 << 7)

#define INTPND2L	0xA2
#define 	INTPND2L_INTPND17	(1 << 0)
#define 	INTPND2L_INTPND18	(1 << 1)
#define 	INTPND2L_INTPND19	(1 << 2)
#define 	INTPND2L_INTPND20	(1 << 3)
#define 	INTPND2L_INTPND21	(1 << 4)
#define 	INTPND2L_INTPND22	(1 << 5)
#define 	INTPND2L_INTPND23	(1 << 6)
#define 	INTPND2L_INTPND24	(1 << 7)

#define INTPND2H	0xA3
#define 	INTPND2H_INTPND25	(1 << 0)
#define 	INTPND2H_INTPND26	(1 << 1)
#define 	INTPND2H_INTPND27	(1 << 2)
#define 	INTPND2H_INTPND28	(1 << 3)
#define 	INTPND2H_INTPND29	(1 << 4)
#define 	INTPND2H_INTPND30	(1 << 5)
#define 	INTPND2H_INTPND31	(1 << 6)
#define 	INTPND2H_INTPND32	(1 << 7)

#define CANCFG		0xBF
#define 	CANCFG_RMFD0 		(1 << 0)
#define 	CANCFG_RMFD1 		(1 << 1)
#define 	CANCFG_RMFD2		(1 << 2)
#define 	CANCFG_RMFD3		(1 << 3)
#define 	CANCFG_RMFD4		(1 << 4)
#define 	CANCFG_NULL			(1 << 5)
#define 	CANCFG_CANEN		(1 << 6)
#define 	CANCFG_D7			(1 << 7)

#define FOCFG 		0xC0
#define 	FOCFG_FODIV0 		(1 << 0)
#define 	FOCFG_FODIV1 		(1 << 1)
#define 	FOCFG_HXTEN 		(1 << 2)
#define 	FOCFG_CANIV 		(1 << 3)
#define 	FOCFG_RM1FIV 		(1 << 4)
#define 	FOCFG_RMXFIV 		(1 << 5)
#define 	FOCFG_I2CDEB0 		(1 << 6)
#define 	FOCFG_I2CDEB1 		(1 << 7)

#define SFIOSTC 	0xC1
#define 	SFIOSTC_MISOHST 	(1 << 0)
#define 	SFIOSTC_CLKHST 		(1 << 1)
#define 	SFIOSTC_SOFT0 		(1 << 4)
#define 	SFIOSTC_SOFT1 		(1 << 5)
#define 	SFIOSTC_SOFT2 		(1 << 6)

#define DEVICE_NAME "ht45b33x5"

#define OST_DELAY_MS (25)

#define TX_ECHO_SKB_MAX 1

#define MSGOBJ_NUMBER	32

enum ht45b33x5_model {
	CAN_HT45B3305 = 0x3305,
	CAN_HT45B3315 = 0x3315,
};

struct regmap;

extern const struct of_device_id ht45b33x5_of_match[];
extern const struct dev_pm_ops ht45b33x5_pm_ops;

int ht45b33x5_core_probe(struct regmap *map, const char *name);

void ht45b33x5_core_remove(struct device *dev);

#endif //LINUX_HT45B33X5_H
