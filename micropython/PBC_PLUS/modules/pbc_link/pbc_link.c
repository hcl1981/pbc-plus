// pbc_link — two PicoBoy Color Plus over the USB-C cable.
//
// The line itself is usblink.c: D+/D- of the USB port as a clocked
// half-duplex line, without any USB protocol. On top of it this module
// keeps ONE value per side in step: each device holds the bytes it
// last got from link.send(), and a 1 ms timer swaps them with the
// partner about 30 times a second, in the background. The Python
// program neither clocks nor waits.
//
// No fixed roles. Each side looks at the line every millisecond and
// serves a partner that knocks; a side that was not served for a
// while knocks itself. Whoever knocks first therefore stays the one
// that sets the pace, and takes over again by itself when the other
// one goes away. If both knock at the same moment, random pauses part
// them.
//
// While the link runs, the USB port belongs to it: TinyUSB is shut
// down (no REPL, no print over USB) and comes back with stop(), which
// also runs on every soft reset.
//
// Python side: the frozen module link.py (values as JSON).

#include <string.h>

#include "py/runtime.h"
#include "py/obj.h"
#include "py/mphal.h"

#include "pico/time.h"
#include "pico/unique_id.h"
#include "hardware/sync.h"
#include "hardware/resets.h"

// From TinyUSB and shared/tinyusb/mp_usbd.h. Declared here because their
// headers are not on the include path of a user module.
bool tud_deinit(uint8_t rhport);
void mp_usbd_init(void);

#include "usblink.h"

#define LINK_MAGIC      0xB7
#define LINK_MAX_DATA   56          // usblink carries 64 bytes slave -> master
#define FLAG_HAS_VALUE  0x01

#define TICK_US         1000
#define PERIOD_MS       33          // one exchange about every 33 ms
#define SERVED_SLACK_MS 25          // a served side waits this much longer before it knocks itself
#define READY_WAIT_US   1600        // the partner looks every TICK_US
#define ALIVE_MS        1000        // connected(): an exchange within the last second

typedef struct {
    uint8_t magic;
    uint8_t flags;
    uint8_t seq;                    // goes up with every send()
    uint8_t len;
    uint32_t id;                    // random, tells the two sides apart (first())
    uint8_t data[LINK_MAX_DATA];
} link_pkt_t;

#define PKT_HEAD 8

static bool running;
static repeating_timer_t timer;
static link_pkt_t out;              // what this side offers
static link_pkt_t in;               // the partner's last packet
static link_pkt_t rx;               // exchange buffer (timer only)
static bool in_valid;
static volatile uint32_t in_count;  // goes up when the partner's value changed
static uint32_t peer_id;
static uint32_t last_ok_ms;
static bool ever_ok;
static int countdown;
static uint32_t rnd_state = 0x2545f491u;
static uint32_t stat_ok, stat_fail;

static uint32_t rnd(void) {
    rnd_state ^= rnd_state << 13;
    rnd_state ^= rnd_state >> 17;
    rnd_state ^= rnd_state << 5;
    return rnd_state;
}

static bool alive(void) {
    return running && ever_ok && (uint32_t)(to_ms_since_boot(get_absolute_time()) - last_ok_ms) < ALIVE_MS;
}

// A packet of the partner arrived (timer context).
static void accept(int n) {
    if (n < PKT_HEAD || rx.magic != LINK_MAGIC || rx.len > LINK_MAX_DATA || n < PKT_HEAD + rx.len) {
        stat_fail++;
        return;
    }
    if (rx.id == out.id) {
        // Both drew the same number: draw again, the next exchange settles it.
        out.id = rnd() | 1u;
        return;
    }
    bool changed = !ever_ok || rx.id != peer_id || rx.seq != in.seq || rx.flags != in.flags;
    peer_id = rx.id;
    if (changed) {
        memcpy(&in, &rx, PKT_HEAD + rx.len);
        in_valid = true;
        in_count++;
    }
    last_ok_ms = to_ms_since_boot(get_absolute_time());
    ever_ok = true;
    stat_ok++;
}

