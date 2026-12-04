
#include "everdrive.h"
#include "ssf-fs.h"

#define SSF_BASE        0xA130F0
#define SSF_SLOT        ((vu16 *) SSF_BASE)

#define CTRL_WLOCK      (1 << 15)//ctrl reg protection bit
#define CTRL_WPOFF      (1 << 13)//write protection bit

#define SSF_BRAM_BANK   31
#define SSF_CACHE_BASE  16//cache ram start
#define SSF_CACHE_SIZE  14//number of cache slots (7MiB of PSRAM1)
#define SSF_CACHE_EMPTY 0//empty cache slot. banks below SSF_CACHE_BASE are never searched in cache
#define SST_SLOTS       8

typedef enum {
    BRM_MODE_STD, //regular sega mapper. used by emulators
    BRM_MODE_EXSSF, //extended-ssf mapper. used by everdrive
} RBM_mode;

static ROM_mode map_mode;
static RBM_mode brm_mode;
static u16 slot_map[SST_SLOTS];
static u16 cache_map[SSF_CACHE_SIZE]; //rom bank stored in each cache slot
static u32 cache_time[SSF_CACHE_SIZE]; //last use time of each cache slot
static u32 cache_tick; //time counter. clocked by every request of cacheable bank
//******************************************************************************

static RBM_mode ssf_get_brm_mode() {

    vu16 buff[2];
    vu16 *tst_ptr = (vu16 *) 0x110; //sega header

    SSF_SLOT[0] = CTRL_WLOCK | CTRL_WPOFF;
    buff[0] = *tst_ptr;
    *tst_ptr = buff[0] ^ 0xffff; //modify rom val
    buff[1] = *tst_ptr;
    *tst_ptr = buff[0]; //restore rom val
    SSF_SLOT[0] = CTRL_WLOCK;

    if (buff[0] == (buff[1] ^ 0xffff)) {
        return BRM_MODE_EXSSF;
    } else {
        return BRM_MODE_STD;
    }
}

static ROM_mode ssf_get_map_mode() {

    if (!ed_is_present()) {
        return ROM_MODE_STD;
    }

    u8 path[1024 + 1];
    ed_dev_get_path(path, PATH_TYPE_ROM);

    u8 resp;
    resp = ed_fs_file_open(path, FA_READ);
    if (resp) {
        return ROM_MODE_STD;
    }

    return ROM_MODE_FS;
}

static u16 *ssf_bram_en(u8 bram_en) {

    //it recommended to use slot 4 for the compatibility with emulators
    u16 slot = 4;

    if (brm_mode == BRM_MODE_STD) {
        SSF_SLOT[0] = bram_en ? 1 : 0;
        return (u16 *) 0x200000;
    }

    if (bram_en) {
        SSF_SLOT[slot] = SSF_BRAM_BANK;
        SSF_SLOT[0] = CTRL_WLOCK | CTRL_WPOFF;
    } else {
        SSF_SLOT[slot] = slot_map[slot];
        SSF_SLOT[0] = CTRL_WLOCK;
    }

    return (u16 *) (slot * SSF_BANK_SIZE);
}

static __attribute__((noinline)) u16 sst_cache_load(u16 bank) {

    //cache miss handler. slow path, file access takes most of the time anyway
    u32 tick = cache_tick;

    //banks visible in the windows are in use right now, even if they were
    //requested long time ago. refresh their time, so they never get replaced.
    //max 8 of 14 cache slots can be locked this way, the rest have time < tick
    for (u16 i = 0; i < SST_SLOTS; i++) {

        u16 idx = slot_map[i] - SSF_CACHE_BASE;

        if (idx < SSF_CACHE_SIZE) {
            cache_time[idx] = tick;
        }
    }

    //look for the least recently used cache slot
    u16 cache_slot = 0;
    u32 time_min = cache_time[0];

    for (u16 i = 1; i < SSF_CACHE_SIZE; i++) {
        if (cache_time[i] < time_min) {
            time_min = cache_time[i];
            cache_slot = i;
        }
    }

    cache_map[cache_slot] = bank;
    cache_time[cache_slot] = tick;

    u16 mem_bank = SSF_CACHE_BASE + cache_slot;

    ed_fs_file_set_ptr((u32) bank * SSF_BANK_SIZE);
    ed_fs_file_read_fci((u32) mem_bank * SSF_BANK_SIZE, SSF_BANK_SIZE);

    return mem_bank;
}

static __attribute__((noinline)) void sst_cache_renorm() {

    //time counter overflow handler
    u16 rank[SSF_CACHE_SIZE];

    for (u16 i = 0; i < SSF_CACHE_SIZE; i++) {

        u32 time = cache_time[i];
        u16 pos = 0;

        for (u16 u = 0; u < SSF_CACHE_SIZE; u++) {
            if (cache_time[u] < time) {
                pos++;
            }
        }

        rank[i] = pos;
    }

    for (u16 i = 0; i < SSF_CACHE_SIZE; i++) {
        cache_time[i] = rank[i];
    }

    cache_tick = SSF_CACHE_SIZE;
}

static inline u16 sst_get_bank(u16 bank) {

    if (bank < SSF_CACHE_BASE || map_mode == ROM_MODE_STD) {
        //fist 8Mib always preloaded or fs mode is not supported
        return bank;
    }

    if (++cache_tick == 0) {
        sst_cache_renorm();
    }

    u16 *map = cache_map;


    for (u16 i = 0; i < SSF_CACHE_SIZE; i++) {
        if (*map++ == bank) {
            //bank already in cache
            cache_time[i] = cache_tick;
            return SSF_CACHE_BASE + i;
        }
    }

    return sst_cache_load(bank);
}

//******************************************************************************

ROM_mode ssf_init(u8 cache_reset) {

    brm_mode = ssf_get_brm_mode();
    map_mode = ssf_get_map_mode();

    for (int i = 0; i < SST_SLOTS; i++) {
        slot_map[i] = i;
        SSF_SLOT[i] = i;
    }

    //preloaded banks in PSRAM1 or empty cache after the reset.
    //empty slots keep the oldest time, so they get filled first
    for (u16 i = 0; i < SSF_CACHE_SIZE; i++) {
        cache_map[i] = cache_reset ? SSF_CACHE_EMPTY : SSF_CACHE_BASE + i;
        cache_time[i] = 0;
    }

    cache_tick = 0;

    return map_mode;
}

ROM_mode ssf_get_mode() {
    return map_mode;
}

void ssf_bram_read(u8 *dst, u32 len) {

    u16 *bram;
    bram = ssf_bram_en(1);

    while (len--) {
        *dst++ = *bram++;
    }

    ssf_bram_en(0);
}

void ssf_bram_write(u8 *src, u32 len) {

    u16 *bram;
    bram = ssf_bram_en(1);

    while (len--) {
        *bram++ = *src++;
    }

    ssf_bram_en(0);
}

void ssf_set_bank(u8 slot, u16 bank) {

    slot &= (SST_SLOTS - 1);

    bank = sst_get_bank(bank);

    slot_map[slot] = bank;
    SSF_SLOT[slot] = bank;
}
