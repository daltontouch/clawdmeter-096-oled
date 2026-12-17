// 128x64 monochrome UI for the Heltec LoRa32 V3's SSD1306.
//
// Replaces the shared LVGL ui.cpp + splash.cpp on this board (excluded via
// build_src_filter, the same way the sim env swaps out ble.cpp) — their
// fonts, panels and RGB565 art don't survive a 1-bit 128x64 panel. This file
// implements the ui.h API plus the splash_* calls main.cpp makes, and keeps
// the shared UI's behavior: pair / idle ("no data") / live usage views picked
// from BLE state + a 90 s data-freshness window, the daemon-fed clock, the
// whimsical status line, and the official Clawd animations (thresholded to
// 1-bit, picked by usage rate) on the splash.

#include "../../ui.h"
#include "../../splash.h"
#include "../../usage_rate.h"
#include "../../idle.h"
#include "../../splash_animations.h"
#include "oled.h"
#include "board.h"
#include <Arduino.h>
#include <time.h>

#define SCR_W  LCD_WIDTH
#define SCR_H  LCD_HEIGHT

// A full-frame I2C push is ~20 ms at 500 kHz; cap the redraw rate so the
// 5 ms main loop (and BLE) isn't starved.
#define MIN_DRAW_MS         40
#define DATA_FRESH_MS       90000   // matches ui.cpp: usage is "live" within this window
#define CONNECTED_DWELL_MS  5000
#define ANIM_MSG_MS         4000
#define SPLASH_LOOP_MS      8000    // how long each splash animation loops before moving on

// Palette entries darker than this render as "off" — that's the background
// plus Clawd's #141413 eyes, which are what make him readable in 1-bit.
#define LUMA_ON_THRESHOLD   48

// ---- UI state ----
static screen_t current_screen = SCREEN_SPLASH;
static bool     s_ble_connected = false;
static uint32_t connected_at_ms = 0;
static UsageData usage = {};
static bool     data_received = false;
static bool     data_ok = true;
static uint32_t last_data_ms = 0;
static int      view_state = -1;       // 0 pair / 1 idle / 2 usage

static long     clock_base_epoch = 0;
static uint32_t clock_base_ms = 0;
static int      clock_fmt = 24;
static int      clock_last_min = -1;
static char     clock_text[12] = "";

static bool     dirty = true;
static uint32_t last_draw_ms = 0;

// Status-line spinner + rotating words (ASCII / Latin-1 only: the SSD1306
// fonts can't draw the ✻-style glyphs the color UI uses).
static const char* const spinner_frames[] = { "\xC2\xB7", "+", "*", "+" };
#define SPINNER_COUNT 4
#define SPINNER_MS    180
static uint8_t  spinner_idx = 0;
static uint32_t spinner_ms = 0;

static const char* const anim_messages[] = {
    "Accomplishing", "Baking", "Booping", "Brewing", "Calculating",
    "Cerebrating", "Churning", "Clauding", "Cogitating", "Combobulating",
    "Computing", "Concocting", "Conjuring", "Considering", "Cooking",
    "Crafting", "Crunching", "Deciphering", "Divining", "Elucidating",
    "Enchanting", "Envisioning", "Finagling", "Forging", "Frolicking",
    "Generating", "Hatching", "Herding", "Honking", "Hustling",
    "Ideating", "Imagining", "Incubating", "Inferring", "Jiving",
    "Manifesting", "Marinating", "Meandering", "Moseying", "Mulling",
    "Musing", "Noodling", "Percolating", "Perusing", "Pondering",
    "Puttering", "Puzzling", "Reticulating", "Ruminating", "Scheming",
    "Schlepping", "Shimmying", "Simmering", "Smooshing", "Spelunking",
    "Spinning", "Stewing", "Sussing", "Synthesizing", "Thinking",
    "Tinkering", "Transmuting", "Unfurling", "Vibing", "Wandering",
    "Whirring", "Wibbling", "Wizarding", "Working", "Wrangling",
};
#define ANIM_MSG_COUNT (sizeof(anim_messages) / sizeof(anim_messages[0]))
static uint8_t  anim_msg_idx = 0;
static uint32_t anim_msg_start = 0;

// ---- Animation player ----
// Plays intro (0..loop_end), repeats loop_start..loop_end for loop_ms, then
// the outro to the last frame — every official animation starts and ends on
// the shared idle pose, so cutting to the next one there reads as seamless.
struct Player {
    const splash_anim_def_t* a;
    uint16_t frame;
    uint32_t frame_ms;
    uint32_t loop_started_ms;
    uint8_t  phase;      // 0 intro, 1 loop, 2 outro
    bool     done;
};
static Player splash_p = {};
static Player mini_p = {};

