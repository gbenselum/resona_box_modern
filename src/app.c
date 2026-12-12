/*
 * Resona Stage UI — A from-scratch Box App built for the 1.7" (320x172) display.
 * Platform API v1 (resona/platform.h). Zero heap allocations, freestanding C11.
 * GPL-3.0 licensed.
 */
#include <resona/libc.h>
#include <resona/math.h>
#include <resona/platform.h>

#include "ui_gfx.h"
#include "ui_theme.h"
#include "ui_views.h"

#define PRESET_COUNT       50
#define MAX_EFFECTS        RESONA_CHAIN_MAX
#define MODEL_BANKS        3
#define MODEL_SLOTS        30
#define PICKER_MAX         32
#define TIMER_PRESET_PREV  1U
#define PRESET_PREVIEW_MS  320U
#define POPUP_MS           1500U
#define SAVED_MS           1400U
#define TOAST_MS           2200U
#define ERROR_MS           3200U
#define LOADING_DELAY_MS   700U
#define PEAK_HOLD_MS       650U
#define LED_FLASH_MS       320U
#define SPLASH_MS          1600U

/* Persistent app-owned settings (Global EQ Encoder 2 mapping) */
#define STORE_MAGIC        0x32555352U /* 'RSU2' */
typedef struct {
    uint32_t magic;
    uint8_t eq_map_valid;
    uint8_t eq_map_col; /* 1..6 */
    uint8_t pad[2];
} app_store_t;

enum {
    SET_GLOBAL_EQ = 0,
    SET_INPUT_GAIN,
    SET_BLUETOOTH,
    SET_BT_VOLUME,
    SET_USB_VOLUME,
    SET_MIDI_CH,
    SET_BLOCK_SIZE,
    SET_COUNT
};

static const char *const k_setting_names[SET_COUNT] = {
    "GLOBAL EQ", "INPUT GAIN", "BLUETOOTH",
    "BT VOLUME", "USB VOLUME", "MIDI CH", "BLOCK SIZE"
};

static const char *const k_engine_short[5] = {"GATE", "COMP", "AMP", "NAM", "CAB"};
static const uint8_t k_engine_max_params[5] = {2, 6, 7, 4, 3};
static const uint32_t k_forced_order[5] = {
    RESONA_ENGINE_GATE,
    RESONA_ENGINE_COMP,
    RESONA_ENGINE_NAM,
    RESONA_ENGINE_AMP,
    RESONA_ENGINE_CAB,
};

/* ---- Platform & framebuffer ---- */
static const resona_platform *P;
static ui_canvas_t g_cv;
static resona_device_info g_dev;

/* ---- Mirrors of platform state ---- */
static resona_chain_view g_chain;
static resona_program_info g_prog;
static resona_program_job g_job;
static uint32_t g_completed_job;
static uint32_t g_edit_job;
static int g_edit_select_after = -1;
static bool g_edit_keep_reorder;
static bool g_auto_order;
static bool g_order_failed;

static int g_volume = 80;
static int g_bypass = 0;
static uint32_t g_eq_on = 0;
static int8_t g_eq_bands[UI_EQ_BANDS];
static int8_t g_eq_level = 0;
static int g_preset_slot = -1;
static char g_preset_name[RESONA_PRESET_NAME + 1];

static uint32_t g_model_ids[MODEL_BANKS][MODEL_SLOTS];
static char g_model_names[MODEL_BANKS][MODEL_SLOTS][24];
static uint32_t g_model_count[MODEL_BANKS];

/* ---- Persistent app settings ---- */
static bool g_eq_map_valid = false;
static uint8_t g_eq_map_col = 0; /* 1..6 */

/* ---- UI Navigation & Mode State ---- */
static ui_view_t g_view = VIEW_HOME;
static uint8_t g_home_focus = HOME_FOCUS_PRESET;
static uint8_t g_sel_effect = 0;
static int g_rpk_tile = 0;
static bool g_editing = false;
static bool g_reorder = false;

static bool g_browse = false;
static bool g_save_mode = false;
static bool g_save_conflict = false;
static int g_preset_target = 0;
static int g_preview_pending = -1;
static int g_preview_slot = -1;
static bool g_preview_valid = false;

static editor_focus_t g_ed_focus = ED_FOCUS_PARAM;
static uint8_t g_ed_row = 0;
static uint8_t g_ed_page = 0;
static int g_model_cursor = -1;

static uint8_t g_eq_sel = 1; /* start on 100Hz band for immediate tweaking */
static uint8_t g_set_sel = 0;

/* Effect Picker */
typedef struct {
    uint32_t source;
    uint32_t entry;
    char name[18];
} picker_entry_t;
static picker_entry_t g_picker[PICKER_MAX];
static uint8_t g_picker_count = 0;
static uint8_t g_picker_sel = 0;
static int g_picker_cur = -1;

/* Custom RPK screen delegation */
static int8_t g_rpk_has_screen = -1;
static char g_rpk_probed_name[24];
static bool g_rpk_screen_open = false;
static int g_rpk_screen_drawn_fx = -1;

/* Overlays, timers, meters, LED */
static bool g_popup_on = false;
static bool g_popup_is_vol = false;
static char g_popup_title[28];
static char g_popup_val[20];
static int16_t g_popup_pm = -1;
static uint16_t g_popup_col = COL_CYAN;
static uint32_t g_popup_until = 0;

static bool g_saved_on = false;
static int g_saved_slot = -1;
static uint32_t g_saved_until = 0;

static const char *g_toast_title = NULL;
static const char *g_toast_msg = NULL;
static uint16_t g_toast_col = COL_RED;
static uint32_t g_toast_until = 0;

static const char *g_err_title = NULL;
static const char *g_err_detail = NULL;
static uint32_t g_err_until = 0;

static uint32_t g_loading_since = 0;
static uint32_t g_chain_poll_ms = 0;

static uint8_t g_in_lvl = 0, g_out_lvl = 0;
static uint8_t g_in_pk = 0, g_out_pk = 0;
static uint32_t g_in_pk_ms = 0, g_out_pk_ms = 0;
static bool g_meters_valid = false;
static ui_state_t g_last_home_state;

static uint32_t g_led_flash_until = 0;
static uint8_t g_led_flash_r = 0, g_led_flash_g = 255, g_led_flash_b = 128;
static uint32_t g_led_last_hash = 0xFFFFFFFFU;

static bool g_dirty = true;
static bool g_splash_active = false;
static uint32_t g_splash_start_ms = 0;
static int g_last_ble_pc_sent = -1;

/* ---- Helpers ---- */
static uint32_t now_ms(void) { return P->millis(); }

