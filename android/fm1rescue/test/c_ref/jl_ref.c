// SPDX-License-Identifier: GPL-3.0-only
// Reference transcript from JIANT FM's RP2040 rescue code itself: rescue/firmware/src/jieli_uboot.c,
// compiled unmodified on the computer, with fm1_host_bot replaced by a recorder and a tiny FM-1 model.
// Prints every CDB it sends ("CDB <16 bytes hex> IN|OUT <len> [data-crc16 XXXX]") for:
//   loader upload + jump, GET_USB_BUFF_SIZE, READ_KEY, GET_ONLINE_DEVICE, one READ_FLASH at 0x0000,
//   and jl_flash_write_sector(0x48000) (erase, 8 x WRITE_FLASH, 8 x 512-byte READ_FLASH).
// test/run.sh compares it with the same calls made through the app's Uboot.java.
//   jl_ref LOADER.bin SECTOR.bin
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "jieli_uboot.h"
#include "log.h"
#include "pio_host.h"

uint8_t test_rp_flash[16];
static uint64_t now;
uint64_t time_us_64(void) { return now += 100; }
void dlog(const char *fmt, ...) { (void)fmt; }

static uint8_t flash[JL_FLASH_SIZE];
static int loader_up;

bool fm1_host_uboot_ready(void) { return true; }

static void key_reply(uint8_t *r) {      // READ_KEY answer that decodes to 0x980F (cipher is an XOR stream)
    uint8_t k[2] = {0x0F, 0x98};
    static const uint8_t magic[16] = {0xC3,0xCF,0xC0,0xE8,0xCE,0xD2,0xB0,0xAE,0xC4,0xE3,0xA3,0xAC,0xD3,0xF1,0xC1,0xD6};
    uint8_t ff[2] = {0xFF, 0xFF};
    uint16_t crc = jl_crc16(ff, 2, 0xFFFF);
    for (int i = 0; i < 2; i++) { crc = jl_crc16(&magic[i], 1, crc); k[i] ^= (uint8_t)crc; }
    r[2 + 5] = k[0];
    r[2 + 4] = k[1];
}

bool fm1_host_bot(const uint8_t *cdb, uint8_t cdb_len, bool in, void *buf, uint16_t len, uint32_t *got) {
    printf("CDB ");
    for (int i = 0; i < cdb_len; i++) printf("%02X", cdb[i]);
    printf(in ? " IN %u" : " OUT %u", len);
    if (!in && len) printf(" data-crc16 %04X", jl_crc16(buf, len, 0));
    printf("\n");
    uint16_t cmd = (uint16_t)(cdb[0] << 8 | cdb[1]);
    uint32_t addr = (uint32_t)cdb[2] << 24 | cdb[3] << 16 | cdb[4] << 8 | cdb[5];
    uint16_t n = (uint16_t)(cdb[6] << 8 | cdb[7]);
    uint8_t *b = buf;
    if (got) *got = len;
    if (cmd == 0xFD05) { memcpy(b, flash + addr, len); return true; }
    if (cmd == 0xFB06 || cmd == 0xFB04) {
        if (n != len || (uint16_t)(cdb[9] | cdb[10] << 8) != jl_crc16(b, len, 0)) return false;
        if (cmd == 0xFB04) for (int i = 0; i < len; i++) flash[addr + i] &= b[i];
        return true;
    }
    memset(b, 0, len);
    b[0] = cdb[0]; b[1] = cdb[1];
    if (cmd == 0xFB08) loader_up = 1;
    if (cmd == 0xFC14) { b[2] = 0; b[3] = 0; b[4] = 0x10; b[5] = 0; }       // 4096
    if (cmd == 0xFC09) key_reply(b);
    if (cmd == 0xFC0A) { b[2] = 3; b[4] = 0x14; b[5] = 0x60; b[6] = 0x85; }  // SPI0 NOR, 0x856014
    if (cmd == 0xFB01) memset(flash + addr, 0xFF, JL_SECTOR_SIZE);
    return true;
}

int main(int argc, char **argv) {
    static uint8_t ldr[JL_LOADER_SIZE], sec[JL_SECTOR_SIZE], buf[JL_READ_MAX];
    if (argc < 3) return 2;
    FILE *f = fopen(argv[1], "rb");
    if (!f || fread(ldr, 1, sizeof ldr, f) != sizeof ldr) return 2;
    fclose(f);
    f = fopen(argv[2], "rb");
    if (!f || fread(sec, 1, sizeof sec, f) != sizeof sec) return 2;
    fclose(f);
    memset(flash, 0x5A, sizeof flash);
    jl_reset();
    if (!jl_loader_load(0, ldr, sizeof ldr) || !jl_ensure_loader()) return 3;
    jl_info_t info;
    if (!jl_info(&info)) return 3;
    fprintf(stderr, "C: chip key %04X dev %u flash %06lX read chunk %u\n", info.chip_key, info.dev_type,
            (unsigned long)info.flash_id, jl_read_chunk());
    if (!jl_flash_read(0, jl_read_chunk(), buf)) return 3;
    if (!jl_flash_write_sector(0x48000, sec)) return 4;
    if (jl_flash_write_sector(0x3000, sec) || jl_flash_write_sector(0x93000, sec)) return 5;  // must be refused
    return 0;
}
