/* 
 * File:   ssf-fs.h
 * Author: Igor
 *
 * Created on December 4, 2026, 11:36 AM
 */

#ifndef SSF_FS_H
#define	SSF_FS_H

typedef enum {
    ROM_MODE_STD,
    ROM_MODE_FS,
} ROM_mode;

#define SSF_BANK_SIZE   0x80000

ROM_mode ssf_init(u8 cache_reset);
ROM_mode ssf_get_mode();
void ssf_bram_read(u8 *dst, u32 len);
void ssf_bram_write(u8 *src, u32 len);
void ssf_set_bank(u8 slot, u16 bank);

#endif	/* SSF_H */