static bool tick(repeating_timer_t *t) {
    (void)t;
    if (!running) {
        return true;
    }
    // The partner knocks: serve it.
    if (usblink_slave_request_pending()) {
        int n = usblink_slave_exchange(&rx, sizeof rx, &out, PKT_HEAD + out.len);
        if (n >= 0) {
            accept(n);
            countdown = PERIOD_MS + SERVED_SLACK_MS + (int)(rnd() % 16);
        } else if (n != -4) {
            stat_fail++;
        }
        return true;
    }
    if (--countdown > 0) {
        return true;
    }
    // Our turn to knock.
    if (!usblink_master_begin_attention()) {
        countdown = 1 + (int)(rnd() % 4);
        return true;
    }
    uint32_t t0 = time_us_32();
    bool ready;
    while (!(ready = usblink_master_slave_ready()) && time_us_32() - t0 < READY_WAIT_US) {
    }
    if (!ready) {
        // Nobody there (or both knocked): try again later, seldom while alone.
        usblink_master_abort();
        countdown = alive() ? 2 + (int)(rnd() % 6) : 20 + (int)(rnd() % 40);
        return true;
    }
    int n = usblink_master_finish_exchange(&out, PKT_HEAD + out.len, &rx, sizeof rx);
    if (n >= 0) {
        accept(n);
        countdown = PERIOD_MS;
    } else {
        stat_fail++;
        countdown = 2 + (int)(rnd() % 6);
    }
    return true;
}

// Also called on every soft reset (MICROPY_BOARD_START_SOFT_RESET).
void pbc_link_stop(void) {
    if (!running) {
        return;
    }
    running = false;
    cancel_repeating_timer(&timer);
    usblink_deinit();
    // Hand the port back in the state TinyUSB expects to find.
    reset_block(RESETS_RESET_USBCTRL_BITS);
    unreset_block_wait(RESETS_RESET_USBCTRL_BITS);
    mp_usbd_init();
}

