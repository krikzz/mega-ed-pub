# SSF-FS

SSF-FS is an interface to the standard SSF mapper that can load memory banks directly from the ROM file on the SD card. Because the ROM no longer has to fit into the cartridge memory, its size is virtually unlimited.

The same game binary runs on Mega EverDrive PRO and on emulators that support large ROMs. The interface detects the environment during `ssf_init` and picks the right mode by itself.

## How it works

The ROM is split into 512 KiB banks. A bank number is its position in the ROM file: bank `N` starts at file offset `N * 0x80000`.

| ROM area | Banks | Cartridge memory | Behavior |
| --- | --- | --- | --- |
| First 8 MiB | `0–15` | PSRAM0 | Always loaded, never overwritten |
| Above 8 MiB | `16` and up | PSRAM1, 7 MiB cache (14 banks) | Loaded from the SD card on demand |

When the game requests a bank above 8 MiB, SSF-FS checks the cache:

- **Bank is in the cache** – it is mapped to the selected slot immediately.
- **Bank is not in the cache** – it is loaded from the SD card into the cache and then mapped to the selected slot.

When the cache is full, the least recently used bank is replaced. Banks that are currently mapped to any slot are never replaced.

## Operating modes

The interface has two ROM modes and two backup RAM modes. All of them are selected automatically in `ssf_init`, so a game that uses SSF-FS works on Mega EverDrive PRO and on emulators without any extra effort from the developer.

### ROM modes

| Mode | Used on | Behavior |
| --- | --- | --- |
| `ROM_MODE_FS` | Mega EverDrive PRO | Bank contents are loaded from the SD card and cached |
| `ROM_MODE_STD` | Emulators and other cartridges | Banks are switched as in the regular SSF mapper, without file access or caching |

### Backup RAM modes

| Mode | Used on | Behavior |
| --- | --- | --- |
| `BRM_MODE_EXSSF` | Any Mega EverDrive, including CORE and the older X-series | Backup RAM is accessed as described in the Extended-SSF mapper specification: bank 31 and control register `0xA130F0` |
| `BRM_MODE_STD` | Emulators | Backup RAM is accessed via bit 0 of register `0xA130F1` and the `0x200000` area. This is the mode emulators usually support |

## API

Add `ssf-fs.c` and `ssf-fs.h` to the project. The interface depends on `everdrive.c` and `everdrive.h`.

### `ROM_mode ssf_init(u8 cache_reset);`

Initializes the interface and selects the operating modes. Call it only once, at the start of the game.

Returns `ROM_MODE_FS` if Mega EverDrive PRO is detected and file access is initialized successfully, otherwise returns `ROM_MODE_STD`.

`cache_reset` marks the whole cache as empty. Always set it, unless you are sure that this is a cold start of the game and `ssf_set_bank` has not been called yet.

### `ROM_mode ssf_get_mode();`

Returns the current ROM mode: `ROM_MODE_STD` or `ROM_MODE_FS`.

### `void ssf_set_bank(u8 slot, u16 bank);`

Maps the given bank to the given slot. Slot `N` is the 512 KiB window at address `N * 0x80000`.

Make sure that the code of this function and the interrupt handlers are located in the first 8 MiB of the ROM. See [Limitations](#limitations).

### `void ssf_bram_read(u8 *dst, u32 len);`

Reads the given number of bytes from the backup RAM.

### `void ssf_bram_write(u8 *src, u32 len);`

Writes the given number of bytes to the backup RAM.

## Example

```c
#include "everdrive.h"
#include "ssf-fs.h"

static u8 save_buff[256];

void game_init() {

    //ssf_init must be called only once, at the start of the game.
    //always reset the cache, unless it is a cold start for sure
    if (ssf_init(1) == ROM_MODE_FS) {
        //Mega EverDrive PRO detected, banks are loaded from the SD card
    }

    //map bank 40 (file offset 40 * 512 KiB) to slot 7 (0x380000-0x3FFFFF)
    ssf_set_bank(7, 40);
    u16 *data = (u16 *) (7 * SSF_BANK_SIZE);

    //backup ram access
    ssf_bram_read(save_buff, sizeof (save_buff));
    ssf_bram_write(save_buff, sizeof (save_buff));
}
```

## Limitations

1. **Load time.** If the requested bank is not in the cache yet, it is loaded from the SD card, which takes about 100 ms.
2. **Code placement.** While a bank is being copied from the SD card to the cache, PSRAM1 is not accessible to the M68K. `ssf_set_bank` and the interrupt handlers must be located in PSRAM0 (the first 8 MiB of the ROM), otherwise the system may hang during a bank switch.
3. **Hardware.** SSF-FS is designed for Mega EverDrive PRO and emulators. It is not compatible with Mega EverDrive CORE, because CORE has no PSRAM1. CORE still has access to the file on the SD card, but loading data directly into PSRAM0 would need a more complex mechanism and disabled interrupts during the copy.

## Compatibility

| Platform | ROM mode | ROM size |
| --- | --- | --- |
| Mega EverDrive PRO | `ROM_MODE_FS` | Virtually unlimited |
| Emulators with large ROM support | `ROM_MODE_STD` | Limited by the emulator |
| Mega EverDrive CORE and other cartridges without SSF-FS support | `ROM_MODE_STD` | Limited by the RAM installed on the cartridge |