static void player_start(Player& p, const splash_anim_def_t* a, uint32_t now) {
    p.a = a;
    p.frame = 0;
    p.frame_ms = now;
    p.loop_started_ms = now;
    p.phase = 0;
    p.done = false;
}

// Returns true when the visible frame changed.
static bool player_step(Player& p, uint32_t now, uint32_t loop_ms) {
    if (!p.a || p.done) return false;
    if (now - p.frame_ms < p.a->holds[p.frame]) return false;
    p.frame_ms = now;

    const uint16_t prev = p.frame;
    const uint16_t last = p.a->frame_count - 1;
    switch (p.phase) {
    case 0:
        if (p.frame >= p.a->loop_end) {
            p.phase = 1;
            p.loop_started_ms = now;
            p.frame = p.a->loop_start;
        } else {
            p.frame++;
        }
        break;
    case 1:
        if (p.frame < p.a->loop_end) {
            p.frame++;
        } else if (now - p.loop_started_ms >= loop_ms) {
            p.phase = 2;
            if (p.a->loop_end < last) p.frame = p.a->loop_end + 1;
            else                      p.done = true;
        } else {
            p.frame = p.a->loop_start;
        }
        break;
    default:
        if (p.frame < last) p.frame++;
        else                p.done = true;
        break;
    }
    return p.frame != prev;
}

static const splash_anim_def_t* anim_by_name(const char* n) {
    for (int i = 0; i < SPLASH_ANIM_COUNT; i++) {
        if (strcmp(splash_anims[i].name, n) == 0) return &splash_anims[i];
    }
    return nullptr;
}

static uint8_t luma565(uint16_t c) {
    const uint32_t r = (c >> 11) << 3;
    const uint32_t g = ((c >> 5) & 0x3F) << 2;
    const uint32_t b = (c & 0x1F) << 3;
    return (uint8_t)((r * 3 + g * 6 + b) / 10);
}

// Draw one frame, integer-scaled to fit (bx, by, bw, bh) and centered.
static void draw_anim(const Player& p, int bx, int by, int bw, int bh) {
    if (!p.a) return;
    const splash_anim_def_t* a = p.a;
    int s = min(bw / a->w, bh / a->h);
    if (s < 1) s = 1;
    const int x0 = bx + (bw - a->w * s) / 2;
    const int y0 = by + (bh - a->h * s) / 2;

    uint32_t on_mask = 0;
    for (int i = 1; i < a->palette_count; i++) {
        if (luma565(a->palette[i]) >= LUMA_ON_THRESHOLD) on_mask |= 1u << i;
    }

    SSD1306Wire& d = oled_display();
    d.setColor(WHITE);
    const uint8_t* cells = a->frames + (size_t)p.frame * a->w * a->h;
    for (int y = 0; y < a->h; y++) {
        for (int x = 0; x < a->w; x++) {
            if (!((on_mask >> cells[y * a->w + x]) & 1)) continue;
            if (s == 1) d.setPixel(x0 + x, y0 + y);
            else        d.fillRect(x0 + x * s, y0 + y * s, s, s);
        }
    }
}

// ---- Splash API (subset of splash.h that main.cpp calls) ----

// Same usage-rate groups as the color splash (splash.cpp).
static const char* const GROUP_NAMES[4][4] = {
    { "magnifier", "walking", "pointing", "lurking" },        // idle
    { "crab walking", "waving", "trumpet", "basketball" },    // normal
    { "laptop", "dancing", "skateboard", "soccer" },          // active
    { "racing car", "cloud", "sailing scene", "jumping happy" }, // heavy
};
static uint8_t group_rotation[4] = {0};

void splash_pick_for_current_rate(void) {
    int g = usage_rate_group();
    if (g < 0 || g > 3) g = 0;
    const splash_anim_def_t* a = anim_by_name(GROUP_NAMES[g][group_rotation[g]]);
    group_rotation[g] = (group_rotation[g] + 1) % 4;
    if (!a) a = &splash_anims[0];
    player_start(splash_p, a, millis());
    Serial.printf("splash: -> %s\n", a->name);
    dirty = true;
}

bool splash_is_active(void) { return current_screen == SCREEN_SPLASH; }

void splash_next(void) {
    int idx = splash_p.a ? (int)(splash_p.a - splash_anims) : -1;
    player_start(splash_p, &splash_anims[(idx + 1) % SPLASH_ANIM_COUNT], millis());
    dirty = true;
}