static int clamp_i(int v, int lo, int hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

static uint8_t step_u8(uint8_t cur, int delta, uint8_t count)
{
    return count == 0 ? 0 : (uint8_t)clamp_i((int)cur + delta, 0, (int)count - 1);
}

static uint8_t step_u8_wrap(uint8_t cur, int delta, uint8_t count)
{
    int m;
    if (count == 0) return 0;
    m = ((int)cur + delta) % (int)count;
    if (m < 0) m += (int)count;
    return (uint8_t)m;
}

static uint8_t fx_count(void)
{
    return (uint8_t)(g_chain.count < MAX_EFFECTS ? g_chain.count : MAX_EFFECTS);
}

static const resona_chain_effect *fx_at(uint8_t e)
{
    return e < fx_count() ? &g_chain.effects[e] : NULL;
}

static bool fx_is_builtin(uint8_t e)
{
    const resona_chain_effect *x = fx_at(e);
    return x && x->source == RESONA_CHAIN_BUILTIN &&
           x->engine >= RESONA_ENGINE_GATE && x->engine <= RESONA_ENGINE_CAB;
}

static bool fx_is_rpk(uint8_t e)
{
    const resona_chain_effect *x = fx_at(e);
    return x && x->source == RESONA_CHAIN_RPK;
}

static bool is_single_rpk(void)
{
    return fx_count() == 1 && fx_is_rpk(0);
}

static uint32_t fx_engine(uint8_t e)
{
    return fx_is_builtin(e) ? g_chain.effects[e].engine : RESONA_ENGINE_NONE;
}

static bool fx_enabled(uint8_t e)
{
    const resona_chain_effect *x = fx_at(e);
    return x && x->enabled != 0;
}

static int fx_model_bank(uint8_t e)
{
    uint32_t eng = fx_engine(e);
    return (eng >= RESONA_ENGINE_AMP && eng <= RESONA_ENGINE_CAB) ? (int)(eng - RESONA_ENGINE_AMP) : -1;
}

static uint8_t fx_variant_count(uint8_t e)
{
    return fx_engine(e) == RESONA_ENGINE_GATE ? 2 : 1;
}

static bool fx_has_selector(uint8_t e)
{
    return fx_model_bank(e) >= 0 || fx_variant_count(e) > 1;
}

static uint8_t fx_param_count(uint8_t e)
{
    const resona_chain_effect *x = fx_at(e);
    uint32_t n;
    if (!x) return 0;
    n = x->parameter_count;
    if (fx_is_builtin(e) && n > k_engine_max_params[x->engine - RESONA_ENGINE_GATE]) {
        n = k_engine_max_params[x->engine - RESONA_ENGINE_GATE];
    }
    return (uint8_t)(n < UI_MAX_ROWS ? n : UI_MAX_ROWS);
}

static const char *fx_short_name(uint8_t e)
{
    const resona_chain_effect *x = fx_at(e);
    if (!x) return "FX";
    if (fx_is_builtin(e)) return k_engine_short[x->engine - RESONA_ENGINE_GATE];
    return x->name[0] ? x->name : "RPK";
}

/* ---- Storage ---- */
static void store_save(void)
{
    app_store_t st;
    memset(&st, 0, sizeof(st));
    st.magic = STORE_MAGIC;
    st.eq_map_valid = g_eq_map_valid ? 1 : 0;
    st.eq_map_col = g_eq_map_col;
    (void)P->app_store_write(0, &st, sizeof(st));
}

static void store_load(void)
{
    app_store_t st;
    g_eq_map_valid = false;
    g_eq_map_col = 0;
    if (P->app_store_read(0, &st, sizeof(st)) != RESONA_OK || st.magic != STORE_MAGIC) {
        return;
    }
    if (st.eq_map_valid && st.eq_map_col >= 1 && st.eq_map_col <= 6) {
        g_eq_map_valid = true;
        g_eq_map_col = st.eq_map_col;
    }
}

/* ---- Feedback helpers ---- */
static void show_toast(const char *title, const char *msg, uint16_t accent)
{
    g_toast_title = title;
    g_toast_msg = msg;
    g_toast_col = accent;
    g_toast_until = now_ms() + TOAST_MS;
    g_dirty = true;
}

static void show_popup(const char *title, const char *val, int16_t pm, uint16_t accent, bool is_vol)
{
    snprintf(g_popup_title, sizeof(g_popup_title), "%s", title ? title : "");
    snprintf(g_popup_val, sizeof(g_popup_val), "%s", val ? val : "");
    g_popup_pm = pm;
    g_popup_col = accent;
    g_popup_is_vol = is_vol;
    g_popup_on = true;
    g_popup_until = now_ms() + POPUP_MS;
    g_dirty = true;
}

static void flash_led(uint8_t r, uint8_t g, uint8_t b)
{
    g_led_flash_r = r;
    g_led_flash_g = g;
    g_led_flash_b = b;
    g_led_flash_until = now_ms() + LED_FLASH_MS;
    g_led_last_hash = 0xFFFFFFFFU;
}

static void update_led(void)
{
    uint32_t t = now_ms();
    resona_rgb_config cfg;
    uint32_t hash;

    if (g_bypass) {
        cfg = resona_rgb_solid(255, 25, 45, 220);
        cfg.animation = RESONA_RGB_BLINK;
        cfg.period_ms = 420;
        cfg.red2 = 20;
        cfg.green2 = 0;
        cfg.blue2 = 5;
        hash = 0x1001U;
    } else if (g_led_flash_until && (int32_t)(t - g_led_flash_until) < 0) {
        cfg = resona_rgb_solid(g_led_flash_r, g_led_flash_g, g_led_flash_b, 255);
        hash = 0x2000U | ((uint32_t)g_led_flash_r << 16) | ((uint32_t)g_led_flash_g << 8) | g_led_flash_b;
    } else if (g_editing || g_browse || g_save_mode || g_reorder) {
        cfg = resona_rgb_solid(251, 180, 20, 200);
        hash = 0x3001U;
    } else if (g_view == VIEW_EDITOR) {
        uint32_t eng = fx_engine(g_sel_effect);
        switch (eng) {
        case RESONA_ENGINE_GATE: cfg = resona_rgb_solid(34, 197, 94, 200); break;
        case RESONA_ENGINE_COMP: cfg = resona_rgb_solid(59, 130, 246, 200); break;
        case RESONA_ENGINE_NAM:  cfg = resona_rgb_solid(244, 63, 94, 200); break;
        case RESONA_ENGINE_AMP:  cfg = resona_rgb_solid(245, 158, 11, 200); break;
        case RESONA_ENGINE_CAB:  cfg = resona_rgb_solid(168, 85, 247, 200); break;
        default:                 cfg = resona_rgb_solid(6, 182, 212, 200); break;
        }
        hash = 0x4000U | eng;
    } else {
        cfg = resona_rgb_solid(28, 190, 220, 140);
        hash = 0x5001U;
    }

    if (hash != g_led_last_hash) {
        g_led_last_hash = hash;
        if (P->rgb_set(&cfg) != RESONA_OK) {
            P->led_set(g_bypass ? RESONA_LED_BYPASS :
                       (g_editing || g_browse || g_save_mode) ? RESONA_LED_EDIT : RESONA_LED_HOVER);
        }
    }
}

/* ---- Platform Jobs & Sync ---- */
static bool job_running(void)
{
    resona_program_job j;
    memset(&j, 0, sizeof(j));
    j.version = 1;
    j.size = sizeof(j);
    if (P->program_job(&j) != RESONA_OK) return false;
    g_job = j;
    return (j.state >= RESONA_PROGRAM_QUEUED && j.state <= RESONA_PROGRAM_STARTING) || j.queued_id != 0;
}

static bool read_chain(resona_chain_view *out)
{
    memset(out, 0, sizeof(*out));
    out->version = 1;
    out->size = sizeof(*out);
    if (P->program_chain(out) != RESONA_OK) return false;
    if (out->count > MAX_EFFECTS) out->count = MAX_EFFECTS;
    return true;
}

static void scan_models(void)
{
    int n = P->entry_count();
    memset(g_model_count, 0, sizeof(g_model_count));
    for (int i = 0; i < n; ++i) {
        resona_entry_info en;
        uint32_t bank;
        if (P->entry_info((uint32_t)i, &en) != RESONA_OK) continue;
        bank = en.kind == RESONA_ENTRY_AMP ? 0U :
               en.kind == RESONA_ENTRY_NAM ? 1U :
               en.kind == RESONA_ENTRY_IR  ? 2U : MODEL_BANKS;
        if (bank < MODEL_BANKS && g_model_count[bank] < MODEL_SLOTS) {
            g_model_ids[bank][g_model_count[bank]] = en.id;
            strncpy(g_model_names[bank][g_model_count[bank]], en.name, 23);
            g_model_names[bank][g_model_count[bank]][23] = '\0';
            g_model_count[bank]++;
        }
    }
}

static void sync_platform(void)
{
    resona_program_info pi;
    resona_chain_view ch;
    int32_t iv;

    if (job_running()) return;

    memset(&pi, 0, sizeof(pi));
    pi.version = 1;
    pi.size = sizeof(pi);
    if (P->program_info(&pi) == RESONA_OK) {
        g_prog = pi;
    }
    if (read_chain(&ch)) {
        g_chain = ch;
    }

    if (g_sel_effect >= fx_count()) {
        g_sel_effect = fx_count() ? (uint8_t)(fx_count() - 1) : 0;
    }
    if (!is_single_rpk() && g_home_focus >= HOME_FOCUS_CHAIN0 + fx_count()) {
        g_home_focus = fx_count() ? (uint8_t)(HOME_FOCUS_CHAIN0 + fx_count() - 1) : HOME_FOCUS_PRESET;
        g_reorder = false;
    }
    if (g_view == VIEW_EDITOR && fx_count() == 0) {
        g_view = VIEW_HOME;
        g_editing = false;
    }

    if (P->setting_get(RESONA_SETTING_VOLUME, &iv) == RESONA_OK) g_volume = iv;
    if (P->setting_get(RESONA_SETTING_BYPASS, &iv) == RESONA_OK) g_bypass = iv;
    (void)P->global_eq_get(&g_eq_on, g_eq_bands, &g_eq_level);

    g_preset_slot = g_prog.active_preset;
    memcpy(g_preset_name, g_prog.name, sizeof(g_preset_name));
    g_preset_name[RESONA_PRESET_NAME] = '\0';
}

/* ---- Global EQ Remote Bridge (RESONA//DECK SysEx over USB/BLE/UART MIDI) ----
 * Protocol v1 (7-bit MIDI safe, non-commercial mfr ID 0x7D, tag 'R','E'):
 *   GEQ_GET   (7B):  F0 7D 52 45 01 01 F7
 *   GEQ_STATE (14B): F0 7D 52 45 01 02 <en> <b0+64>..<b4+64> <lvl+64> F7
 *   GEQ_SET   (15B): F0 7D 52 45 01 03 <en> <b0+64>..<b4+64> <lvl+64> <persist> F7
 */
#define GEQ_SYSEX_MFR   0x7DU
#define GEQ_SYSEX_TAG0  0x52U /* 'R' */
#define GEQ_SYSEX_TAG1  0x45U /* 'E' */
#define GEQ_SYSEX_VER   0x01U
#define GEQ_OP_GET      0x01U
#define GEQ_OP_STATE    0x02U
#define GEQ_OP_SET      0x03U

static void geq_log_state(uint32_t enabled, const int8_t bands[5], int8_t level)
{
    char line[64];
    snprintf(line, sizeof(line), "GEQ en=%u b=%d,%d,%d,%d,%d lvl=%d",
             (unsigned)(enabled ? 1U : 0U),
             (int)bands[0], (int)bands[1], (int)bands[2],
             (int)bands[3], (int)bands[4], (int)level);
    P->log(line);
}

static void geq_build_state_sysex(uint8_t out[14], uint32_t enabled,
                                  const int8_t bands[5], int8_t level)
{
    out[0]  = 0xF0U;
    out[1]  = GEQ_SYSEX_MFR;
    out[2]  = GEQ_SYSEX_TAG0;
    out[3]  = GEQ_SYSEX_TAG1;
    out[4]  = GEQ_SYSEX_VER;
    out[5]  = GEQ_OP_STATE;
    out[6]  = (uint8_t)(enabled ? 1U : 0U);
    out[7]  = (uint8_t)(((int)bands[0] + 64) & 0x7F);
    out[8]  = (uint8_t)(((int)bands[1] + 64) & 0x7F);
    out[9]  = (uint8_t)(((int)bands[2] + 64) & 0x7F);
    out[10] = (uint8_t)(((int)bands[3] + 64) & 0x7F);
    out[11] = (uint8_t)(((int)bands[4] + 64) & 0x7F);
    out[12] = (uint8_t)(((int)level + 64) & 0x7F);
    out[13] = 0xF7U;
}

static void geq_send_state_port(uint32_t port, uint32_t enabled,
                                const int8_t bands[5], int8_t level)
{
    uint8_t msg[14];
    geq_build_state_sysex(msg, enabled, bands, level);
    (void)P->midi_send(port, msg, (uint32_t)sizeof(msg));
}

static void geq_broadcast_state(uint32_t enabled, const int8_t bands[5], int8_t level)
{
    uint8_t msg[14];
    geq_build_state_sysex(msg, enabled, bands, level);
    (void)P->midi_send(RESONA_MIDI_USB, msg, (uint32_t)sizeof(msg));
    (void)P->midi_send(RESONA_MIDI_BLE, msg, (uint32_t)sizeof(msg));
}

static void apply_global_eq(uint32_t persist)
{
    if (P->global_eq_set(g_eq_on, g_eq_bands, g_eq_level, persist) == RESONA_OK) {
        geq_log_state(g_eq_on, g_eq_bands, g_eq_level);
        geq_broadcast_state(g_eq_on, g_eq_bands, g_eq_level);
    }
}

static void handle_midi_geq(uint32_t port, const uint8_t *data, uint32_t len)
{
    if (!data || len < 7U) return;
    if (data[0] != 0xF0U || data[len - 1U] != 0xF7U) return;
    if (data[1] != GEQ_SYSEX_MFR || data[2] != GEQ_SYSEX_TAG0 ||
        data[3] != GEQ_SYSEX_TAG1 || data[4] != GEQ_SYSEX_VER) {
        return;
    }

    if (data[5] == GEQ_OP_GET && len == 7U) {
        uint32_t enabled = 0;
        int8_t bands[5] = {0, 0, 0, 0, 0};
        int8_t level = 0;
        if (P->global_eq_get(&enabled, bands, &level) == RESONA_OK) {
            geq_send_state_port(port, enabled, bands, level);
        }
        return;
    }

    if (data[5] == GEQ_OP_SET && len == 15U) {
        uint32_t enabled;
        int8_t bands[5];
        int8_t level;
        uint32_t persist;
        uint32_t i;

        for (i = 6U; i <= 13U; ++i) {
            if (data[i] & 0x80U) return;
        }
        enabled = data[6];
        for (i = 0U; i < 5U; ++i) {
            bands[i] = (int8_t)((int)data[7U + i] - 64);
        }
        level = (int8_t)((int)data[12] - 64);
        persist = data[13];

        if (!resona_global_eq_valid(enabled, bands, level, persist)) return;

        if (P->global_eq_set(enabled, bands, level, persist) == RESONA_OK) {
            (void)P->global_eq_get(&enabled, bands, &level);
            g_eq_on = enabled;
            memcpy(g_eq_bands, bands, sizeof(g_eq_bands));
            g_eq_level = level;
            g_dirty = true;
            geq_log_state(enabled, bands, level);
            geq_send_state_port(port, enabled, bands, level);
        }
    }
}

/* ---- Two-Way BLE-MIDI Preset & Bypass Sync (PC 0..49, CC 120 query, CC 102 enable) ---- */
static uint8_t ble_midi_tx_channel(void)
{
    int32_t v = 0;
    if (P->setting_get(RESONA_SETTING_MIDI_CHANNEL, &v) == RESONA_OK && v >= 1 && v <= 16) {
        return (uint8_t)(v - 1);
    }
    return 0U; /* OMNI -> transmit on MIDI channel 1 (0-based 0) */
}

static bool ble_midi_rx_channel_match(uint8_t ch)
{
    int32_t v = 0;
    if (P->setting_get(RESONA_SETTING_MIDI_CHANNEL, &v) == RESONA_OK && v >= 1 && v <= 16) {
        return ch == (uint8_t)(v - 1);
    }
    return true; /* OMNI */
}

static void ble_send_preset_slot(int slot, bool force)
{
    if (slot < 0 || slot >= PRESET_COUNT) return;
    if (!force && slot == g_last_ble_pc_sent) return;
    g_last_ble_pc_sent = slot;
    {
        /* Send both Bass Delights BLE SysEx (reliable over BLE-MIDI) and standard PC */
        uint8_t syx[8] = { 0xF0U, 0x7DU, 0x52U, 0x45U, 0x02U, 0x02U, (uint8_t)slot, 0xF7U };
        uint8_t msg[2] = { (uint8_t)(0xC0U | ble_midi_tx_channel()), (uint8_t)slot };
        (void)P->midi_send(RESONA_MIDI_BLE, syx, (uint32_t)sizeof(syx));
        (void)P->midi_send(RESONA_MIDI_BLE, msg, (uint32_t)sizeof(msg));
    }
}

static void ble_send_active_preset(bool force)
{
    ble_send_preset_slot(g_preset_slot, force);
}

static int find_model_pos(uint8_t e)
{
    int bank = fx_model_bank(e);
    const resona_chain_effect *x = fx_at(e);
    if (bank < 0 || !x || x->model < 0) return -1;
    for (uint32_t i = 0; i < g_model_count[bank]; ++i) {
        if (RESONA_ENTRY_INDEX(g_model_ids[bank][i]) == (uint32_t)x->model) {
            return (int)i;
        }
    }
    return -1;
}

static void sync_input_policy(void)
{
    /* Only enable double-click on Home Preset badge so all other clicks fire with 0 ms lag! */
    uint32_t e1_flags = (g_view == VIEW_HOME && g_home_focus == HOME_FOCUS_PRESET &&
                         !g_browse && !g_save_mode)
                        ? RESONA_INPUT_DOUBLE : 0U;
    P->input_config(RESONA_INPUT_CUSTOMIZE, 0U);
    P->input_config(RESONA_INPUT_SELECTOR, e1_flags);
}

/* ---- Parameter formatting & editing ---- */
static bool param_norm_get(uint8_t e, uint8_t i, float *norm)
{
    resona_effect_param q;
    float v, span, n;
    memset(&q, 0, sizeof(q));
    if (P->program_effect_param_info(e, i, &q) != RESONA_OK ||
        P->program_effect_param_get(e, i, &v) != RESONA_OK) {
        return false;
    }
    span = q.max - q.min;
    n = span > 0.0f ? (v - q.min) / span : 0.0f;
    *norm = n < 0.0f ? 0.0f : (n > 1.0f ? 1.0f : n);
    return true;
}

static void param_norm_set(uint8_t e, uint8_t i, float norm)
{
    resona_effect_param q;
    memset(&q, 0, sizeof(q));
    if (P->program_effect_param_info(e, i, &q) != RESONA_OK) return;
    if (norm < 0.0f) norm = 0.0f;
    if (norm > 1.0f) norm = 1.0f;
    (void)P->program_effect_param_set(e, i, q.min + norm * (q.max - q.min));
}

static uint8_t param_pct(uint8_t e, uint8_t i)
{
    float n = 0.0f;
    (void)param_norm_get(e, i, &n);
    return (uint8_t)clamp_i((int)(n * 100.0f + 0.5f), 0, 100);
}

static int cab_lvl_tenths(uint8_t e)
{
    float n = 0.5f;
    (void)param_norm_get(e, 2, &n);
    return (int)(n * 240.0f + 0.5f) - 120;
}

static void fmt_db_tenths(char out[16], int tenths)
{
    unsigned mag = (unsigned)(tenths < 0 ? -tenths : tenths);
    snprintf(out, 16, "%s%u.%u DB", tenths < 0 ? "-" : "", mag / 10U, mag % 10U);
}

static void fmt_ir_freq(char out[16], uint8_t param, uint8_t raw)
{
    float lo = param == 0 ? 20.0f : 2000.0f;
    float hi = param == 0 ? 500.0f : 20000.0f;
    float f = resona_expf(resona_logf(lo) + ((float)raw / 100.0f) * (resona_logf(hi) - resona_logf(lo)));
    unsigned hz = (unsigned)(f + 0.5f);
    if (hz >= 10000U) {
        unsigned tk = (hz + 50U) / 100U;
        if (tk % 10U == 0) snprintf(out, 16, "%u KHZ", tk / 10U);
        else snprintf(out, 16, "%u.%u KHZ", tk / 10U, tk % 10U);
    } else {
        snprintf(out, 16, "%u HZ", hz);
    }
}

static void fmt_pack_val(char out[16], const resona_effect_param *pi, float v)
{
    int tenths;
    const char *sign;
    if (pi->flags & RESONA_PARAM_TOGGLE) {
        snprintf(out, 16, "%s", v > pi->min ? "ON" : "OFF");
        return;
    }
    if (pi->flags & RESONA_PARAM_CHOICE) {
        snprintf(out, 16, "%d", (int)v);
        return;
    }
    tenths = (int)(v * 10.0f + (v >= 0.0f ? 0.5f : -0.5f));
    sign = tenths < 0 ? "-" : "";
    if (tenths < 0) tenths = -tenths;
    if (tenths % 10 == 0 || tenths >= 10000) {
        snprintf(out, 16, "%s%d%s%s", sign, tenths / 10, pi->unit[0] ? " " : "", pi->unit);
    } else {
        snprintf(out, 16, "%s%d.%d%s%s", sign, tenths / 10, tenths % 10, pi->unit[0] ? " " : "", pi->unit);
    }
}

static bool effect_is_mapped(void)
{
    return !g_eq_map_valid &&
           g_prog.encoder_parameter != RESONA_PROGRAM_NO_PARAMETER &&
           g_prog.encoder_effect < fx_count();
}

static bool param_is_mapped(uint8_t e, uint32_t idx)
{
    return effect_is_mapped() && g_prog.encoder_effect == e && g_prog.encoder_parameter == idx;
}

static resona_effect_param g_param_info_buf[UI_MAX_ROWS];

static uint8_t build_fx_rows(uint8_t e, ui_row_t rows[UI_MAX_ROWS], char vals[UI_MAX_ROWS][16])
{
    uint8_t n = fx_param_count(e);
    uint32_t eng = fx_engine(e);
    uint8_t p[6];

    memset(rows, 0, sizeof(ui_row_t) * UI_MAX_ROWS);

    if (!fx_is_builtin(e)) {
        uint8_t shown = 0;
        for (uint8_t i = 0; i < n; ++i, ++shown) {
            float v = 0.0f, span;
            memset(&g_param_info_buf[i], 0, sizeof(g_param_info_buf[i]));
            if (P->program_effect_param_info(e, i, &g_param_info_buf[i]) != RESONA_OK) break;
            g_param_info_buf[i].name[sizeof(g_param_info_buf[i].name) - 1] = '\0';
            g_param_info_buf[i].unit[sizeof(g_param_info_buf[i].unit) - 1] = '\0';
            (void)P->program_effect_param_get(e, i, &v);
            fmt_pack_val(vals[i], &g_param_info_buf[i], v);
            span = g_param_info_buf[i].max - g_param_info_buf[i].min;
            rows[i].label = g_param_info_buf[i].name;
            rows[i].value = vals[i];
            rows[i].permille = span > 0.0f ? (int16_t)clamp_i((int)(((v - g_param_info_buf[i].min) / span) * 1000.0f + 0.5f), 0, 1000) : 0;
            rows[i].is_mutable = true;
            rows[i].is_mapped = param_is_mapped(e, i);
        }
        return shown;
    }

    if (eng == RESONA_ENGINE_AMP) {
        for (uint8_t i = 0; i < n; ++i) {
            float norm = 0.0f;
            memset(&g_param_info_buf[i], 0, sizeof(g_param_info_buf[i]));
            if (P->program_effect_param_info(e, i, &g_param_info_buf[i]) != RESONA_OK ||
                P->program_effect_param_get(e, i, &norm) != RESONA_OK) {
                return i;
            }
            g_param_info_buf[i].name[sizeof(g_param_info_buf[i].name) - 1] = '\0';
            g_param_info_buf[i].unit[sizeof(g_param_info_buf[i].unit) - 1] = '\0';
            uint8_t pct = (uint8_t)clamp_i((int)(norm * 100.0f + 0.5f), 0, 100);
            if (strcmp(g_param_info_buf[i].unit, "dB") == 0) {
                fmt_db_tenths(vals[i], ((int)pct - 50) * 2);
            } else if (strcmp(g_param_info_buf[i].name, "LEVEL") == 0) {
                snprintf(vals[i], 16, "%u", (unsigned)pct);
            } else {
                snprintf(vals[i], 16, "%u.%u", (unsigned)pct / 10U, (unsigned)pct % 10U);
            }
            rows[i].label = g_param_info_buf[i].name;
            rows[i].value = vals[i];
            rows[i].permille = (int16_t)(pct * 10);
            rows[i].is_mutable = true;
            rows[i].is_mapped = param_is_mapped(e, i);
        }
        return n;
    }

    for (uint8_t i = 0; i < n && i < 6; ++i) {
        p[i] = param_pct(e, i);
        rows[i].permille = (int16_t)(p[i] * 10);
        rows[i].is_mutable = true;
        rows[i].is_mapped = param_is_mapped(e, i);
        rows[i].value = vals[i];
    }

    switch (eng) {
    case RESONA_ENGINE_GATE:
        if (n < 2) return 0;
        if (g_chain.effects[e].variant == 1U) {
            fmt_db_tenths(vals[0], -60 + (int)p[0] * 120 / 100);
            snprintf(vals[1], 16, "%u MS", (unsigned)(20U + (uint32_t)p[1] * 280U / 100U));
            rows[0].label = "SENSITIVITY";
        } else {
            snprintf(vals[0], 16, "%d DB", -100 + (int)p[0]);
            snprintf(vals[1], 16, "%u MS", (unsigned)(5U + (uint32_t)p[1] * 95U / 100U));
            rows[0].label = "THRESHOLD";
        }
        rows[1].label = "RELEASE";
        return 2;
    case RESONA_ENGINE_COMP:
        if (n < 6) return 0;
        fmt_db_tenths(vals[0], -600 + (int)p[0] * 6);
        {
            int rt = 10 + (int)p[1] * 190 / 100;
            snprintf(vals[1], 16, "%d.%d:1", rt / 10, rt % 10);
        }
        fmt_db_tenths(vals[2], (int)p[2] * 240 / 100);
        snprintf(vals[3], 16, "%u MS", (unsigned)p[3] * 200U / 100U);
        snprintf(vals[4], 16, "%u MS", (unsigned)p[4] * 1000U / 100U);
        fmt_db_tenths(vals[5], -240 + (int)p[5] * 48 / 10);
        rows[0].label = "THRESHOLD";
        rows[1].label = "RATIO";
        rows[2].label = "KNEE";
        rows[3].label = "ATTACK";
        rows[4].label = "RELEASE";
        rows[5].label = "MAKEUP";
        return 6;
    case RESONA_ENGINE_NAM:
        if (n < 4) return 0;
        fmt_db_tenths(vals[0], ((int)p[0] - 50) * 2);
        snprintf(vals[1], 16, "%u.%u", (unsigned)p[1] / 10U, (unsigned)p[1] % 10U);
        snprintf(vals[2], 16, "%u.%u", (unsigned)p[2] / 10U, (unsigned)p[2] % 10U);
        snprintf(vals[3], 16, "%u.%u", (unsigned)p[3] / 10U, (unsigned)p[3] % 10U);
        rows[0].label = "LEVEL";
        rows[1].label = "BASS";
        rows[2].label = "MID";
        rows[3].label = "TREBLE";
        return 4;
    case RESONA_ENGINE_CAB:
        if (n < 3) return 0;
        fmt_ir_freq(vals[0], 0, p[0]);
        fmt_ir_freq(vals[1], 1, p[1]);
        fmt_db_tenths(vals[2], cab_lvl_tenths(e));
        rows[0].label = "LOW CUT";
        rows[1].label = "HIGH CUT";
        rows[2].label = "LEVEL";
        return 3;
    default:
        return 0;
    }
}

static void nudge_param(uint8_t e, uint32_t idx, int delta)
{
    uint32_t eng = fx_engine(e);
    if (delta == 0 || e >= fx_count()) return;

    if (!fx_is_builtin(e)) {
        resona_effect_param q;
        float v, step;
        memset(&q, 0, sizeof(q));
        if (P->program_effect_param_info(e, idx, &q) != RESONA_OK ||
            P->program_effect_param_get(e, idx, &v) != RESONA_OK) {
            return;
        }
        if (q.flags & RESONA_PARAM_TOGGLE) step = q.max - q.min;
        else if (q.flags & RESONA_PARAM_CHOICE) step = 1.0f;
        else if ((q.flags & RESONA_PARAM_STEPPED) && q.step > 0.0f) step = q.step;
        else step = (q.max - q.min) / 100.0f;
        v += step * (float)delta;
        if (v < q.min) v = q.min;
        if (v > q.max) v = q.max;
        (void)P->program_effect_param_set(e, idx, v);
        g_dirty = true;
        return;
    }

    if (idx >= fx_param_count(e)) return;
    if (eng == RESONA_ENGINE_CAB && idx == 2) {
        int steps = (cab_lvl_tenths(e) + 120 + (delta < 0 ? 4 : 0)) / 5;
        int val = clamp_i(steps + delta, 0, 48) * 5 - 120;
        param_norm_set(e, (uint8_t)idx, (float)(val + 120) / 240.0f);
    } else {
        int val = clamp_i((int)param_pct(e, (uint8_t)idx) + delta, 0, 100);
        param_norm_set(e, (uint8_t)idx, (float)val / 100.0f);
    }
    g_dirty = true;
}

/* ---- Presets & Chain Jobs ---- */
static int submit_program(uint32_t action, uint32_t slot)
{
    int id = P->program_submit(action, slot, NULL, 0);
    if (id <= 0) {
        show_toast("PRESET", resona_error_string(id), COL_RED);
        return -1;
    }
    g_job.id = (uint32_t)id;
    g_job.action = action;
    g_job.preset = slot;
    g_job.state = RESONA_PROGRAM_QUEUED;
    g_dirty = true;
    return 0;
}

static bool submit_edit(uint32_t op, uint32_t effect, uint32_t to, uint32_t source, uint32_t entry, int select_after)
{
    resona_chain_edit ed;
    int id;
    if (g_edit_job || job_running()) {
        if (!g_auto_order) show_toast("CHAIN", "BUSY - WAIT", COL_AMBER);
        return false;
    }
    memset(&ed, 0, sizeof(ed));
    ed.version = 1;
    ed.size = sizeof(ed);
    ed.op = op;
    ed.effect = effect;
    ed.to = to;
    ed.source = source;
    ed.entry = entry;
    id = P->program_edit(&ed);
    if (id <= 0) {
        if (!g_auto_order) {
            show_toast("CHAIN", id == RESONA_ERR_UNSUPPORTED ? "NOT SUPPORTED" : resona_error_string(id), COL_RED);
        }
        return false;
    }
    g_edit_job = (uint32_t)id;
    g_edit_select_after = select_after;
    g_edit_keep_reorder = (op == RESONA_CHAIN_MOVE) && !g_auto_order;
    g_job.id = (uint32_t)id;
    g_job.action = RESONA_PROGRAM_EDIT;
    g_job.state = RESONA_PROGRAM_QUEUED;
    g_dirty = true;
    return true;
}

/* Enforce fixed factory chain order: GATE -> COMP -> NAM -> AMP -> CAB. */
static void enforce_chain_order(void)
{
    if (g_order_failed || g_edit_job || g_browse || job_running()) return;
    if (fx_count() != 5 || is_single_rpk()) return;

    for (uint8_t i = 0; i < 5; ++i) {
        if (fx_engine(i) == k_forced_order[i]) continue;
        for (uint8_t from = (uint8_t)(i + 1); from < 5; ++from) {
            if (fx_engine(from) == k_forced_order[i]) {
                g_auto_order = true;
                if (!submit_edit(RESONA_CHAIN_MOVE, from, i, 0, 0, -1)) {
                    g_auto_order = false;
                    g_order_failed = true;
                }
                return;
            }
        }
        return;
    }
}

static void show_saved_banner(int slot)
{
    g_saved_on = true;
    g_saved_slot = slot;
    g_saved_until = now_ms() + SAVED_MS;
    flash_led(52, 211, 153);
    g_dirty = true;
}

static void poll_job_completion(void)
{
    resona_program_job j;
    memset(&j, 0, sizeof(j));
    j.version = 1;
    j.size = sizeof(j);
    if (P->program_job(&j) != RESONA_OK) return;
    g_job = j;

    if (j.id != g_completed_job && j.state >= RESONA_PROGRAM_COMPLETE && !j.queued_id) {
        bool was_edit = (g_edit_job != 0 && j.id == g_edit_job);
        bool was_auto = was_edit && g_auto_order;
        g_completed_job = j.id;
        g_rpk_has_screen = -1;

        if (was_edit && j.result && j.state != RESONA_PROGRAM_CANCELLED) {
            if (was_auto) {
                g_order_failed = true;
            } else {
                show_toast("CHAIN", resona_error_string(j.result), COL_RED);
            }
            g_reorder = false;
        } else if (j.result && j.state != RESONA_PROGRAM_CANCELLED) {
            g_err_title = j.result == RESONA_ERR_FULL ? "STORAGE FULL" :
                          j.result == RESONA_ERR_BUDGET ? "CPU LIMIT" :
                          j.result == RESONA_ERR_NO_MEMORY ? "LOW MEMORY" : "LOAD FAILED";
            g_err_detail = resona_error_string(j.result);
            g_err_until = now_ms() + ERROR_MS;
        } else if (j.result == 0) {
            sync_platform();
            if (was_edit) {
                if (!was_auto && g_edit_select_after >= 0) {
                    int n = (int)fx_count();
                    int to = g_edit_select_after < n ? g_edit_select_after : n - 1;
                    if (to >= 0) {
                        g_sel_effect = (uint8_t)to;
                        g_home_focus = (uint8_t)(HOME_FOCUS_CHAIN0 + to);
                    }
                    g_reorder = g_edit_keep_reorder && g_reorder;
                    g_rpk_tile = 0;
                }
            } else if (j.action == RESONA_PROGRAM_PREVIEW) {
                g_preview_slot = (int)j.preset;
                g_preview_valid = true;
            } else {
                g_preset_target = g_preset_slot >= 0 ? g_preset_slot : 0;
                g_preview_slot = g_preset_slot;
                g_preview_valid = g_preset_slot >= 0;
                if (j.action == RESONA_PROGRAM_SAVE) {
                    show_saved_banner((int)j.preset);
                }
                ble_send_active_preset(false);
            }
            if (!was_auto) g_order_failed = false;
        }
        if (was_edit) {
            g_edit_job = 0;
            g_edit_select_after = -1;
            g_edit_keep_reorder = false;
            g_auto_order = false;
        }
        if (j.result == 0) {
            enforce_chain_order();
        }
        g_dirty = true;
    }
}

static bool preset_slot_used(int slot)
{
    resona_preset_info pi;
    return slot >= 0 && slot < PRESET_COUNT &&
           P->preset_info((uint32_t)slot, &pi) == RESONA_OK && pi.used;
}

static void cancel_preview_timer(void)
{
    g_preview_pending = -1;
    P->timer_stop(TIMER_PRESET_PREV);
}

static void go_home(void)
{
    if (g_view == VIEW_GLOBAL_EQ) {
        apply_global_eq(1);
    }
    cancel_preview_timer();
    if (g_browse && g_preview_valid && g_preview_slot != g_preset_slot && g_preset_slot >= 0) {
        (void)submit_program(RESONA_PROGRAM_PREVIEW, (uint32_t)g_preset_slot);
    }
    g_view = VIEW_HOME;
    g_rpk_screen_open = false;
    g_editing = false;
    g_reorder = false;
    g_browse = false;
    g_save_mode = false;
    g_save_conflict = false;
    g_preset_target = g_preset_slot >= 0 ? g_preset_slot : 0;
    g_model_cursor = -1;
    g_popup_on = false;
    g_dirty = true;
}

/* ---- Effect Picker ---- */
static void clean_pack_name(char *out, size_t cap, const char *name)
{
    const char *s = name, *end;
    size_t n = 0;
    while (*s >= '0' && *s <= '9') ++s;
    if (s != name && (*s == '_' || *s == '-' || *s == ' ')) ++s; else s = name;
    end = s + strlen(s);
    for (const char *d = end; d > s; --d) {
        if (d[-1] == '.') { end = d - 1; break; }
    }
    if (end == s) { s = name; end = name + strlen(name); }
    for (; s < end && n + 1 < cap; ++s) out[n++] = (*s == '_') ? ' ' : *s;
    out[n] = '\0';
}

static bool ci_equal(const char *a, const char *b)
{
    for (; *a && *b; ++a, ++b) {
        char x = (*a >= 'a' && *a <= 'z') ? (char)(*a - 32) : *a;
        char y = (*b >= 'a' && *b <= 'z') ? (char)(*b - 32) : *b;
        if (x != y) return false;
    }
    return *a == *b;
}

static void open_picker(void)
{
    int n = P->entry_count();
    memset(g_picker, 0, sizeof(g_picker));
    g_picker[0].source = RESONA_CHAIN_BUILTIN;
    snprintf(g_picker[0].name, sizeof(g_picker[0].name), "FACTORY CHAIN");
    g_picker_count = 1;

    for (int i = 0; i < n && g_picker_count < PICKER_MAX; ++i) {
        resona_entry_info en;
        if (P->entry_info((uint32_t)i, &en) != RESONA_OK || en.kind != RESONA_ENTRY_PACK) continue;
        picker_entry_t *it = &g_picker[g_picker_count++];
        it->source = RESONA_CHAIN_RPK;
        it->entry = RESONA_ENTRY(RESONA_ENTRY_PACK, RESONA_ENTRY_INDEX(en.id));
        en.name[sizeof(en.name) - 1] = '\0';
        if (en.name[0]) clean_pack_name(it->name, sizeof(it->name), en.name);
        else snprintf(it->name, sizeof(it->name), "RPK %u", (unsigned)RESONA_ENTRY_INDEX(en.id));
    }

    g_picker_cur = -1;
    for (uint8_t i = 0; i < g_picker_count; ++i) {
        if (g_picker[i].source == RESONA_CHAIN_BUILTIN) {
            if (fx_count() > 0 && !is_single_rpk()) { g_picker_cur = i; break; }
        } else if (is_single_rpk()) {
            char cur_nm[24];
            clean_pack_name(cur_nm, sizeof(cur_nm), g_chain.effects[0].name);
            if (ci_equal(g_picker[i].name, cur_nm)) { g_picker_cur = i; break; }
        }
    }
    g_picker_sel = g_picker_cur >= 0 ? (uint8_t)g_picker_cur : 0;
    g_editing = false;
    g_reorder = false;
    g_view = VIEW_PICKER;
    g_dirty = true;
}

/* ---- Custom RPK screen probe ---- */
static bool rpk_has_custom_screen(void)
{
    if (!is_single_rpk()) return false;
    if (g_rpk_has_screen >= 0 && strncmp(g_rpk_probed_name, g_chain.effects[0].name, sizeof(g_rpk_probed_name)) == 0) {
        return g_rpk_has_screen > 0;
    }
    strncpy(g_rpk_probed_name, g_chain.effects[0].name, sizeof(g_rpk_probed_name) - 1);
    g_rpk_probed_name[sizeof(g_rpk_probed_name) - 1] = '\0';
    g_rpk_has_screen = (P->program_effect_screen_draw(0, 1) >= 0) ? 1 : 0;
    g_rpk_screen_drawn_fx = -1;
    return g_rpk_has_screen > 0;
}

static uint32_t rpk_total_tiles(void)
{
    return g_chain.effects[0].parameter_count + 1U; /* tile 0 = EFFECT ON/OFF (or OPEN UI), 1..N = params */
}

/* ---- Encoder 2 Actions & Mapped Parameter ---- */
static void toggle_effect(uint8_t e)
{
    if (e < fx_count()) {
        (void)P->program_effect_enable(e, fx_enabled(e) ? 0U : 1U);
        sync_platform();
        g_dirty = true;
    }
}

static void toggle_bypass(void)
{
    (void)P->setting_set(RESONA_SETTING_BYPASS, g_bypass ? 0 : 1);
    sync_platform();
    g_dirty = true;
}

static void toggle_nam(void)
{
    for (uint8_t e = 0; e < fx_count(); ++e) {
        if (fx_engine(e) == RESONA_ENGINE_NAM) {
            bool next_on = !fx_enabled(e);
            toggle_effect(e);
            flash_led(244, 63, 94);
            show_toast("NAM", next_on ? "ON" : "OFF", next_on ? COL_ENG_NAM : COL_SILVER);
            return;
        }
    }
}

static void tweak_enc2_mapped(int delta)
{
    if (delta == 0) return;
    if (g_eq_map_valid && g_eq_map_col >= 1 && g_eq_map_col <= 6) {
        static const char *const k_eq_names[6] = {"EQ 100HZ", "EQ 250HZ", "EQ 630HZ", "EQ 1.6KHZ", "EQ 4KHZ", "EQ LEVEL"};
        int col = g_eq_map_col - 1;
        int val, lim, pm;
        char vbuf[16];
        if (col < 5) {
            g_eq_bands[col] = (int8_t)clamp_i(g_eq_bands[col] + delta, -30, 30);
            val = g_eq_bands[col];
            lim = 30;
        } else {
            g_eq_level = (int8_t)clamp_i(g_eq_level + delta, -24, 24);
            val = g_eq_level;
            lim = 24;
        }
        apply_global_eq(1);
        {
            unsigned mag = (unsigned)(val < 0 ? -val : val);
            snprintf(vbuf, sizeof(vbuf), "%s%u.%u DB", val < 0 ? "-" : "+", mag / 2U, (mag & 1U) ? 5U : 0U);
        }
        pm = ((val + lim) * 1000) / (lim * 2);
        show_popup(k_eq_names[col], vbuf, (int16_t)pm, COL_CYAN, false);
        return;
    }
    if (effect_is_mapped()) {
        uint8_t e = (uint8_t)g_prog.encoder_effect;
        uint32_t idx = g_prog.encoder_parameter;
        ui_row_t rows[UI_MAX_ROWS];
        char vals[UI_MAX_ROWS][16];
        uint8_t cnt;
        nudge_param(e, idx, delta);
        sync_platform();
        cnt = build_fx_rows(e, rows, vals);
        if (idx < cnt) {
            char title[28];
            snprintf(title, sizeof(title), "%s %s", fx_short_name(e), rows[idx].label ? rows[idx].label : "");
            show_popup(title, rows[idx].value, rows[idx].permille, ui_engine_color(fx_engine(e), fx_is_rpk(e)), false);
        }
        return;
    }
    /* Fallback: if nothing is mapped to Knob 2, turning Knob 2 on Home controls Master Volume! */
    {
        int nv = clamp_i(g_volume + delta * 2, 0, 100);
        if (P->setting_set(RESONA_SETTING_VOLUME, nv) == RESONA_OK) {
            char vbuf[12];
            g_volume = nv;
            snprintf(vbuf, sizeof(vbuf), "%d%%", g_volume);
            show_popup("VOLUME", vbuf, (int16_t)(g_volume * 10), COL_AMBER, true);
        }
    }
}

/* ---- Direct Settings Editing ---- */
static void adjust_setting(int delta)
{
    int32_t v = 0;
    if (delta == 0) return;
    switch (g_set_sel) {
    case SET_INPUT_GAIN:
        P->setting_get(RESONA_SETTING_INPUT_GAIN, &v);
        P->setting_set(RESONA_SETTING_INPUT_GAIN, clamp_i((int)v + delta, -20, 20));
        break;
    case SET_BLUETOOTH:
        P->setting_set(RESONA_SETTING_BT_ENABLE, delta > 0 ? 1 : 0);
        break;
    case SET_BT_VOLUME:
        P->setting_get(RESONA_SETTING_BT_VOLUME, &v);
        P->setting_set(RESONA_SETTING_BT_VOLUME, clamp_i((int)v + delta * 2, 0, 100));
        break;
    case SET_USB_VOLUME:
        P->setting_get(RESONA_SETTING_USB_VOLUME, &v);
        P->setting_set(RESONA_SETTING_USB_VOLUME, clamp_i((int)v + delta * 2, 0, 100));
        break;
    case SET_MIDI_CH:
        P->setting_get(RESONA_SETTING_MIDI_CHANNEL, &v);
        P->setting_set(RESONA_SETTING_MIDI_CHANNEL, clamp_i((int)v + delta, 0, 16));
        break;
    case SET_BLOCK_SIZE: {
        static const int32_t k_blk[3] = {64, 128, 256};
        int cur = 0;
        P->setting_get(RESONA_SETTING_BLOCK_FRAMES, &v);
        if (v >= 256) cur = 2; else if (v >= 128) cur = 1;
        cur = clamp_i(cur + (delta > 0 ? 1 : -1), 0, 2);
        if (P->setting_set(RESONA_SETTING_BLOCK_FRAMES, k_blk[cur]) != RESONA_OK) {
            show_toast("BLOCK SIZE", "NOT SUPPORTED", COL_AMBER);
        }
        break;
    }
    default:
        break;
    }
    g_dirty = true;
}

/* ---- Direct Editor Adjusting (works for BOTH E2 turn and E1-edit turn!) ---- */
static void editor_adjust_focused(int delta)
{
    if (delta == 0) return;
    switch (g_ed_focus) {
    case ED_FOCUS_BLOCK:
        if (fx_count() > 1) {
            g_sel_effect = step_u8(g_sel_effect, delta, fx_count());
            g_home_focus = (uint8_t)(HOME_FOCUS_CHAIN0 + g_sel_effect);
            g_model_cursor = find_model_pos(g_sel_effect);
            g_ed_row = 0;
            g_ed_page = 0;
        }
        break;
    case ED_FOCUS_STATE:
        if (fx_enabled(g_sel_effect) != (delta > 0)) {
            toggle_effect(g_sel_effect);
        }
        break;
    case ED_FOCUS_MODEL: {
        int bank = fx_model_bank(g_sel_effect);
        if (bank >= 0) {
            int n = (int)g_model_count[bank];
            if (n > 0) {
                int cur = g_model_cursor < 0 ? find_model_pos(g_sel_effect) : g_model_cursor;
                int next = clamp_i((cur < 0 ? (delta > 0 ? -1 : n) : cur) + delta, 0, n - 1);
                if (next != cur) {
                    if (P->program_effect_model(g_sel_effect, RESONA_ENTRY_INDEX(g_model_ids[bank][next])) == RESONA_OK) {
                        g_model_cursor = next;
                        sync_platform();
                    }
                }
            }
        } else if (fx_variant_count(g_sel_effect) > 1) {
            uint8_t next = step_u8((uint8_t)g_chain.effects[g_sel_effect].variant, delta, fx_variant_count(g_sel_effect));
            if (next != g_chain.effects[g_sel_effect].variant) {
                (void)P->program_effect_variant(g_sel_effect, next);
                sync_platform();
            }
        }
        break;
    }
    case ED_FOCUS_PARAM:
        nudge_param(g_sel_effect, g_ed_row, delta);
        sync_platform();
        break;
    }
    g_dirty = true;
}

static void editor_move_focus(int delta)
{
    bool has_sel = fx_has_selector(g_sel_effect);
    uint8_t pcnt = fx_param_count(g_sel_effect);
    uint8_t base = has_sel ? 3 : 2;
    uint8_t total = (uint8_t)(base + pcnt);
    int cur = 0;
    uint8_t next;

    if (g_ed_focus == ED_FOCUS_BLOCK) cur = 0;
    else if (g_ed_focus == ED_FOCUS_STATE) cur = 1;
    else if (g_ed_focus == ED_FOCUS_MODEL && has_sel) cur = 2;
    else cur = (int)base + (int)g_ed_row;

    next = step_u8((uint8_t)cur, delta, total);
    if (next == 0) { g_ed_focus = ED_FOCUS_BLOCK; g_ed_row = 0; }
    else if (next == 1) { g_ed_focus = ED_FOCUS_STATE; g_ed_row = 0; }
    else if (has_sel && next == 2) { g_ed_focus = ED_FOCUS_MODEL; g_ed_row = 0; }
    else {
        g_ed_focus = ED_FOCUS_PARAM;
        g_ed_row = (uint8_t)(next - base);
        g_ed_page = (uint8_t)(g_ed_row / UI_EDITOR_ROWS);
    }
    g_dirty = true;
}

/* ---- Global EQ direct adjust ---- */
static void eq_adjust_focused(int delta)
{
    if (delta == 0) return;
    if (g_eq_sel == 0) {
        g_eq_on = delta > 0 ? 1U : 0U;
        apply_global_eq(1);
    } else if (g_eq_sel <= UI_EQ_BANDS) {
        uint8_t b = (uint8_t)(g_eq_sel - 1);
        g_eq_bands[b] = (int8_t)clamp_i(g_eq_bands[b] + delta, -30, 30);
        apply_global_eq(0);
    } else {
        g_eq_level = (int8_t)clamp_i(g_eq_level + delta, -24, 24);
        apply_global_eq(0);
    }
    g_dirty = true;
}

/* ---- Input Dispatcher ---- */
static void handle_save_double_click(void)
{
    int slot = g_preset_slot >= 0 ? g_preset_slot : 0;
    if (g_browse || g_save_mode || g_view == VIEW_PICKER) return;

    if (g_view == VIEW_HOME && g_home_focus == HOME_FOCUS_PRESET) {
        g_save_mode = true;
        g_save_conflict = false;
        g_preset_target = slot;
        g_dirty = true;
        return;
    }
    (void)submit_program(RESONA_PROGRAM_SAVE, (uint32_t)slot);
}

static void handle_input(const resona_event *ev)
{
    /* Dismiss error/toast on any button press */
    if (g_err_title && ev->kind != RESONA_EVENT_TURN) {
        g_err_title = NULL;
        g_dirty = true;
        return;
    }
    if (g_toast_msg && ev->kind != RESONA_EVENT_TURN) {
        g_toast_msg = NULL;
        g_dirty = true;
    }

    /* Custom RPK screen delegation */
    if (g_rpk_screen_open && g_view == VIEW_EDITOR && is_single_rpk()) {
        if (ev->input == RESONA_INPUT_SELECTOR && ev->kind == RESONA_EVENT_LONG) {
            go_home();
            return;
        }
        if (ev->input == RESONA_INPUT_SELECTOR && ev->kind == RESONA_EVENT_DOUBLE) {
            handle_save_double_click();
            return;
        }
        (void)P->program_effect_screen_event(0, ev);
        return;
    }

    /* Effect Picker */
    if (g_view == VIEW_PICKER) {
        if (ev->kind == RESONA_EVENT_TURN) {
            g_picker_sel = step_u8(g_picker_sel, ev->value, g_picker_count);
            g_dirty = true;
        } else if (ev->kind == RESONA_EVENT_CLICK && ev->input == RESONA_INPUT_SELECTOR) {
            if (g_picker_sel < g_picker_count) {
                const picker_entry_t *it = &g_picker[g_picker_sel];
                g_view = VIEW_HOME;
                if ((int)g_picker_sel != g_picker_cur) {
                    if (submit_edit(RESONA_CHAIN_SET, 0, 0, it->source, it->entry, 0)) {
                        g_rpk_tile = 0;
                    }
                }
                g_dirty = true;
            }
        } else if (ev->kind == RESONA_EVENT_LONG && ev->input == RESONA_INPUT_SELECTOR) {
            go_home();
        }
        return;
    }

    /* ---- TURN EVENTS ---- */
    if (ev->kind == RESONA_EVENT_TURN) {
        if (ev->input == RESONA_INPUT_CUSTOMIZE) {
            /* Encoder 2 Turn: live mapped tweak on Home; direct parameter edit in subviews! */
            if (g_view == VIEW_HOME) {
                tweak_enc2_mapped(ev->value);
            } else if (g_view == VIEW_EDITOR) {
                editor_adjust_focused(ev->value);
            } else if (g_view == VIEW_GLOBAL_EQ) {
                eq_adjust_focused(ev->value);
            } else if (g_view == VIEW_SETTINGS) {
                if (g_set_sel != SET_GLOBAL_EQ) {
                    adjust_setting(ev->value);
                }
            }
            return;
        }

        /* Encoder 1 Turn */
        if (g_view == VIEW_HOME) {
            if (g_browse || g_save_mode) {
                int next = clamp_i(g_preset_target + ev->value, 0, PRESET_COUNT - 1);
                if (next != g_preset_target) {
                    g_preset_target = next;
                    g_save_conflict = false;
                    if (g_browse) {
                        g_preview_pending = next;
                        P->timer_start(TIMER_PRESET_PREV, PRESET_PREVIEW_MS, 1U);
                    }
                    g_dirty = true;
                }
                return;
            }
            if (g_reorder) {
                int from = (int)g_home_focus - HOME_FOCUS_CHAIN0;
                int to = clamp_i(from + ev->value, 0, (int)fx_count() - 1);
                if (from >= 0 && from < (int)fx_count() && to != from) {
                    (void)submit_edit(RESONA_CHAIN_MOVE, (uint32_t)from, (uint32_t)to, 0, 0, to);
                }
                return;
            }
            if (g_home_focus == HOME_FOCUS_VOL && g_editing) {
                int nv = clamp_i(g_volume + ev->value * 2, 0, 100);
                if (P->setting_set(RESONA_SETTING_VOLUME, nv) == RESONA_OK) {
                    char vbuf[12];
                    g_volume = nv;
                    snprintf(vbuf, sizeof(vbuf), "%d%%", g_volume);
                    show_popup("VOLUME", vbuf, (int16_t)(g_volume * 10), COL_AMBER, true);
                }
                return;
            }
            if (is_single_rpk() && g_home_focus == HOME_FOCUS_CHAIN0) {
                if (g_editing && g_rpk_tile >= 1) {
                    nudge_param(0, (uint32_t)(g_rpk_tile - 1), ev->value);
                    sync_platform();
                    return;
                }
                int next = g_rpk_tile + ev->value;
                if (next < 0) {
                    g_home_focus = HOME_FOCUS_SYS;
                    g_rpk_tile = 0;
                } else {
                    int max_t = (int)rpk_total_tiles() - 1;
                    g_rpk_tile = next > max_t ? max_t : next;
                }
                g_dirty = true;
                return;
            }
            {
                uint8_t max_items = is_single_rpk() ? (HOME_FOCUS_CHAIN0 + 1) : (uint8_t)(HOME_FOCUS_CHAIN0 + fx_count());
                g_home_focus = step_u8_wrap(g_home_focus, ev->value, max_items);
                g_editing = false;
                if (g_home_focus >= HOME_FOCUS_CHAIN0 && g_home_focus < HOME_FOCUS_CHAIN0 + fx_count()) {
                    g_sel_effect = (uint8_t)(g_home_focus - HOME_FOCUS_CHAIN0);
                }
                g_dirty = true;
            }
        } else if (g_view == VIEW_EDITOR) {
            if (g_editing) editor_adjust_focused(ev->value);
            else editor_move_focus(ev->value);
        } else if (g_view == VIEW_GLOBAL_EQ) {
            if (g_editing) eq_adjust_focused(ev->value);
            else { g_eq_sel = step_u8(g_eq_sel, ev->value, 7); g_dirty = true; }
        } else if (g_view == VIEW_SETTINGS) {
            if (g_editing) adjust_setting(ev->value);
            else { g_set_sel = step_u8(g_set_sel, ev->value, SET_COUNT); g_dirty = true; }
        }
        return;
    }

    /* ---- DOUBLE CLICK ---- */
    if (ev->kind == RESONA_EVENT_DOUBLE && ev->input == RESONA_INPUT_SELECTOR) {
        handle_save_double_click();
        return;
    }

    /* ---- CLICK EVENTS ---- */
    if (ev->kind == RESONA_EVENT_CLICK) {
        if (ev->input == RESONA_INPUT_CUSTOMIZE) {
            if (g_view == VIEW_HOME) {
                toggle_bypass();
            } else if (g_view == VIEW_EDITOR) {
                toggle_effect(g_sel_effect);
                flash_led(34, 197, 94);
            } else if (g_view == VIEW_GLOBAL_EQ) {
                g_eq_on = !g_eq_on;
                apply_global_eq(1);
                g_dirty = true;
            }
            return;
        }

        /* Encoder 1 Click */
        if (g_view == VIEW_HOME) {
            if (g_reorder) { g_reorder = false; g_dirty = true; return; }
            if (g_save_mode) {
                if (preset_slot_used(g_preset_target) && !g_save_conflict) {
                    g_save_conflict = true;
                } else {
                    g_save_mode = false;
                    g_save_conflict = false;
                    (void)submit_program(RESONA_PROGRAM_SAVE, (uint32_t)g_preset_target);
                }
                g_dirty = true;
                return;
            }
            if (g_browse) {
                cancel_preview_timer();
                g_browse = false;
                (void)submit_program(RESONA_PROGRAM_LOAD, (uint32_t)g_preset_target);
                g_dirty = true;
                return;
            }
            if (g_home_focus == HOME_FOCUS_PRESET) {
                g_browse = true;
                g_preset_target = g_preset_slot >= 0 ? g_preset_slot : 0;
                g_preview_slot = g_preset_slot;
                g_preview_valid = g_preset_slot >= 0;
                g_dirty = true;
            } else if (g_home_focus == HOME_FOCUS_VOL) {
                g_editing = !g_editing;
                if (g_editing) {
                    char vbuf[12];
                    snprintf(vbuf, sizeof(vbuf), "%d%%", g_volume);
                    show_popup("VOLUME", vbuf, (int16_t)(g_volume * 10), COL_AMBER, true);
                } else {
                    g_popup_on = false;
                }
                g_dirty = true;
            } else if (g_home_focus == HOME_FOCUS_FX) {
                open_picker();
            } else if (g_home_focus == HOME_FOCUS_SYS) {
                g_view = VIEW_SETTINGS;
                g_editing = false;
                g_dirty = true;
            } else if (is_single_rpk()) {
                if (g_rpk_tile == 0) {
                    if (rpk_has_custom_screen()) {
                        g_view = VIEW_EDITOR;
                        g_sel_effect = 0;
                        g_rpk_screen_open = true;
                        g_rpk_screen_drawn_fx = -1;
                    } else {
                        toggle_effect(0);
                    }
                } else {
                    g_editing = !g_editing;
                }
                g_dirty = true;
            } else if (g_home_focus >= HOME_FOCUS_CHAIN0 && g_home_focus < HOME_FOCUS_CHAIN0 + fx_count()) {
                g_sel_effect = (uint8_t)(g_home_focus - HOME_FOCUS_CHAIN0);
                g_ed_row = 0;
                g_ed_page = 0;
                g_ed_focus = fx_param_count(g_sel_effect) > 0 ? ED_FOCUS_PARAM : ED_FOCUS_STATE;
                g_model_cursor = find_model_pos(g_sel_effect);
                g_editing = false;
                g_view = VIEW_EDITOR;
                g_dirty = true;
            }
        } else if (g_view == VIEW_EDITOR) {
            if (g_ed_focus == ED_FOCUS_STATE) {
                toggle_effect(g_sel_effect);
            } else {
                g_editing = !g_editing;
                g_dirty = true;
            }
        } else if (g_view == VIEW_GLOBAL_EQ) {
            if (g_eq_sel == 0) {
                g_eq_on = !g_eq_on;
                apply_global_eq(1);
                g_editing = false;
            } else if (g_editing) {
                apply_global_eq(1);
                g_editing = false;
            } else {
                g_editing = true;
            }
            g_dirty = true;
        } else if (g_view == VIEW_SETTINGS) {
            if (g_set_sel == SET_GLOBAL_EQ) {
                g_view = VIEW_GLOBAL_EQ;
                g_editing = false;
            } else if (g_set_sel == SET_BLUETOOTH) {
                int32_t v = 0;
                P->setting_get(RESONA_SETTING_BT_ENABLE, &v);
                P->setting_set(RESONA_SETTING_BT_ENABLE, v ? 0 : 1);
            } else {
                g_editing = !g_editing;
            }
            g_dirty = true;
        }
        return;
    }

    /* ---- LONG PRESS EVENTS ---- */
    if (ev->kind == RESONA_EVENT_LONG) {
        if (ev->input == RESONA_INPUT_SELECTOR) {
            bool on_chain = !is_single_rpk() &&
                            g_home_focus >= HOME_FOCUS_CHAIN0 &&
                            g_home_focus < HOME_FOCUS_CHAIN0 + fx_count();
            if (g_view == VIEW_HOME && !g_browse && !g_save_mode && on_chain) {
                /* Chain order is locked (GATE-COMP-NAM-AMP-CAB): long-press toggles power! */
                toggle_effect((uint8_t)(g_home_focus - HOME_FOCUS_CHAIN0));
                flash_led(52, 211, 153);
                return;
            }
            if (g_view == VIEW_HOME && is_single_rpk() && g_home_focus == HOME_FOCUS_CHAIN0 &&
                g_rpk_tile == 0 && rpk_has_custom_screen()) {
                toggle_effect(0);
                return;
            }
            go_home();
            return;
        }

        /* Encoder 2 Long Press: Map parameter to E2, or run Home E2 Long Action */
        if (g_view == VIEW_EDITOR && g_ed_focus == ED_FOCUS_PARAM && g_ed_row < fx_param_count(g_sel_effect)) {
            if (param_is_mapped(g_sel_effect, g_ed_row)) {
                (void)P->program_map_encoder(RESONA_PROGRAM_NO_PARAMETER, RESONA_PROGRAM_NO_PARAMETER);
                show_toast("ENCODER 2", "MAPPING CLEARED", COL_CYAN);
            } else if (P->program_map_encoder(g_sel_effect, g_ed_row) == RESONA_OK) {
                g_eq_map_valid = false;
                store_save();
                show_toast("ENCODER 2", "PARAMETER MAPPED", COL_GREEN);
            }
            sync_platform();
            flash_led(52, 211, 153);
            return;
        }
        if (g_view == VIEW_HOME && is_single_rpk() && g_home_focus == HOME_FOCUS_CHAIN0 && g_rpk_tile >= 1) {
            uint32_t idx = (uint32_t)(g_rpk_tile - 1);
            if (param_is_mapped(0, idx)) {
                (void)P->program_map_encoder(RESONA_PROGRAM_NO_PARAMETER, RESONA_PROGRAM_NO_PARAMETER);
                show_toast("ENCODER 2", "MAPPING CLEARED", COL_CYAN);
            } else if (P->program_map_encoder(0, idx) == RESONA_OK) {
                g_eq_map_valid = false;
                store_save();
                show_toast("ENCODER 2", "PARAMETER MAPPED", COL_GREEN);
            }
            sync_platform();
            flash_led(52, 211, 153);
            return;
        }
        if (g_view == VIEW_GLOBAL_EQ && g_eq_sel >= 1 && g_eq_sel <= 6) {
            if (g_eq_map_valid && g_eq_map_col == g_eq_sel) {
                g_eq_map_valid = false;
                g_eq_map_col = 0;
                store_save();
                show_toast("ENCODER 2", "EQ MAPPING CLEARED", COL_CYAN);
            } else {
                (void)P->program_map_encoder(RESONA_PROGRAM_NO_PARAMETER, RESONA_PROGRAM_NO_PARAMETER);
                g_eq_map_valid = true;
                g_eq_map_col = g_eq_sel;
                store_save();
                show_toast("ENCODER 2", "EQ BAND MAPPED", COL_GREEN);
            }
            flash_led(52, 211, 153);
            return;
        }
        if (g_view == VIEW_HOME) {
            toggle_nam();
        }
    }
}

/* ---- Build ui_state_t and Render ---- */
static void render_frame_full(void)
{
    ui_state_t st;
    ui_row_t rows[UI_MAX_ROWS];
    char row_vals[UI_MAX_ROWS][16];
    char preset_preview_name[RESONA_PRESET_NAME + 1];
    char sel_counter[12];
    char rpk_val[16];
    char block_desc[UI_MAX_CHAIN][28];
    resona_effect_param rpk_pi;
    uint8_t in_l = 0, out_l = 0, cpu_l = 0;

    /* Custom RPK screen mode */
    if (g_rpk_screen_open && g_view == VIEW_EDITOR && is_single_rpk()) {
        int rc = P->program_effect_screen_draw(0, (g_rpk_screen_drawn_fx != 0) ? 1U : 0U);
        if (rc >= 0) {
            g_rpk_screen_drawn_fx = 0;
            if (g_saved_on) ui_render_saved_overlay(&g_cv, g_saved_slot);
            P->screen_present(0, 0, 0, 0);
            g_dirty = false;
            return;
        }
        g_rpk_screen_open = false;
        g_rpk_has_screen = 0;
        g_view = VIEW_HOME;
    }

    sync_platform();
    memset(&st, 0, sizeof(st));
    P->meters(&in_l, &out_l, &cpu_l);

    st.view = g_view;
    st.in_level = in_l;
    st.in_peak = g_in_pk > in_l ? g_in_pk : in_l;
    st.out_level = out_l;
    st.out_peak = g_out_pk > out_l ? g_out_pk : out_l;
    st.master_volume = (uint8_t)clamp_i(g_volume, 0, 100);
    st.bypass = g_bypass != 0;
    st.global_eq_enabled = g_eq_on != 0;

    /* Preset info */
    st.preset_browse = g_browse;
    st.preset_save = g_save_mode;
    st.preset_conflict = g_save_conflict;
    if (g_browse || g_save_mode) {
        resona_preset_info pi;
        st.preset_index = g_preset_target;
        if (P->preset_info((uint32_t)g_preset_target, &pi) == RESONA_OK && pi.used && pi.name[0]) {
            strncpy(preset_preview_name, pi.name, RESONA_PRESET_NAME);
            preset_preview_name[RESONA_PRESET_NAME] = '\0';
        } else {
            snprintf(preset_preview_name, sizeof(preset_preview_name), "EMPTY");
        }
        st.preset_name = preset_preview_name;
    } else {
        st.preset_index = g_preset_slot;
        st.preset_name = g_preset_name;
    }

    st.home_focus = g_home_focus;
    st.active_chain_idx = g_sel_effect;
    st.reorder_mode = g_reorder;
    st.editing = g_editing;

    /* Populate per-view data */
    if (g_view == VIEW_HOME) {
        st.single_rpk = is_single_rpk();
        if (st.single_rpk) {
            uint32_t total = rpk_total_tiles();
            bool has_scr = rpk_has_custom_screen();
            if (g_rpk_tile >= (int)total) g_rpk_tile = (int)total - 1;
            if (g_rpk_tile < 0) g_rpk_tile = 0;
            st.rpk_index = (uint32_t)g_rpk_tile;
            st.rpk_total = total;
            if (g_rpk_tile == 0) {
                st.rpk_card.label = "EFFECT";
                st.rpk_card.value = fx_enabled(0) ? "ON" : "OFF";
                st.rpk_card.is_toggle = true;
                st.rpk_card.toggle_on = fx_enabled(0);
                st.rpk_card.has_custom_ui = has_scr;
                st.rpk_card.permille = -1;
            } else {
                uint32_t idx = (uint32_t)(g_rpk_tile - 1);
                float v = 0.0f, span;
                memset(&rpk_pi, 0, sizeof(rpk_pi));
                if (P->program_effect_param_info(0, idx, &rpk_pi) == RESONA_OK &&
                    P->program_effect_param_get(0, idx, &v) == RESONA_OK) {
                    rpk_pi.name[sizeof(rpk_pi.name) - 1] = '\0';
                    rpk_pi.unit[sizeof(rpk_pi.unit) - 1] = '\0';
                    fmt_pack_val(rpk_val, &rpk_pi, v);
                    span = rpk_pi.max - rpk_pi.min;
                    st.rpk_card.label = rpk_pi.name;
                    st.rpk_card.value = rpk_val;
                    st.rpk_card.unit = rpk_pi.unit;
                    st.rpk_card.permille = span > 0.0f ? (int16_t)clamp_i((int)(((v - rpk_pi.min) / span) * 1000.0f + 0.5f), 0, 1000) : 0;
                    st.rpk_card.is_mapped = param_is_mapped(0, idx);
                }
            }
        } else {
            st.chain_count = fx_count();
            for (uint8_t e = 0; e < st.chain_count; ++e) {
                uint32_t eng = fx_engine(e);
                st.chain[e].engine = eng;
                st.chain[e].short_name = fx_short_name(e);
                st.chain[e].enabled = fx_enabled(e);
                st.chain[e].tripped = g_chain.effects[e].tripped != 0;
                st.chain[e].is_rpk = fx_is_rpk(e);
                block_desc[e][0] = '\0';
                if (fx_model_bank(e) >= 0) {
                    int mp = find_model_pos(e);
                    if (mp >= 0) {
                        snprintf(block_desc[e], sizeof(block_desc[e]), "%s", g_model_names[fx_model_bank(e)][mp]);
                    } else {
                        snprintf(block_desc[e], sizeof(block_desc[e]), "NO MODEL");
                    }
                } else if (eng == RESONA_ENGINE_GATE) {
                    uint8_t p0 = param_pct(e, 0);
                    if (g_chain.effects[e].variant == 1U) {
                        int t = -60 + (int)p0 * 120 / 100;
                        unsigned m = (unsigned)(t < 0 ? -t : t);
                        snprintf(block_desc[e], sizeof(block_desc[e]), "AUTO %s%u.%uDB", t < 0 ? "-" : "+", m / 10U, m % 10U);
                    } else {
                        snprintf(block_desc[e], sizeof(block_desc[e]), "GATE %d DB", -100 + (int)p0);
                    }
                } else if (eng == RESONA_ENGINE_COMP) {
                    uint8_t p0 = param_pct(e, 0);
                    uint8_t p1 = param_pct(e, 1);
                    int th = (-600 + (int)p0 * 6) / 10;
                    int rt = 10 + (int)p1 * 190 / 100;
                    snprintf(block_desc[e], sizeof(block_desc[e]), "%d.%d:1  %dDB", rt / 10, rt % 10, th);
                }
                st.chain[e].model_tag = block_desc[e];
            }
        }
    } else if (g_view == VIEW_EDITOR) {
        uint8_t total_p = build_fx_rows(g_sel_effect, rows, row_vals);
        bool has_sel = fx_has_selector(g_sel_effect);
        uint32_t pages = total_p ? ((uint32_t)total_p + UI_EDITOR_ROWS - 1U) / UI_EDITOR_ROWS : 1U;
        uint8_t first;

        if (g_ed_row >= total_p && total_p > 0) g_ed_row = (uint8_t)(total_p - 1);
        if (g_ed_focus == ED_FOCUS_PARAM) g_ed_page = (uint8_t)(g_ed_row / UI_EDITOR_ROWS);
        if (g_ed_page >= pages) g_ed_page = 0;
        first = (uint8_t)(g_ed_page * UI_EDITOR_ROWS);

        st.ed_block_index = g_sel_effect;
        st.ed_block_count = fx_count();
        st.ed_engine = fx_engine(g_sel_effect);
        st.ed_title = fx_short_name(g_sel_effect);
        st.ed_enabled = fx_enabled(g_sel_effect);
        st.ed_has_selector = has_sel;
        st.ed_focus = g_ed_focus;

        if (has_sel) {
            int bank = fx_model_bank(g_sel_effect);
            if (bank >= 0) {
                int pos = g_model_cursor >= 0 ? g_model_cursor : find_model_pos(g_sel_effect);
                st.ed_selector_is_model = true;
                st.ed_selector_text = (pos >= 0 && (uint32_t)pos < g_model_count[bank])
                                      ? g_model_names[bank][pos] : "NONE";
                if (g_model_count[bank] > 0 && pos >= 0) {
                    snprintf(sel_counter, sizeof(sel_counter), "%d/%u", pos + 1, (unsigned)g_model_count[bank]);
                } else {
                    snprintf(sel_counter, sizeof(sel_counter), "0/%u", (unsigned)g_model_count[bank]);
                }
                st.ed_selector_counter = sel_counter;
            } else {
                st.ed_selector_is_model = false;
                st.ed_selector_text = g_chain.effects[g_sel_effect].variant == 1U ? "AUTO" : "CLASSIC";
                snprintf(sel_counter, sizeof(sel_counter), "%u/2", (unsigned)g_chain.effects[g_sel_effect].variant + 1U);
                st.ed_selector_counter = sel_counter;
            }
        }

        st.rows = &rows[first];
        st.row_count = total_p > first ? (uint8_t)(total_p - first) : 0;
        if (st.row_count > UI_EDITOR_ROWS) st.row_count = UI_EDITOR_ROWS;
        st.selected_row = g_ed_row >= first ? (uint8_t)(g_ed_row - first) : 0;
        st.page = g_ed_page;
        st.page_count = pages;
    } else if (g_view == VIEW_GLOBAL_EQ) {
        st.eq_selected = g_eq_sel;
        memcpy(st.eq_bands, g_eq_bands, sizeof(st.eq_bands));
        st.eq_level = g_eq_level;
        st.eq_mapped_col = g_eq_map_valid ? g_eq_map_col : 0;
    } else if (g_view == VIEW_SETTINGS) {
        int32_t v = 0;
        uint8_t first = (uint8_t)((g_set_sel / UI_LIST_ROWS) * UI_LIST_ROWS);
        memset(rows, 0, sizeof(rows));
        for (uint8_t i = 0; i < SET_COUNT; ++i) {
            rows[i].label = k_setting_names[i];
            rows[i].value = row_vals[i];
            rows[i].permille = -1;
            rows[i].is_mutable = true;
        }
        snprintf(row_vals[SET_GLOBAL_EQ], 16, "%s >", g_eq_on ? "ON" : "OFF");

        P->setting_get(RESONA_SETTING_INPUT_GAIN, &v);
        snprintf(row_vals[SET_INPUT_GAIN], 16, "%+d DB", (int)v);
        rows[SET_INPUT_GAIN].is_bipolar = true;
        rows[SET_INPUT_GAIN].bipolar = (int16_t)(v * 50);

        P->setting_get(RESONA_SETTING_BT_ENABLE, &v);
        rows[SET_BLUETOOTH].permille = v ? -3 : -2;

        P->setting_get(RESONA_SETTING_BT_VOLUME, &v);
        snprintf(row_vals[SET_BT_VOLUME], 16, "%d%%", (int)v);
        rows[SET_BT_VOLUME].permille = (int16_t)(v * 10);

        P->setting_get(RESONA_SETTING_USB_VOLUME, &v);
        snprintf(row_vals[SET_USB_VOLUME], 16, "%d%%", (int)v);
        rows[SET_USB_VOLUME].permille = (int16_t)(v * 10);

        P->setting_get(RESONA_SETTING_MIDI_CHANNEL, &v);
        if (v == 0) snprintf(row_vals[SET_MIDI_CH], 16, "OMNI");
        else snprintf(row_vals[SET_MIDI_CH], 16, "CH %d", (int)v);

        P->setting_get(RESONA_SETTING_BLOCK_FRAMES, &v);
        snprintf(row_vals[SET_BLOCK_SIZE], 16, "%u", (unsigned)(v > 0 ? (uint32_t)v : g_dev.block_frames));

        st.list_title = "SETTINGS";
        st.rows = &rows[first];
        st.row_count = (uint8_t)(SET_COUNT - first);
        if (st.row_count > UI_LIST_ROWS) st.row_count = UI_LIST_ROWS;
        st.selected_row = (uint8_t)(g_set_sel - first);
        st.total_items = SET_COUNT;
        st.abs_selected = g_set_sel;
    } else if (g_view == VIEW_PICKER) {
        uint8_t first = (uint8_t)((g_picker_sel / UI_LIST_ROWS) * UI_LIST_ROWS);
        uint8_t shown = (uint8_t)(g_picker_count - first);
        if (shown > UI_LIST_ROWS) shown = UI_LIST_ROWS;
        memset(rows, 0, sizeof(rows));
        for (uint8_t i = 0; i < shown; ++i) {
            const picker_entry_t *it = &g_picker[first + i];
            bool cur = ((int)(first + i) == g_picker_cur);
            rows[i].label = it->name;
            rows[i].value = it->source == RESONA_CHAIN_RPK ? "RPK" : "5FX";
            rows[i].permille = -1;
            rows[i].is_mutable = !cur;
            rows[i].is_active_badge = cur;
        }
        st.list_title = "EFFECT";
        st.rows = rows;
        st.row_count = shown;
        st.selected_row = (uint8_t)(g_picker_sel - first);
        st.total_items = g_picker_count;
        st.abs_selected = g_picker_sel;
    }

    /* Overlays */
    st.popup_active = g_popup_on;
    st.popup_is_vol = g_popup_is_vol;
    st.popup_title = g_popup_title;
    st.popup_value = g_popup_val;
    st.popup_permille = g_popup_pm;
    st.popup_accent = g_popup_col;
    st.saved_overlay = g_saved_on;
    st.saved_slot = g_saved_slot;
    st.toast_title = g_toast_title;
    st.toast_msg = g_toast_msg;
    st.toast_accent = g_toast_col;

    ui_render_all(&g_cv, &st);
    if (g_view == VIEW_HOME) {
        g_last_home_state = st;
        g_last_home_state.rows = NULL;
        g_in_lvl = in_l;
        g_out_lvl = out_l;
        g_meters_valid = true;
    } else {
        g_meters_valid = false;
    }

    P->screen_present(0, 0, 0, 0);
    g_dirty = false;
}

/* ---- Box App Lifecycle Callbacks ---- */

static int app_init(void *state, const resona_platform *platform)
{
    uint16_t *fb = NULL;
    uint32_t stride = 0;

    (void)state;
    P = platform;
    if (!P || P->version != RESONA_PLATFORM_VERSION || P->size < sizeof(resona_platform)) {
        return -1;
    }
    P->device_info(&g_dev);
    (void)P->screen_begin(&fb, &stride);
    if (!fb || stride < UI_W) {
        return -1;
    }
    g_cv.fb = fb;
    g_cv.stride = (int)stride;
    g_cv.w = g_dev.screen_width ? (int)g_dev.screen_width : UI_W;
    g_cv.h = g_dev.screen_height ? (int)g_dev.screen_height : UI_H;

    store_load();
    P->screen_brightness(100);
    scan_models();
    sync_platform();

    g_view = VIEW_HOME;
    g_home_focus = fx_count() > 0 ? HOME_FOCUS_CHAIN0 : HOME_FOCUS_PRESET;
    g_sel_effect = 0;
    g_preset_target = g_preset_slot >= 0 ? g_preset_slot : 0;
    g_preview_slot = g_preset_slot;
    g_preview_valid = g_preset_slot >= 0;

    sync_input_policy();
    enforce_chain_order();
    update_led();
    g_splash_active = true;
    g_splash_start_ms = now_ms();
    P->log("bass delight: ready");
    ui_render_splash(&g_cv, RESONA_APP_VERSION, 0U, SPLASH_MS);
    P->screen_present(0, 0, 0, 0);
    return 0;
}

static void handle_midi_preset_sysex(const uint8_t *data, uint32_t len)
{
    uint8_t cmd;
    if (!data || len < 7U) return;
    if (data[0] != 0xF0U || data[len - 1U] != 0xF7U) return;
    if (data[1] != 0x7DU || data[2] != 0x52U || data[3] != 0x45U || data[4] != 0x02U) {
        return;
    }
    cmd = data[5];
    if (cmd == 0x01U) {
        /* Query current active preset */
        ble_send_active_preset(true);
    } else if (cmd == 0x03U && len >= 8U) {
        /* Switch preset to slot 0..49 */
        uint8_t prog = data[6] & 0x7FU;
        if (prog < PRESET_COUNT) {
            cancel_preview_timer();
            g_browse = false;
            g_save_mode = false;
            g_save_conflict = false;
            g_preset_target = (int)prog;
            (void)submit_program(RESONA_PROGRAM_LOAD, (uint32_t)prog);
            ble_send_preset_slot((int)prog, true);
            g_dirty = true;
        }
    }
}

static void handle_midi_channel_msg(const uint8_t *data, uint32_t len)
{
    uint8_t status, kind, ch;
    if (!data || len < 2U) return;
    status = data[0];
    kind = status & 0xF0U;
    ch = status & 0x0FU;
    if (!ble_midi_rx_channel_match(ch)) return;

    if (kind == 0xC0U && len >= 2U) {
        uint8_t prog = data[1] & 0x7FU;
        if (prog < PRESET_COUNT) {
            cancel_preview_timer();
            g_browse = false;
            g_save_mode = false;
            g_save_conflict = false;
            g_preset_target = (int)prog;
            (void)submit_program(RESONA_PROGRAM_LOAD, (uint32_t)prog);
            ble_send_preset_slot((int)prog, true);
            g_dirty = true;
        }
    } else if (kind == 0xB0U && len >= 3U) {
        uint8_t cc = data[1] & 0x7FU;
        uint8_t val = data[2] & 0x7FU;
        if (cc == 120U) {
            /* Query current active preset over BLE-MIDI */
            ble_send_active_preset(true);
        } else if (cc == 102U) {
            /* Global audio enable / bypass */
            (void)P->program_enable(val >= 64U);
            g_bypass = (val < 64U) ? 1 : 0;
            g_dirty = true;
        }
    }
}

static void app_event(void *state, const resona_app_event *ev)
{
    (void)state;
    switch (ev->kind) {
    case RESONA_APP_EV_INPUT:
        if (g_splash_active) {
            g_splash_active = false;
            g_dirty = true;
            return;
        }
        handle_input(&ev->u.input);
        sync_input_policy();
        break;
    case RESONA_APP_EV_TIMER:
        if (ev->u.timer.id == TIMER_PRESET_PREV && g_preview_pending >= 0) {
            int slot = g_preview_pending;
            g_preview_pending = -1;
            g_preview_valid = false;
            (void)submit_program(RESONA_PROGRAM_PREVIEW, (uint32_t)slot);
        }
        break;
    case RESONA_APP_EV_AUDIO:
        g_dev.block_frames = ev->u.audio.block_frames;
        g_dev.sample_rate = ev->u.audio.sample_rate;
        g_dirty = true;
        break;
    case RESONA_APP_EV_MIDI:
        if (ev->u.midi.data && ev->u.midi.len > 0U && ev->u.midi.data[0] == 0xF0U) {
            if (ev->u.midi.len >= 5U && ev->u.midi.data[4] == 0x02U) {
                handle_midi_preset_sysex(ev->u.midi.data, ev->u.midi.len);
            } else if (ev->u.midi.port == RESONA_MIDI_USB ||
                       ev->u.midi.port == RESONA_MIDI_BLE ||
                       ev->u.midi.port == RESONA_MIDI_UART) {
                handle_midi_geq(ev->u.midi.port, ev->u.midi.data, ev->u.midi.len);
            }
        } else {
            handle_midi_channel_msg(ev->u.midi.data, ev->u.midi.len);
        }
        break;
    case RESONA_APP_EV_CHANGED:
        if (ev->u.changed.what == RESONA_CHANGED_GLOBAL) {
            uint32_t enabled = 0;
            int8_t bands[5] = {0, 0, 0, 0, 0};
            int8_t level = 0;
            if (P->global_eq_get(&enabled, bands, &level) == RESONA_OK) {
                g_eq_on = enabled;
                memcpy(g_eq_bands, bands, sizeof(g_eq_bands));
                g_eq_level = level;
                geq_log_state(enabled, bands, level);
                geq_broadcast_state(enabled, bands, level);
            }
        }
        if (ev->u.changed.what == RESONA_CHANGED_MODELS) scan_models();
        if (ev->u.changed.what == RESONA_CHANGED_PROGRAM_JOB) poll_job_completion();
        if (ev->u.changed.what == RESONA_CHANGED_CHAIN) {
            g_model_cursor = -1;
            if (!g_auto_order) {
                sync_platform();
                enforce_chain_order();
            }
        }
        if (ev->u.changed.what == RESONA_CHANGED_PRESET) {
            g_rpk_has_screen = -1;
            g_order_failed = false;
            if (!job_running()) {
                sync_platform();
                g_preset_target = g_preset_slot >= 0 ? g_preset_slot : 0;
                g_preview_slot = g_preset_slot;
                g_preview_valid = g_preset_slot >= 0;
                cancel_preview_timer();
                g_browse = false;
                g_save_mode = false;
                g_save_conflict = false;
                enforce_chain_order();
                ble_send_active_preset(false);
            }
        }
        g_dirty = true;
        break;
    default:
        break;
    }
}

static void app_frame(void *state, uint32_t ms)
{
    uint32_t t = now_ms();
    (void)state;
    (void)ms;

    poll_job_completion();
    update_led();

    /* Bootup splash screen ("BASS DELIGHT" + version, auto-dismisses after SPLASH_MS) */
    if (g_splash_active) {
        uint32_t elapsed = t - g_splash_start_ms;
        if (elapsed >= SPLASH_MS) {
            g_splash_active = false;
            g_dirty = true;
        } else {
            ui_render_splash(&g_cv, RESONA_APP_VERSION, elapsed, SPLASH_MS);
            P->screen_present(0, 0, 0, 0);
            return;
        }
    }

    /* Long-running job loading overlay */
    if (!g_browse && job_running()) {
        if (!g_loading_since) g_loading_since = t ? t : 1U;
        if (t - g_loading_since >= LOADING_DELAY_MS) {
            char sub[24];
            bool is_edit = (g_edit_job != 0 && g_job.id == g_edit_job);
            const char *lbl = g_job.state == RESONA_PROGRAM_CHECKING ? "CHECKING CPU" :
                              g_job.state == RESONA_PROGRAM_STARTING ? "STARTING AUDIO" :
                              is_edit ? "UPDATING CHAIN" : "LOADING PRESET";
            if (is_edit) sub[0] = '\0';
            else snprintf(sub, sizeof(sub), "PRESET %02u", (unsigned)g_job.preset + 1U);
            ui_render_loading(&g_cv, lbl, sub, t);
            P->screen_present(18, 44, 284, 86);
            return;
        }
    } else {
        g_loading_since = 0;
    }

    /* Full-screen error screen */
    if (g_err_title) {
        if ((int32_t)(t - g_err_until) >= 0) {
            g_err_title = NULL;
            g_dirty = true;
        } else {
            ui_render_error_screen(&g_cv, g_err_title, g_err_detail);
            P->screen_present(0, 0, 0, 0);
            return;
        }
    }

    /* Expire temporary overlays (and exit Volume edit mode when popup closes) */
    if (g_popup_on && (int32_t)(t - g_popup_until) >= 0) {
        g_popup_on = false;
        if (g_view == VIEW_HOME && g_home_focus == HOME_FOCUS_VOL && g_editing) {
            g_editing = false;
        }
        g_dirty = true;
    }
    if (g_saved_on && (int32_t)(t - g_saved_until) >= 0) { g_saved_on = false; g_dirty = true; }
    if (g_toast_msg && (int32_t)(t - g_toast_until) >= 0) { g_toast_msg = NULL; g_dirty = true; }

    /* Periodic chain refresh */
    if (g_view == VIEW_HOME && t - g_chain_poll_ms >= 250U) {
        resona_chain_view ch;
        g_chain_poll_ms = t;
        if (!job_running() && read_chain(&ch) && memcmp(&ch, &g_chain, sizeof(ch)) != 0) {
            g_dirty = true;
        }
    }

    if (g_dirty) {
        render_frame_full();
        return;
    }

    /* Delegate idle frame to custom RPK screen if open */
    if (g_rpk_screen_open && g_view == VIEW_EDITOR && is_single_rpk()) {
        int rc = P->program_effect_screen_draw(0, 0);
        if (rc > 0) {
            if (g_saved_on) ui_render_saved_overlay(&g_cv, g_saved_slot);
            P->screen_present(0, 0, 0, 0);
        }
        return;
    }

    /* Partial top-strip meter update on Home */
    if (g_view == VIEW_HOME && g_meters_valid) {
        uint8_t in_l = 0, out_l = 0;
        bool changed = false;
        P->meters(&in_l, &out_l, NULL);

        if (in_l >= g_in_pk) { g_in_pk = in_l; g_in_pk_ms = t; }
        else if (t - g_in_pk_ms > PEAK_HOLD_MS && g_in_pk > 0) { g_in_pk--; g_in_pk_ms = t - PEAK_HOLD_MS + 90; changed = true; }

        if (out_l >= g_out_pk) { g_out_pk = out_l; g_out_pk_ms = t; }
        else if (t - g_out_pk_ms > PEAK_HOLD_MS && g_out_pk > 0) { g_out_pk--; g_out_pk_ms = t - PEAK_HOLD_MS + 90; changed = true; }

        if (in_l != g_in_lvl || out_l != g_out_lvl || changed) {
            g_in_lvl = in_l;
            g_out_lvl = out_l;
            g_last_home_state.in_level = in_l;
            g_last_home_state.in_peak = g_in_pk;
            g_last_home_state.out_level = out_l;
            g_last_home_state.out_peak = g_out_pk;
            ui_render_meters_strip(&g_cv, &g_last_home_state);
            P->screen_present(2, 56, 4, 92);
            P->screen_present(314, 56, 4, 92);
        }
    }
}

static const resona_app kApp = {
    RESONA_PLATFORM_VERSION,
    sizeof(resona_app),
    RESONA_APP_ID,
    RESONA_APP_NAME,
    RESONA_APP_VERSION,
    0U, /* static state */
    0U, /* zero heap */
    app_init,
    app_event,
    app_frame,
};

const resona_app *resona_app_get(void)
{
    return &kApp;
}
