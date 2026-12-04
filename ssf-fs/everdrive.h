/* 
 * File:   everdrive.h
 * Author: igor
 *
 * Created on January 23, 2020, 6:31 PM
 */

#include "sys.h"

#ifndef EVERDRIVE_H
#define	EVERDRIVE_H

//******************************************************************************
#define DEVID_MEGAPRO           0x18
#define DEVID_MEGACORE          0x25

#define STATUS_KEY_OLD          0xA5
#define STATUS_KEY              0x5A
#define PROTOCOL_ID             0x05

#define ERR_UNXP_STAT           0x40
#define ERR_NULL_PATH           0x41
//****************************************************************************** edio

typedef struct {
    vu8 reserved0;
    vu8 FIFODATA; //    R/W  Fifo data register
    vu16 FIFOSTAT; //   R    Fifo status register. shows if fifo can be readed.
    vu16 SYSSTAT; //    R    Last cmd status
    vu16 TIMER; //      R    System timer, 16bit, 1ms resolution
    vu8 reserved1;
    vu8 MEMDATA; //      R/W  Mem data
    vu8 reserved2;
    vu8 MEMADDR; //      W    Mem addr (serial). required using MEM_WP_MASK
    vu16 SSTCTRL; //     W    IGM handler controls
    vu16 MBX; //         R/W  gp mailbox register (mirror at ADDR_FCI_MBX)
} Edio;

#define EDIO_BASE       0xA130D0
#define EDIO            ((Edio *) EDIO_BASE)

#define FIFO_CPU_RXF    0x8000 //fifo flags. system cpu can read
#define FIFO_ARM_RXF    0x4000 //fifo flags. mcu can read
#define FIFO_RXF_MSK    0x7FF
//******************************************************************************
//FCI bus addresses space
#define ADDR_FCI_PSRAM0 0x00000000 //ROM MEMORY    (8Mib PSRAM)
#define ADDR_FCI_PSRAM1 0x00800000 //ROM MEMORY    (8Mib PSRAM)
//****************************************************************************** file mode
#define	FA_READ			0x01
#define	FA_WRITE		0x02
#define	FA_OPEN_EXISTING	0x00
#define	FA_CREATE_NEW		0x04
#define	FA_CREATE_ALWAYS	0x08
#define	FA_OPEN_ALWAYS		0x10
#define	FA_OPEN_APPEND		0x30
//****************************************************************************** 
typedef enum {
    PATH_TYPE_ROM,
    PATH_TYPE_CUE,
} PathType;

u8 ed_fs_file_open(u8 *path, u8 mode);
u8 ed_fs_file_read_fci(u32 addr, u32 len); //read to cartridge ram
u8 ed_fs_file_set_ptr(u32 addr);
u8 ed_dev_get_path(u8 *path, PathType path_type);
u8 ed_is_present();

#endif	/* EVERDRIVE_H */