static mp_obj_t pbc_link_start_(void) {
    if (running) {
        return mp_const_none;
    }
    // USB off: the port now carries the link.
    tud_deinit(0);

    // Seeded from the board's serial number as well: two devices switched on
    // together (or two emulators) would otherwise draw the same numbers.
    pico_unique_board_id_t uid;
    pico_get_unique_board_id(&uid);
    for (int i = 0; i < PICO_UNIQUE_BOARD_ID_SIZE_BYTES; i++) {
        rnd_state = (rnd_state ^ uid.id[i]) * 16777619u;
    }
    rnd_state ^= time_us_32() * 2654435761u;
    if (!rnd_state) {
        rnd_state = 1;
    }
    memset(&out, 0, sizeof out);
    out.magic = LINK_MAGIC;
    out.id = rnd() | 1u;
    out.seq = (uint8_t)rnd();
    memset(&in, 0, sizeof in);
    in_valid = false;
    in_count = 0;
    peer_id = 0;
    ever_ok = false;
    stat_ok = stat_fail = 0;
    countdown = 5 + (int)(rnd() % 40);

    usblink_init();
    running = true;
    if (!add_repeating_timer_us(-TICK_US, tick, NULL, &timer)) {
        pbc_link_stop();
        mp_raise_msg(&mp_type_RuntimeError, MP_ERROR_TEXT("no timer free for the link"));
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_0(pbc_link_start_obj, pbc_link_start_);

static mp_obj_t pbc_link_stop_(void) {
    pbc_link_stop();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_0(pbc_link_stop_obj, pbc_link_stop_);

static mp_obj_t pbc_link_active(void) {
    return mp_obj_new_bool(running);
}
static MP_DEFINE_CONST_FUN_OBJ_0(pbc_link_active_obj, pbc_link_active);

static mp_obj_t pbc_link_connected(void) {
    return mp_obj_new_bool(alive());
}
static MP_DEFINE_CONST_FUN_OBJ_0(pbc_link_connected_obj, pbc_link_connected);

// True on exactly one of the two connected devices.
static mp_obj_t pbc_link_first(void) {
    uint32_t save = save_and_disable_interrupts();
    bool f = alive() && out.id > peer_id;
    restore_interrupts(save);
    return mp_obj_new_bool(f);
}
static MP_DEFINE_CONST_FUN_OBJ_0(pbc_link_first_obj, pbc_link_first);

// put(bytes): the value this side offers from now on.
static mp_obj_t pbc_link_put(mp_obj_t data_in) {
    mp_buffer_info_t b;
    mp_get_buffer_raise(data_in, &b, MP_BUFFER_READ);
    if (b.len > LINK_MAX_DATA) {
        mp_raise_ValueError(MP_ERROR_TEXT("value too big for the link (56 bytes at most)"));
    }
    uint32_t save = save_and_disable_interrupts();
    memcpy(out.data, b.buf, b.len);
    out.len = (uint8_t)b.len;
    out.flags |= FLAG_HAS_VALUE;
    out.seq++;
    restore_interrupts(save);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(pbc_link_put_obj, pbc_link_put);

// take() -> (count, bytes or None). count changes when the value did.
static mp_obj_t pbc_link_take(void) {
    uint8_t buf[LINK_MAX_DATA];
    uint32_t save = save_and_disable_interrupts();
    uint32_t count = in_count;
    bool has = in_valid && (in.flags & FLAG_HAS_VALUE);
    size_t len = in.len;
    memcpy(buf, in.data, len);
    restore_interrupts(save);
    mp_obj_t items[2] = {
        mp_obj_new_int_from_uint(count),
        has ? mp_obj_new_bytes(buf, len) : mp_const_none,
    };
    return mp_obj_new_tuple(2, items);
}
static MP_DEFINE_CONST_FUN_OBJ_0(pbc_link_take_obj, pbc_link_take);

// stats() -> (exchanges ok, failed, line state, last usblink fail code)
static mp_obj_t pbc_link_stats(void) {
    mp_obj_t items[4] = {
        mp_obj_new_int_from_uint(stat_ok),
        mp_obj_new_int_from_uint(stat_fail),
        mp_obj_new_int_from_uint(usblink_line_state()),
        mp_obj_new_int(usblink_fail_code),
    };
    return mp_obj_new_tuple(4, items);
}
static MP_DEFINE_CONST_FUN_OBJ_0(pbc_link_stats_obj, pbc_link_stats);

static const mp_rom_map_elem_t pbc_link_globals_table[] = {
    { MP_ROM_QSTR(MP_QSTR___name__),  MP_ROM_QSTR(MP_QSTR_pbc_link) },
    { MP_ROM_QSTR(MP_QSTR_start),     MP_ROM_PTR(&pbc_link_start_obj) },
    { MP_ROM_QSTR(MP_QSTR_stop),      MP_ROM_PTR(&pbc_link_stop_obj) },
    { MP_ROM_QSTR(MP_QSTR_active),    MP_ROM_PTR(&pbc_link_active_obj) },
    { MP_ROM_QSTR(MP_QSTR_connected), MP_ROM_PTR(&pbc_link_connected_obj) },
    { MP_ROM_QSTR(MP_QSTR_first),     MP_ROM_PTR(&pbc_link_first_obj) },
    { MP_ROM_QSTR(MP_QSTR_put),       MP_ROM_PTR(&pbc_link_put_obj) },
    { MP_ROM_QSTR(MP_QSTR_take),      MP_ROM_PTR(&pbc_link_take_obj) },
    { MP_ROM_QSTR(MP_QSTR_stats),     MP_ROM_PTR(&pbc_link_stats_obj) },
    { MP_ROM_QSTR(MP_QSTR_MAX),       MP_ROM_INT(LINK_MAX_DATA) },
};
static MP_DEFINE_CONST_DICT(pbc_link_globals, pbc_link_globals_table);

const mp_obj_module_t pbc_link_user_cmodule = {
    .base = { &mp_type_module },
    .globals = (mp_obj_dict_t *)&pbc_link_globals,
};
MP_REGISTER_MODULE(MP_QSTR_pbc_link, pbc_link_user_cmodule);
