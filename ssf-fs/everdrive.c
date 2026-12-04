
#include "sys.h"
#include "everdrive.h"

#define CMD_STATUS      0x10
#define CMD_GET_MODE    0x11
#define CMD_IO_RST      0x12
#define CMD_GET_VDC     0x13
#define CMD_RTC_GET     0x14
#define CMD_RTC_SET     0x15
#define CMD_FLA_RD      0x16
#define CMD_FLA_WR      0x17
#define CMD_FLA_WR_SDC  0x18
#define CMD_MEM_RD      0x19
#define CMD_MEM_WR      0x1A
#define CMD_MEM_SET     0x1B
#define CMD_MEM_TST     0x1C
#define CMD_MEM_CRC     0x1D
#define CMD_FPG_USB     0x1E
#define CMD_FPG_SDC     0x1F
#define CMD_FPG_FLA     0x20
#define CMD_RTC_CAL     0x21
#define CMD_USB_WR      0x22
#define CMD_FIFO_WR     0x23
#define CMD_UART_WR     0x24
#define CMD_REINIT      0x25
#define CMD_SYS_INF     0x26
#define CMD_GAME_CTR    0x27
#define CMD_UPD_EXEC    0x28
#define CMD_HOST_RST    0x29
#define CMD_RAPP_SET    0x2B
#define CMD_SUB_STATUS  0x2C
#define CMD_EFU_UNPACK  0x2E//install menu to sd from flash
#define CMD_EFU_UPDATE  0x2F//write efu to flash
#define CMD_ROM_PATH    0x31
#define CMD_EFU_UNFILE  0x32//install menu to sd from file

#define CMD_STATUS2     0x40
#define CMD_CD_MOUNT    0x41

#define CMD_DISK_INIT   0xC0
#define CMD_DISK_RD     0xC1
#define CMD_DISK_WR     0xC2
#define CMD_F_DIR_OPN   0xC3
#define CMD_F_DIR_RD    0xC4
#define CMD_F_DIR_LD    0xC5
#define CMD_F_DIR_SIZE  0xC6
#define CMD_F_DIR_PATH  0xC7
#define CMD_F_DIR_GET   0xC8
#define CMD_F_FOPN      0xC9
#define CMD_F_FRD       0xCA
#define CMD_F_FRD_MEM   0xCB
#define CMD_F_FWR       0xCC
#define CMD_F_FWR_MEM   0xCD
#define CMD_F_FCLOSE    0xCE
#define CMD_F_FPTR      0xCF
#define CMD_F_FINFO     0xD0
#define CMD_F_FCRC      0xD1
#define CMD_F_DIR_MK    0xD2
#define CMD_F_DEL       0xD3
#define CMD_F_SEEK_IDX  0xD4
#define CMD_F_AVB       0xD5
#define CMD_F_FCP       0xD6
#define CMD_F_SEEK_PAT  0xD8 //seek data pattern
#define CMD_F_DTEST     0xD9 //check if dir exists
#define CMD_F_FTEST     0xDA //check if file exists

#define ACK_BLOCK_SIZE  1024

//****************************************************************************** local

static void ed_fifo_wr(void *data, u16 len) {

    u8 *data8 = data;

    while (len--) {
        EDIO->FIFODATA = *data8++;
    }

}

static void ed_fifo_rd(void *data, u16 len) {

    u8 *data8 = data;
    u16 block = 0;


    while (len) {

        block = EDIO->FIFOSTAT & FIFO_RXF_MSK;
        if (block > len)block = len;
        len -= block;

        while (block >= 4) {
            *data8++ = EDIO->FIFODATA;
            *data8++ = EDIO->FIFODATA;
            *data8++ = EDIO->FIFODATA;
            *data8++ = EDIO->FIFODATA;
            block -= 4;
        }

        while (block--) *data8++ = EDIO->FIFODATA;
    }

}

static void ed_cmd_tx(u8 cmd) {

    u8 buff[4];

    buff[0] = '+';
    buff[1] = '+' ^ 0xff;
    buff[2] = cmd;
    buff[3] = cmd ^ 0xff;

    ed_fifo_wr(buff, sizeof (buff));
}

static void ed_rx_string(u8 *string) {

    u16 str_len;

    ed_fifo_rd(&str_len, 2);
    ed_fifo_rd(string, str_len);
    string[str_len] = 0;
}

static void ed_tx_string(u8 *string) {

    u16 str_len = 0;
    u8 *ptr = string;

    while (*ptr++ != 0)str_len++;

    ed_fifo_wr(&str_len, 2);
    ed_fifo_wr(string, str_len);
}

static void ed_cmd_status(u16 *status) {//old status command

    ed_cmd_tx(CMD_STATUS);
    ed_fifo_rd(status, 2);
}

static u8 ed_check_status() {

    u16 status;

    ed_cmd_status(&status);

    if ((status & 0xff00) != 0xA500) {
        return ERR_UNXP_STAT;
    }

    return status & 0xff;
}

static void ed_cmd_status2(void *status) {//supported since fw v24.xxxx

    ed_cmd_tx(CMD_STATUS2);
    ed_fifo_rd(status, 4);
}
//****************************************************************************** ed api

u8 ed_fs_file_open(u8 *path, u8 mode) {

    if (*path == 0)return ERR_NULL_PATH;
    ed_cmd_tx(CMD_F_FOPN);
    ed_fifo_wr(&mode, 1);
    ed_tx_string(path);
    return ed_check_status();
}

u8 ed_fs_file_read_fci(u32 addr, u32 len) {

    if (len == 0)return 0;
    ed_cmd_tx(CMD_F_FRD_MEM);
    ed_fifo_wr(&addr, 4);
    ed_fifo_wr(&len, 4);

    //ed_run_dma();
    EDIO->FIFODATA = 0; //start dma

    return ed_check_status();
}

u8 ed_fs_file_set_ptr(u32 addr) {

    ed_cmd_tx(CMD_F_FPTR);
    ed_fifo_wr(&addr, 4);
    return ed_check_status();
}

u8 ed_dev_get_path(u8 *path, PathType path_type) {

    u8 arg = path_type;
    ed_cmd_tx(CMD_ROM_PATH);
    ed_fifo_wr(&arg, 1); //path_type: 0-rom, 1-cue
    ed_rx_string(path);
    return ed_check_status();
}

u8 ed_is_present() {

    if ((EDIO->SYSSTAT & 0xFFF0) != 0x55A0) {
        //is it mega everdrive pro/core?
        return 0;
    }

    u8 status[4];
    ed_cmd_status2(status);

    if (status[2] != DEVID_MEGAPRO) {
        return 0;
    }

    return 1;
}