void splash_tick(void) {
    if (current_screen != SCREEN_SPLASH) return;
    uint32_t now = millis();
    if (player_step(splash_p, now, SPLASH_LOOP_MS)) dirty = true;
    if (splash_p.done) splash_pick_for_current_rate();
}

void splash_mascot_tick(void) {}   // no corner mascot on a 64 px tall panel

// ---- Drawing ----

static void format_reset_short(int mins, char* buf, size_t len) {
    if (mins < 0)         snprintf(buf, len, "---");
    else if (mins < 60)   snprintf(buf, len, "%dm", mins);
    else if (mins < 1440) snprintf(buf, len, "%dh %dm", mins / 60, mins % 60);
    else                  snprintf(buf, len, "%dd %dh", mins / 1440, (mins % 1440) / 60);
}

// "<label> <pct>%" left, `right` right-aligned, progress bar underneath.
static void draw_usage_row(int y, const char* label, int pct, const char* right) {
    SSD1306Wire& d = oled_display();
    char left[24];
    snprintf(left, sizeof(left), "%s %d%%", label, pct);
    d.setFont(ArialMT_Plain_10);
    d.setTextAlignment(TEXT_ALIGN_LEFT);
    d.drawString(0, y, left);
    d.setTextAlignment(TEXT_ALIGN_RIGHT);
    d.drawString(SCR_W, y, right);
    d.drawProgressBar(0, y + 13, SCR_W - 1, 8, (uint8_t)constrain(pct, 0, 100));
}

// Bottom line: clock on the left (when the daemon sends one), spinner + word
// on the right, shortened until both fit.
static void draw_status_line(const char* word) {
    SSD1306Wire& d = oled_display();
    d.setFont(ArialMT_Plain_10);
    const int y = SCR_H - 13;

    int clock_w = 0;
    if (clock_text[0]) {
        d.setTextAlignment(TEXT_ALIGN_LEFT);
        d.drawString(0, y, clock_text);
        clock_w = d.getStringWidth(clock_text) + 6;
    }

    char buf[40];
    snprintf(buf, sizeof(buf), "%s %s...", spinner_frames[spinner_idx], word);
    if (clock_w + d.getStringWidth(buf) > SCR_W) {
        snprintf(buf, sizeof(buf), "%s %s", spinner_frames[spinner_idx], word);
    }
    if (clock_w + d.getStringWidth(buf) > SCR_W) {
        snprintf(buf, sizeof(buf), "%s", spinner_frames[spinner_idx]);
    }
    d.setTextAlignment(clock_w ? TEXT_ALIGN_RIGHT : TEXT_ALIGN_CENTER);
    d.drawString(clock_w ? SCR_W : SCR_W / 2, y, buf);
}

static void draw_live(void) {
    char right[24];
    const int s_pct = (int)(usage.session_pct + 0.5f);
    oled_display().setFont(ArialMT_Plain_10);   // getStringWidth below measures in this font

    if (usage.enterprise) {
        const char* pace = "Under pace";
        if (usage.session_pct > (float)usage.time_pct + 15.0f)      pace = "Over pace";
        else if (usage.session_pct > (float)usage.time_pct - 15.0f) pace = "On pace";
        draw_usage_row(0, "Spend", s_pct, pace);

        snprintf(right, sizeof(right), "Resets %s", usage.reset_date);
        if (oled_display().getStringWidth(right) > 60) {
            snprintf(right, sizeof(right), "%s", usage.reset_date);
        }
        draw_usage_row(24, "Period", usage.time_pct, right);
    } else {
        format_reset_short(usage.session_reset_mins, right, sizeof(right));
        draw_usage_row(0, "Current", s_pct, right);
        format_reset_short(usage.weekly_reset_mins, right, sizeof(right));
        draw_usage_row(24, "Weekly", (int)(usage.weekly_pct + 0.5f), right);
    }

    const char* word = (millis() - connected_at_ms < CONNECTED_DWELL_MS)
                       ? "Connected" : anim_messages[anim_msg_idx];
    draw_status_line(word);
}

static void draw_pair(void) {
    SSD1306Wire& d = oled_display();
    d.setTextAlignment(TEXT_ALIGN_CENTER);
    d.setFont(ArialMT_Plain_16);
    d.drawString(SCR_W / 2, 0, "Clawdmeter");
    d.setFont(ArialMT_Plain_10);
    d.drawString(SCR_W / 2, 20, "To pair: hold PRG 3 s,");
    d.drawString(SCR_W / 2, 32, "then release");
    draw_status_line("Waiting");
}

