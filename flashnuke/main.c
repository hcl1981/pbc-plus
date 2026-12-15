// Flash-Nuke für den PicoBoy Color Plus
//
// Löscht den ganzen Flash-Speicher (16 MB): Firmware, Dateisystem, ROMs,
// Spielstände, alles. Das Programm läuft aus dem RAM, damit es den Speicher
// unter sich wegräumen kann. Danach ist das Gerät leer wie ab Werk und meldet
// sich beim nächsten Einstecken von selbst im BOOTSEL-Modus.
//
// Copyright (c) 2026 Jan Schulz, MIT-Lizenz.
#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/flash.h"
#include "hardware/sync.h"
#include "pbc.h"

#define FLASH_BYTES (16u * 1024 * 1024)
#define BLOCK       (64u * 1024)

static void mitte18(const char *s, int y, uint16_t farbe) {
    pbc_text18(s, (240 - pbc_text18_width(s)) / 2, y, farbe);
}

static void mitte12(const char *s, int y, uint16_t farbe) {
    pbc_text12(s, (240 - pbc_text12_width(s)) / 2, y, farbe);
}

static void bild(int prozent, bool fertig) {
    uint16_t weiss = pbc_rgb(255, 255, 255), grau = pbc_rgb(150, 150, 150);
    uint16_t rot = pbc_rgb(230, 60, 40), gruen = pbc_rgb(60, 200, 90);
    char zeile[24];
    pbc_clear(0);
    mitte18("Flash-Nuke", 50, fertig ? gruen : rot);
    if (fertig) {
        mitte18("Fertig", 110, weiss);
        mitte12("Der Speicher ist leer.", 150, weiss);
        mitte12("Kabel abziehen.", 172, grau);
    } else {
        mitte12("Der ganze Speicher", 96, weiss);
        mitte12("wird geleert ...", 114, weiss);
        pbc_rect(30, 150, 180, 18, weiss);
        pbc_fill_rect(32, 152, 176 * prozent / 100, 14, rot);
        snprintf(zeile, sizeof zeile, "%d %%", prozent);
        mitte12(zeile, 178, weiss);
        mitte12("Nicht abziehen!", 215, grau);
    }
    pbc_show();
}

int main(void) {
    pbc_init();
    pbc_leds_off();
    pbc_led_red(true);
    bild(0, false);
    for (uint32_t ab = 0; ab < FLASH_BYTES; ab += BLOCK) {
        uint32_t alt = save_and_disable_interrupts();
        flash_range_erase(ab, BLOCK);
        restore_interrupts(alt);
        if ((ab / BLOCK) % 4 == 3)
            bild((int)((uint64_t)(ab + BLOCK) * 100 / FLASH_BYTES), false);
    }
    pbc_led_red(false);
    pbc_led_green(true);
    bild(100, true);
    while (true)
        tight_loop_contents();
}
