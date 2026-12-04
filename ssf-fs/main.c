

#include "sys.h"
#include "everdrive.h"
#include "str.h"
#include "ssf-fs.h"

static void printBank(u16 bank) {

    //print first 8 bytes in the bank
    gConsPrint("bank ");
    gAppendHex16(bank);
    gAppendString(": ");

    ssf_set_bank(7, bank);

    u8 *rom_slot_7 = (u8 *) (7 * 0x80000); //0x380000
    for (int i = 0; i < 8; i++) {
        gAppendHex8(rom_slot_7[i]);
    }
}

static void printBram() {

    u8 bram[128];

    gConsPrint("");
    gConsPrint("bram");

    ssf_bram_read(bram, sizeof (bram));

    for (int i = 0; i < 128; i++) {

        if (i % 16 == 0) {
            gConsPrint("");
        }

        gAppendHex8(bram[i]);
    }

    //save message in backup ram for the next boot
    bram[0] = 0xDE;
    bram[1] = 0xAD;
    bram[2] = 0xBE;
    bram[3] = 0xEF;
    bram[4] = 0x00;
    bram[5] = 0x11;
    ssf_bram_write(bram, sizeof (bram));
}

int main() {

    //u8 resp;

    sysInit();
    gSetColor(0x00, 0x000);
    gSetColor(0x0f, 0xfff);

    //use cache_reset unless it cold start and you sure that preloaded banks still in cache
    if (ssf_init(1) != ROM_MODE_FS) {
        gConsPrint("Mega EverDrive-PRO is not detected");
        gConsPrint("");
    }

    printBank(0);
    printBank(1);
    printBank(8);
    printBank(16);
    printBank(32);
    printBank(64);
    printBank(128);

    printBram();

    while (1);

}