static void draw_idle(void) {
    // Sleepy Clawd on his cloud above the status line, like the color UI.
    draw_anim(mini_p, 0, 0, SCR_W, SCR_H - 14);
    draw_status_line((anim_msg_idx & 1) ? "No data" : "Listening");
}

static void render(void) {
    SSD1306Wire& d = oled_display();
    d.clear();
    d.setColor(WHITE);
    if (current_screen == SCREEN_SPLASH) draw_anim(splash_p, 0, 0, SCR_W, SCR_H);
    else if (view_state == 0)            draw_pair();
    else if (view_state == 1)            draw_idle();
    else                                 draw_live();
    d.display();
}

// ---- View state ----

static void update_view_state(void) {
    int v;
    if (!s_ble_connected) {
        v = 0;
    } else if (data_received && data_ok && (millis() - last_data_ms) < DATA_FRESH_MS) {
        v = 2;
    } else {
        v = 1;
    }
    if (v == view_state) return;
    view_state = v;
    if (v == 1) player_start(mini_p, anim_by_name("cloud"), millis());
    dirty = true;
}

static void update_clock(uint32_t now) {
    if (clock_base_epoch <= 0) return;
    time_t cur = (time_t)(clock_base_epoch + (now - clock_base_ms) / 1000);
    struct tm tmv;
    gmtime_r(&cur, &tmv);   // epoch is already local wall-clock
    if (tmv.tm_min == clock_last_min) return;
    clock_last_min = tmv.tm_min;
    if (clock_fmt == 12) {
        int h12 = tmv.tm_hour % 12;
        if (h12 == 0) h12 = 12;
        snprintf(clock_text, sizeof(clock_text), "%d:%02d %s", h12, tmv.tm_min,
                 tmv.tm_hour < 12 ? "AM" : "PM");
    } else {
        snprintf(clock_text, sizeof(clock_text), "%02d:%02d", tmv.tm_hour, tmv.tm_min);
    }
    dirty = true;
}

// ---- ui.h API ----

void ui_init(void) {
    anim_msg_start = millis();
    splash_pick_for_current_rate();
}

void ui_update(const UsageData* data) {
    if (!data->valid) return;
    data_ok = data->ok;
    dirty = true;
    if (!data->ok) return;          // "no data" beat → idle view, keep last numbers
    usage = *data;
    last_data_ms = millis();
    data_received = true;

    if (data->clock_epoch > 0) {
        clock_base_epoch = data->clock_epoch;
        clock_base_ms = last_data_ms;
        clock_fmt = data->clock_fmt;
        clock_last_min = -1;
    } else {
        clock_base_epoch = 0;
        clock_text[0] = '\0';
    }
}

void ui_tick_anim(void) {
    const uint32_t now = millis();

    if (current_screen == SCREEN_USAGE) {
        update_view_state();
        update_clock(now);
        if (view_state == 1 && player_step(mini_p, now, UINT32_MAX)) dirty = true;

        if (now - anim_msg_start >= ANIM_MSG_MS) {
            anim_msg_idx = (anim_msg_idx + 1) % ANIM_MSG_COUNT;
            anim_msg_start = now;
            dirty = true;
        }
        if (now - spinner_ms >= SPINNER_MS) {
            spinner_ms = now;
            spinner_idx = (spinner_idx + 1) % SPINNER_COUNT;
            dirty = true;
        }
    }

    // Panel is off while asleep; the wake fade-in marks nothing dirty, so
    // keep `dirty` set and redraw on the first awake tick.
    if (!dirty || idle_is_asleep() || now - last_draw_ms < MIN_DRAW_MS) return;
    last_draw_ms = now;
    dirty = false;
    render();
}

void ui_show_screen(screen_t screen) {
    if (screen == SCREEN_SPLASH && current_screen != SCREEN_SPLASH) {
        splash_pick_for_current_rate();
    }
    current_screen = screen;
    dirty = true;
}

void ui_toggle_splash(void) {
    ui_show_screen(current_screen == SCREEN_SPLASH ? SCREEN_USAGE : SCREEN_SPLASH);
}

screen_t ui_get_current_screen(void) { return current_screen; }

void ui_update_ble_status(ble_state_t state, const char* name, const char* mac) {
    (void)name; (void)mac;
    const bool was = s_ble_connected;
    s_ble_connected = (state == BLE_STATE_CONNECTED);
    if (s_ble_connected && !was) connected_at_ms = millis();
    update_view_state();
}

void ui_update_battery(int percent, bool charging) {
    (void)percent; (void)charging;   // no battery telemetry on this board
}
