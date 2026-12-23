/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (V10.9.56) the SMK-37's MENU > SYSTEM > USB > MIDI (usb.c usb_midionly): the device and configuration descriptors
 * get_desc() sends, parsed as a host does: USB-MIDI alone, interfaces 0 (audio control, its header listing 1) and 1
 * (MIDI streaming, EP1 OUT / IN), no audio streaming interface or EP4, wTotalLength, a bcdDevice no other mode uses;
 * and back to the audio + MIDI device when it is off */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define RING_PUBLISH() __asm__ volatile("" ::: "memory")
#define HALF_FRAMES 128
#define BOARD_SMK37 1
#define FELUCCA_CDC 1
#define FELUCCA_UAC 1
#define FELUCCA_USB_LAYOUT 0
#define FELUCCA_CDC_DEFAULT 0
#define FELUCCA_UAC_48K 1
static void fm1_delay_ms(uint32_t ms) { (void)ms; }
#pragma GCC diagnostic ignored "-Wint-to-pointer-cast"
#include "../firmware/src/usb.c"

static int fails;
static void check(const char *what, int ok) { printf("%-78s %s\n", what, ok ? "ok" : "FAIL"); if (!ok) fails++; }
static uint32_t le16(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8; }

int main(void)
{
    const uint8_t *d, *c; uint16_t dl, cl;
    uint32_t off, nif = 0, ep1o = 0, ep1i = 0, other_ep = 0, ac_ok = 0, ms_ok = 0, as = 0, bcd, bcd_audio;
    usb_midionly = 0;
    get_desc(0x0100, &d, &dl);
    bcd_audio = le16(d + 12);
    get_desc(0x0200, &c, &cl);
    check("off: the audio + MIDI device (an audio streaming interface)", cl == sizeof CFG_DESC_PLAIN);
    usb_midionly = 1;
    check("on: the device descriptor", get_desc(0x0100, &d, &dl) && dl == 18 && d[0] == 18 && d[1] == 1 && d[4] == 0);
    bcd = le16(d + 12);
    check("on: a bcdDevice of its own (plain, stems, in+out, stems+in, console differ)",
          bcd != bcd_audio && bcd != le16(DEV_DESC_PLAIN8 + 12) && bcd != le16(DEV_DESC_DUP + 12) &&
          bcd != le16(DEV_DESC_STIN + 12) && bcd != le16(DEV_DESC + 12));
    check("on: the configuration descriptor", get_desc(0x0200, &c, &cl) && c[1] == 2 && le16(c + 2) == cl && c[4] == 2);
    for (off = 0; off < cl; off += c[off]) {
        if (!c[off] || off + c[off] > cl) { check("descriptors chain to wTotalLength", 0); break; }
        if (c[off + 1] == 4) {
            nif += c[off + 3] == 0;
            if (c[off + 2] == 0 && c[off + 5] == 1 && c[off + 6] == 1 && c[off + 4] == 0) ac_ok |= 1;
            if (c[off + 2] == 1 && c[off + 5] == 1 && c[off + 6] == 3 && c[off + 4] == 2) ms_ok = 1;
            if (c[off + 5] == 1 && c[off + 6] == 2) as = 1;
        }
        if (c[off + 1] == 0x24 && c[off + 2] == 1 && off >= 9 && c[off - 9 + 1] == 4 && c[off - 9 + 6] == 1 &&
            c[off] == 9 && c[off + 7] == 1 && c[off + 8] == 1 && le16(c + off + 5) == 9)
            ac_ok |= 2;
        if (c[off + 1] == 5) {
            if (c[off + 2] == 0x01) ep1o++; else if (c[off + 2] == 0x81) ep1i++; else other_ep++;
        }
    }
    check("on: interfaces 0 and 1, each once", nif == 2);
    check("on: interface 0 audio control, its header 1.00 listing interface 1 alone", ac_ok == 3);
    check("on: interface 1 MIDI streaming, two endpoints", ms_ok);
    check("on: no audio streaming interface", !as);
    check("on: EP1 OUT and EP1 IN once each, no other endpoint (no EP4)", ep1o == 1 && ep1i == 1 && !other_ep);
    usb_midionly = 0;
    get_desc(0x0200, &c, &cl);
    check("off again: the audio + MIDI device", cl == sizeof CFG_DESC_PLAIN);
    printf(fails ? "smk usb midi: %d FAILED\n" : "smk usb midi: all passed\n", fails);
    return fails != 0;
}
