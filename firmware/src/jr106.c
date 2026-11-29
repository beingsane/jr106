/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Fabio Lopes Music (FLM Firmware Lab)
 * Jr-106: the SMK-37 Pro's panel and screen for the JUNO engine (eng_juno.c), as the approved panel map has them.
 * Active while the selected track plays JUNO and the screen is on HOME with no menu, layer or dialog open
 * (jr_active). Anything else is Felucca as ever.
 *   K1..K8      three pages, PAD 1 (KNOBS) or KNOB BANK cycles them, each with its colour:
 *               VCF (orange): FREQ RES ENV KYBD VCF-LFO HPF LFO-RATE LFO-DELAY
 *               DCO (red):    DCO-LFO PWM SUB NOISE VCA-LEVEL PORTA TUNE (K8 empty)
 *               FX (blue):    VOLUME REVERB REV-SIZE DELAY DLY-TIME DLY-FDBK DRIVE INSERT
 *   FADER 1..4  ENV bank: the selected track's A D S R; FADER BANK: ENV -> LEVEL -> PAN -> REV -> DLY (main.c)
 *   PADS        SWITCHES layer: KNOBS RANGE GROUP PULSE SAW PWM-LFO/MAN ENV+/- ENV/GATE | CHORUS OFF I II I+II,
 *               LFO TRIG, HOLD, ARP, MANUAL. PATCH layer (PATCH tapped): top row = BANK, bottom row = NUMBER,
 *               OCT- / OCT+ = the group (A B: Juno-106, C D: Juno-60, U: the user's)
 *   PATCH       tap: the PATCH layer; held: the menu (Felucca's HOME). < / > and K4 on Felucca pages: the patches
 *   BT          WRITE: the sound into the U group (top pads: BANK 1..4, bottom pads: NUMBER)
 *   MOD wheel   vibrato from the LFO (voice.c), as pushing the Juno's bender lever
 * Where each control lives: E0 WAVE, E1 PWM (manual), E2 SUB, E3 NOIS, E4 CUT, E5 RES, E6 HPF, E7 KYBD; P_ED_FLT the
 * ENV amount (signed), P_LD_PIT / P_LD_FLT / P_LD_SHP the LFO depths (DCO, VCF, PWM in LFO mode), P_LRATE, P_LFADE
 * (the DELAY), P_LEVEL, P_GLIDE, P_TRANS (RANGE), P_CHOR (the chorus, eng_juno.c JUNO_CHO), P_FTYPE (VCA: 0 ENV,
 * 1 GATE, eng_juno.c juno_amp), P_LTRIG, P_AHOLD, P_AMODE; the FX page: P_REV, P_DLY, P_DIST, P_ITYPE and the
 * globals G_RSIZE, G_DTIME, G_DFDBK.
 * Patches: 0..255 the factory ones (eng_juno.c JUNO_PRESETS: A/B the Juno-106's, C/D the Juno-60's), 256..287 the
 * U group, Felucca's 32 user slots (upreset.c) holding JUNO sounds: U11..U48. */
#if (BOARD_SMK37 || defined(JR_HOST)) && FELUCCA_JUNO
#define JR106 1
#if defined(JR_HOST) && !BOARD_SMK37                /* tests/jr_render.c: the screen alone, on the host */
static int32_t smk_master = 724;
static volatile uint8_t smk_pad_jr, smk_k1_jr;
static volatile uint16_t smk_pad_hits;
static int16_t jr_host_fader[4];
#define SMK_ENC_MASTER 0u
#define SMK_BTN_KNOB_BANK 0u
#define JR_FADER(i) jr_host_fader[i]
#define fm1__lock() 0u
#define fm1__unlock(k) ((void)(k))
#define padled_set(...) ((void)0)
#else
#define JR_FADER(i) fm1_in.fader[i]
#endif
#include "jr_logo.h"                                 /* tools/gen_jr_logo.py: the striped JR-106 */
static int32_t accel(uint32_t role, int32_t s, int32_t range);   /* (ui_input.c) */
static int up_store(uint32_t k, const char *name);  /* (upreset.c) */
static int jr_user_info(uint32_t k, char *name);    /* (upreset.c: 1 = slot k holds a JUNO sound, its name) */

#define JR_NFACT 256u                  /* factory patches */
#define JR_NUSER 32u                   /* U group: Felucca's user slots, banks 1..4 */
#define JR_NALL (JR_NFACT + JR_NUSER)
enum { JR_VCF, JR_DCO, JR_FX, JR_NPAGE };
static uint8_t jr_page;                /* the knob page: JR_VCF JR_DCO JR_FX */
static uint8_t jr_patch;               /* pads: 0 SWITCHES, 1 PATCH */
static uint8_t jr_write;               /* 1: WRITE (BT) is choosing the U slot */
static uint8_t jr_group, jr_bank;      /* PATCH / GROUP / WRITE: the group 0..4 (A B C D U) and the bank chosen */
static uint8_t jr_dirty;               /* the patch was changed since it was loaded (the asterisk: the Juno's MANUAL) */
static uint16_t jr_dirty_of;           /* .. the patch that held for (another load, by any path, clears it) */
static const char *const JR_GRP[5] = {"A", "B", "C", "D", "U"};
static uint8_t jr_was;                 /* jr_active on the last pass */
static uint8_t jr_view, jr_hot, jr_view_t;   /* screen: 0 scope, 1 knob, 2 envelope; the control; frames left */
static char jr_name[16], jr_val[24];   /* the last control turned and its value (the knob view) */
#define JR_VIEW_T 50u                  /* ~1.5 s of knob / envelope view, then the scope again */
static const char *const JR_NV[8] = {"FREQ", "RES", "ENV", "KYBD", "VCF LFO", "HPF", "LFO RATE", "LFO DELAY"};
static const uint8_t JR_IV[8] = {P_E4, P_E5, P_ED_FLT, P_E7, P_LD_FLT, P_E6, P_LRATE, P_LFADE};
static const char *const JR_ND[8] = {"DCO LFO", "PWM", "SUB", "NOISE", "VCA LEVEL", "PORTA", "TUNE", ""};
static const uint8_t JR_ID[8] = {P_LD_PIT, P_E1, P_E2, P_E3, P_LEVEL, P_GLIDE, 0, 0};
static const char *const JR_NF[8] = {"VOLUME", "REVERB", "REV SIZE", "DELAY", "DLY TIME", "DLY FDBK", "DRIVE", "INSERT"};

static int jr_track(void) { return eng_idx(TSEL->eng_req) == ENGI_JUNO; }
static int jr_active(void)
{
    return jr_track() && ui.home && !ui.menu && !ui.confirm && !ui.layer && !ui.ly && !name_on();
}
static int jr_pwm_lfo(const track_t *t) { return t->p[P_LD_SHP] != 0; }   /* PWM in LFO mode */

/* the patch the track plays: a factory one (0..255) or a U slot (256..) */
static uint32_t jr_cur(const track_t *t)
{
    return t->user && t->user <= JR_NUSER ? JR_NFACT + t->user - 1u : t->preset % JR_NFACT;
}
/* patch idx's name (b holds 17); 0: no such patch (an empty U slot) */
static int jr_name_of(uint32_t idx, char *b)
{
    if (idx < JR_NFACT) {
        str_cpy(b, ENG_JUNO.presets[idx].name, 17);
        return 1;
    }
    if (idx < JR_NALL && jr_user_info(idx - JR_NFACT, b))
        return 1;
    str_cpy(b, "-", 17);
    return 0;
}
/* "A11" .. "D88", "U11" .. "U48" */
static void jr_label(uint32_t idx, char *b)
{
    b[0] = JR_GRP[(idx / 64u) % 5u][0];
    b[1] = (char)('1' + (idx / 8u) % 8u);
    b[2] = (char)('1' + idx % 8u);
    b[3] = 0;
}

/* the control turned and its value: the knob / envelope view (jr_draw) shows them large */
static void jr_say(const char *name, const param_desc_t *d, int32_t v)
{
    const char *unit;
    param_format(d, v, jr_val, &unit);
    str_cpy(jr_val + str_len(jr_val), unit, sizeof jr_val - str_len(jr_val));
    str_cpy(jr_name, name, sizeof jr_name);
}

static void jr_put(track_t *t, uint32_t id, int32_t v)
{
    if (t->p[id] == v)
        return;
    t->p[id] = (int16_t)v;
    (void)motion_capture(t, id, (int16_t)v);
    jr_dirty = 1;
    jr_dirty_of = (uint16_t)jr_cur(t);
    ui.force = 1;
}

/* a track parameter: s detents (accelerated), within [lo, hi] (lo > min: the depths, one way only) */
static void jr_step(track_t *t, const char *name, uint32_t id, int32_t s, uint32_t role, int32_t lo)
{
    const param_desc_t *d = track_desc(t, id);
    int32_t lo2 = lo > d->min ? lo : d->min;
    int32_t v = clamp(t->p[id] + (d->fmt == F_ENUM ? s : accel(role, s, d->max - lo2)), lo2, d->max);
    jr_put(t, id, v);
    jr_say(name, d, v);
}

/* a global parameter (the delay and reverb settings, TUNE): the same, on song.g */
static void jr_gstep(const char *name, uint32_t id, int32_t s, uint32_t role)
{
    const param_desc_t *d = &GP[id];
    int32_t v = clamp(song.g[id] + (d->fmt == F_ENUM ? s : accel(role, s, d->max - d->min)), d->min, d->max);
    song.g[id] = (int16_t)v;
    jr_say(name, d, v);
}

static void jr_turn(uint32_t j, int32_t s, uint32_t role)
{
    track_t *t = TSEL;
    jr_view = 1;
    jr_hot = (uint8_t)j;
    jr_view_t = JR_VIEW_T;
    if (jr_page == JR_VCF) {
        if (JR_IV[j] == P_ED_FLT) {                     /* ENV: the amount; its sign is the ENV +/- pad */
            int32_t neg = t->p[P_ED_FLT] < 0, m = neg ? -t->p[P_ED_FLT] : t->p[P_ED_FLT];
            m = clamp(m + accel(role, s, 64), 0, neg ? 64 : 63);
            jr_put(t, P_ED_FLT, neg ? -m : m);
            jr_say(neg ? "ENV -" : "ENV", track_desc(t, P_ED_FLT), m);
            return;
        }
        jr_step(t, JR_NV[j], JR_IV[j], s, role, JR_IV[j] == P_LD_FLT ? 0 : -32768);
        return;
    }
    if (jr_page == JR_FX) {
        switch (j) {
        case 0: {                                       /* VOLUME: the overall level (smk_input.h smk_master) */
            char v[8];
            smk_master = clamp(smk_master + s * 24, 0, 1023);
            fmt_int(v, smk_master * 100 / 1023);
            str_cpy(v + str_len(v), "%", sizeof v - str_len(v));
            str_cpy(jr_name, "VOLUME", sizeof jr_name);
            str_cpy(jr_val, v, sizeof jr_val);
            return;
        }
        case 1: jr_step(t, JR_NF[1], P_REV, s, role, 0); return;
        case 2: jr_gstep(JR_NF[2], G_RSIZE, s, role); return;
        case 3: jr_step(t, JR_NF[3], P_DLY, s, role, 0); return;
        case 4: jr_gstep(JR_NF[4], G_DTIME, s, role); return;
        case 5: jr_gstep(JR_NF[5], G_DFDBK, s, role); return;
        case 6: jr_step(t, JR_NF[6], P_DIST, s, role, 0); return;
        default: jr_step(t, JR_NF[7], P_ITYPE, s, role, 0); return;
        }
    }
    if (j == 6u) {                                      /* TUNE: global, in cents */
        song.g[G_TUNE] = (int16_t)clamp(song.g[G_TUNE] + s, GP[G_TUNE].min, GP[G_TUNE].max);
        jr_say("TUNE", &GP[G_TUNE], song.g[G_TUNE]);
        return;
    }
    if (j == 7u) {                                      /* (K8 of the DCO page: left empty) */
        jr_view = 0;
        jr_view_t = 0;
        return;
    }
    if (j == 1u) {                                      /* PWM: the width (MAN) or the LFO depth (LFO) */
        int lfo = jr_pwm_lfo(t);
        jr_step(t, lfo ? "PWM LFO" : "PWM", lfo ? P_LD_SHP : P_E1, s, role, 0);
        return;
    }
    jr_step(t, JR_ND[j], JR_ID[j], s, role, JR_ID[j] == P_LD_PIT ? 0 : -32768);
}

/* the 8 knobs: K1 (the HAL's virtual MASTER pot, free while the Jr-106 is active) and K2..K8 by their roles */
static void jr_knobs(void)
{
    static const uint8_t ROLE[8] = {EN_SELECT, EN_SELECT, EN_ALGO, EN_PRESET, EN_K1, EN_K2, EN_K3, EN_K4};
    uint32_t j;
    for (j = 0; j < 8u; j++) {
        int32_t s = j ? panel_enc(ROLE[j]) : fm1_enc_take(SMK_ENC_MASTER);
        if (s)
            jr_turn(j, s, ROLE[j]);
    }
}

static void jr_page_next(void)
{
    static const char *const N[JR_NPAGE] = {"VCF", "DCO", "FX"};
    jr_page = (uint8_t)((jr_page + 1u) % JR_NPAGE);
    ui_say("KNOBS: ", N[jr_page]);
}

/* WAVE (E0: 0 SAW, 1 PLS, 2 S+P, 3 OFF) from the PULSE and SAW switches */
static void jr_wave(track_t *t, int saw, int pls)
{
    jr_put(t, P_E0, saw && pls ? 2 : saw ? 0 : pls ? 1 : 3);
}

/* load patch idx: a factory one, or a U slot that holds a JUNO sound (an empty one says so) */
static int jr_load(uint32_t idx)
{
    char l[6], n[17];
    jr_label(idx, l);
    if (idx >= JR_NALL || !jr_name_of(idx, n)) {
        ui_say(l, idx >= JR_NALL ? " -" : " EMPTY");
        return 0;
    }
    if (idx < JR_NFACT)
        apply_preset_to(TSEL, idx);
    else if (up_load(idx - JR_NFACT) == 0)
        TSEL->user = (uint8_t)(idx - JR_NFACT + 1u);
    jr_dirty = 0;
    jr_group = (uint8_t)(idx / 64u);
    jr_bank = (uint8_t)((idx / 8u) % 8u);
    str_cpy(l + 3, " ", 2);
    ui_say(l, n);
    return 1;
}

/* < / > (and K4 on Felucca's pages): the patch before / after, the factory ones then the U slots that hold one */
static void jr_patch_step(int32_t d)
{
    uint32_t i = jr_cur(TSEL), n;
    char b[17];
    for (n = 0; n < JR_NALL; n++) {
        i = (i + (d > 0 ? 1u : JR_NALL - 1u)) % JR_NALL;
        if (i < JR_NFACT || jr_name_of(i, b))
            break;
    }
    jr_load(i);
}

/* GROUP (pad 3): A -> B -> C -> D -> U -> A, the same bank and number (as the Juno's GROUP button) */
static void jr_group_next(void)
{
    uint32_t pos = jr_cur(TSEL) % 64u;
    jr_group = (uint8_t)((jr_group + 1u) % 5u);
    if (jr_group == 4u && pos >= JR_NUSER) {           /* U has banks 1..4 */
        char l[4];
        jr_label(4u * 64u + pos, l);
        ui_say(l, ": U HAS BANKS 1-4");
        return;
    }
    jr_load(jr_group * 64u + pos);
}

/* WRITE: the sound as it is now into U slot k, named as the patch it came from */
static void jr_store(uint32_t k)
{
    track_t *t = TSEL;
    char n[17], l[4];
    int rc;
    jr_name_of(jr_cur(t), n);
    n[12] = 0;                                          /* (a user slot's name: 12 characters) */
    rc = up_store(k, n);
    jr_write = 0;
    jr_label(JR_NFACT + k, l);
    if (rc == 0 || rc == 3) {
        t->user = (uint8_t)(k + 1u);
        jr_dirty = 0;
        jr_group = 4;
        jr_bank = (uint8_t)(k / 8u);
        ui_say("WRITTEN ", l);
    } else {
        ui_say("WRITE FAILED ", l);
    }
}

/* BT tapped (ui_input.c): WRITE on / off while the Jr-106 is active -> 1 (the tap is taken) */
static int jr_write_key(void)
{
    if (!jr_active())
        return 0;
    jr_write ^= 1u;
    jr_patch = 0;
    if (jr_write) {
        uint32_t c = jr_cur(TSEL);
        jr_bank = (uint8_t)(c >= JR_NFACT ? (c - JR_NFACT) / 8u : 0u);
        ui_message("WRITE: U BANK, THEN NUMBER");
    } else {
        ui_message("WRITE CANCELLED");
    }
    return 1;
}

static void jr_pad(uint32_t p)
{
    track_t *t = TSEL;
    int32_t w = t->p[P_E0];
    int saw = w == 0 || w == 2, pls = w == 1 || w == 2;
    if (jr_write) {                                     /* WRITE: top row the U bank (1..4), bottom row the number */
        if (p < 8u) {
            static const char *const B[8] = {"1", "2", "3", "4", "5", "6", "7", "8"};
            if (p >= JR_NUSER / 8u) {
                ui_message("U HAS BANKS 1-4");
                return;
            }
            jr_bank = (uint8_t)p;
            ui_say("WRITE TO U BANK ", B[p]);
        } else {
            jr_store(jr_bank * 8u + (p - 8u));
        }
        return;
    }
    if (jr_patch) {                                     /* PATCH: the bank (top) and the number (bottom) */
        if (p < 8u) {
            static const char *const B[8] = {"1", "2", "3", "4", "5", "6", "7", "8"};
            char g[10] = {JR_GRP[jr_group % 5u][0], ' ', 'B', 'A', 'N', 'K', ' ', 0, 0, 0};
            if (jr_group == 4u && p >= JR_NUSER / 8u) {
                ui_message("U HAS BANKS 1-4");
                return;
            }
            jr_bank = (uint8_t)p;
            ui_say(g, B[p]);
        } else {
            jr_load(jr_group * 64u + jr_bank * 8u + (p - 8u));
        }
        return;
    }
    switch (p) {
    case 0:                                             /* KNOBS: the knob page */
        jr_page_next();
        break;
    case 1: {                                           /* RANGE: 16' -> 8' -> 4' -> 16' */
        int32_t r = t->p[P_TRANS] <= -12 ? 0 : t->p[P_TRANS] >= 12 ? 2 : 1;
        r = (r + 1) % 3;
        jr_put(t, P_TRANS, r == 0 ? -12 : r == 1 ? 0 : 12);
        ui_say("RANGE ", r == 0 ? "16'" : r == 1 ? "8'" : "4'");
        break;
    }
    case 2:                                             /* GROUP */
        jr_group_next();
        break;
    case 3:
        jr_wave(t, saw, !pls);
        ui_say("PULSE ", !pls ? "ON" : "OFF");
        break;
    case 4:
        jr_wave(t, !saw, pls);
        ui_say("SAW ", !saw ? "ON" : "OFF");
        break;
    case 5: {                                           /* PWM: LFO <-> MAN, the value carried over */
        int lfo = jr_pwm_lfo(t);
        int32_t v = lfo ? t->p[P_LD_SHP] : t->p[P_E1];
        if (v < 1)
            v = 1;                                      /* (a value: the mode is read from the state) */
        jr_put(t, P_LD_SHP, lfo ? 0 : clamp(v, 0, 63));
        jr_put(t, P_E1, lfo ? clamp(v, 0, 127) : 0);
        ui_say("PWM ", lfo ? "MAN" : "LFO");
        break;
    }
    case 6:
        jr_put(t, P_ED_FLT, clamp(-t->p[P_ED_FLT], -64, 63));
        ui_say("ENV ", t->p[P_ED_FLT] < 0 ? "-" : "+");
        break;
    case 7:
        jr_put(t, P_FTYPE, !t->p[P_FTYPE]);
        ui_say("VCA ", t->p[P_FTYPE] ? "GATE" : "ENV");
        break;
    case 8: case 9: case 10: case 11:
        jr_put(t, P_CHOR, (int32_t)(p - 8u));
        ui_say("CHORUS ", N_JUNO_CHO[p - 8u]);
        break;
    case 12:
        jr_put(t, P_LTRIG, !t->p[P_LTRIG]);
        ui_say("LFO TRIG ", N_LTRIG[t->p[P_LTRIG] ? 1 : 0]);
        break;
    case 13:
        jr_put(t, P_AHOLD, !t->p[P_AHOLD]);
        ui_say("HOLD ", t->p[P_AHOLD] ? "ON" : "OFF");
        break;
    case 14:
        jr_put(t, P_AMODE, t->p[P_AMODE] ? 0 : 1);
        ui_say("ARP ", t->p[P_AMODE] ? "ON" : "OFF");
        break;
    default: {                                          /* MANUAL: the ADSR where the faders stand */
        uint32_t i;
        for (i = 0; i < 4u; i++)
            jr_put(t, P_ATK + i, JR_FADER(i));
        ui_message("MANUAL: ADSR FROM THE FADERS");
        break;
    }
    }
}

/* fader i in the ENV bank (main.c smk_faders) */
static void jr_fader(uint32_t i, uint32_t v)
{
    static const char *const N[4] = {"ATTACK", "DECAY", "SUSTAIN", "RELEASE"};
    track_t *t = TSEL;
    jr_put(t, P_ATK + i, (int32_t)v);
    jr_say(N[i], track_desc(t, P_ATK + i), (int32_t)v);
    jr_view = 2;
    jr_hot = (uint8_t)i;
    jr_view_t = JR_VIEW_T;
}

/* once a pass of ui_input, before anything else reads the knobs: the pads, the knobs, KNOB BANK, PATCH, < >.
 * kb: KNOB BANK pressed (taken); home: PATCH tapped (BT_TAP: taken); lr: < or > (taken). -> 1: the Jr-106 is active */
static int jr_poll(uint32_t *kb, uint32_t *home, uint32_t *pressed, int32_t *lr)
{
    int on = jr_active();
    uint32_t hits, k, p;
    smk_k1_jr = (uint8_t)on;
    smk_pad_jr = (uint8_t)on;
    k = fm1__lock();
    hits = smk_pad_hits;
    smk_pad_hits = 0;
    fm1__unlock(k);
    if (!on) {
        if (jr_was)
            jr_patch = jr_write = 0;
        jr_was = 0;
        if (*home == BT_TAP && jr_track() && !ui.home && !ui.menu && !ui.confirm && !ui.layer && !ui.ly &&
            !name_on()) {                               /* on one of Felucca's pages (MIXER, CLOCK ..) of a JUNO */
            go_home();                                  /* track: PATCH goes straight back to the Jr-106 screen */
            *home = BT_NONE;
        }
        return 0;
    }
    jr_was = 1;
    if (*kb) {                                          /* KNOB BANK: the same as pad 1 */
        jr_page_next();
        *kb = 0;
    }
    if (*lr) {                                          /* < / >: the patches (not MIXER / CLOCK) */
        jr_patch_step(*lr);
        *lr = 0;
    }
    if (*home == BT_TAP) {
        *home = BT_NONE;
        if (jr_write) {
            jr_write = 0;
            ui_message("WRITE CANCELLED");
        } else {
            jr_patch ^= 1u;
            if (jr_patch)
                jr_group = (uint8_t)(jr_cur(TSEL) / 64u);
            ui_message(jr_patch ? "PADS: PATCH" : "PADS: SWITCHES");
        }
    }
    if (jr_patch && (*pressed & 1u << panel.btn[B_OCTDN])) {   /* PATCH: OCT- / OCT+ the group before / after */
        jr_group = (uint8_t)((jr_group + 4u) % 5u);     /* (and not the octave) */
        *pressed &= ~(1u << panel.btn[B_OCTDN]);
        ui_say("GROUP ", JR_GRP[jr_group]);
    }
    if (jr_patch && (*pressed & 1u << panel.btn[B_OCTUP])) {
        jr_group = (uint8_t)((jr_group + 1u) % 5u);
        *pressed &= ~(1u << panel.btn[B_OCTUP]);
        ui_say("GROUP ", JR_GRP[jr_group]);
    }
    for (p = 0; hits; p++, hits >>= 1)
        if (hits & 1u)
            jr_pad(p);
    jr_knobs();
    return 1;
}

/* the pad LEDs (ui_input.c smk_leds): each switch in its section's colour, full when on, a tenth when off */
static void jr_pad_leds(void)
{
    static const uint8_t C[6][3] = {{40, 120, 255}, {255, 80, 10}, {60, 220, 60}, {0, 200, 170}, {255, 160, 0}, {150, 70, 255}};
    static const uint8_t SEC[16] = {0, 0, 5, 0, 0, 0, 1, 2, 3, 3, 3, 3, 4, 5, 5, 5};   /* DCO VCF VCA CHO LFO SYS */
    static const uint8_t PG[JR_NPAGE][3] = {{255, 90, 0}, {255, 0, 0}, {0, 70, 255}};    /* KNOBS: VCF DCO FX */
    static const uint8_t GR[5][3] = {{255, 110, 20}, {255, 200, 0}, {60, 220, 60}, {0, 170, 255}, {200, 200, 200}};
    const track_t *t = TSEL;
    int32_t w = t->p[P_E0];
    uint32_t p, on, cur = jr_cur(t);
    for (p = 0; p < 16u; p++) {
        const uint8_t *c;
        uint8_t q[3];
        if (jr_write) {                                 /* WRITE: red, the U banks and the slot chosen */
            static const uint8_t R[3] = {255, 0, 0};
            c = R;
            on = p < 8u ? p == jr_bank : 1u;
            if (p < 8u && p >= JR_NUSER / 8u)
                on = 0, c = C[5];
        } else if (jr_patch) {
            c = C[5];
            on = p < 8u ? p == jr_bank : cur == jr_group * 64u + jr_bank * 8u + (p - 8u);
        } else {
            c = C[SEC[p]];
            switch (p) {
            case 0: c = PG[jr_page % JR_NPAGE]; on = 1; break;
            case 1: {                                   /* RANGE: 16' dim, 8' half, 4' full */
                int32_t r = t->p[P_TRANS] <= -12 ? 0 : t->p[P_TRANS] >= 12 ? 2 : 1;
                q[0] = (uint8_t)(C[0][0] * (r + 1) / 3);
                q[1] = (uint8_t)(C[0][1] * (r + 1) / 3);
                q[2] = (uint8_t)(C[0][2] * (r + 1) / 3);
                c = q;
                on = 1;
                break;
            }
            case 2: c = GR[(cur / 64u) % 5u]; on = 1; break;
            case 3: on = w == 1 || w == 2; break;
            case 4: on = w == 0 || w == 2; break;
            case 5: on = jr_pwm_lfo(t); break;
            case 6: on = t->p[P_ED_FLT] >= 0; break;
            case 7: on = !t->p[P_FTYPE]; break;
            case 8: case 9: case 10: case 11: on = t->p[P_CHOR] == (int32_t)(p - 8u); break;
            case 12: on = t->p[P_LTRIG] != 0; break;
            case 13: on = t->p[P_AHOLD] != 0; break;
            case 14: on = t->p[P_AMODE] != 0; break;
            default: on = 0; break;
            }
        }
        padled_set(p, (uint8_t)(on ? c[0] : c[0] / 10u), (uint8_t)(on ? c[1] : c[1] / 10u), (uint8_t)(on ? c[2] : c[2] / 10u));
    }
    fm1_led[SMK_BTN_KNOB_BANK] = jr_page != JR_VCF;     /* KNOB BANK lit: a page other than VCF */
}

/* ------------------------------------------------------------------ the screen --- */
/* 240 x 240: status (24), the red band with the name (42), the centre (110: the scope, or the knob / envelope /
 * patch view), the blue band with group, bank and the 7-segment LED (64). Each band is redrawn only when what it
 * shows changes (a hash of it); the centre every other frame, as Felucca's scope. */
#define JR_BLACK RGB(5, 5, 6)
#define JR_WHITE RGB(255, 255, 255)
#define JR_GRAY RGB(154, 150, 141)
#define JR_RED RGB(200, 16, 46)
#define JR_BLUE RGB(31, 79, 180)
#define JR_AMBER RGB(242, 180, 65)
#define JR_C_VCF RGB(255, 122, 69)         /* the page colours: VCF orange, DCO red, FX blue (pad 1 the same) */
#define JR_C_DCO RGB(255, 72, 72)
#define JR_C_FX RGB(86, 150, 255)
#define JR_PURPLE RGB(180, 156, 245)
#define JR_TEAL RGB(79, 209, 197)
#define JR_GRID RGB(16, 24, 20)
#define JR_TRACK RGB(28, 29, 33)
#define JR_LED_ON RGB(255, 59, 47)
#define JR_LED_OFF RGB(58, 11, 8)
static const uint16_t JR_PAGEC[JR_NPAGE] = {JR_C_VCF, JR_C_DCO, JR_C_FX};

static uint32_t jr_h(uint32_t h, uint32_t v) { return (h ^ v) * 16777619u; }
static uint32_t jr_hs(uint32_t h, const char *s) { while (*s) h = jr_h(h, (uint8_t)*s++); return h; }

static void jr_draw_status(void)
{
    static uint32_t last;
    static const char *const CH[4] = {"", "CH I", "CH II", "CH I+II"};
    static const char *const PGN[JR_NPAGE] = {"VCF", "DCO", "FX"};
    const track_t *t = TSEL;
    int32_t lvl = batt_shown(), arp = t->p[P_AMODE] != 0, x, ch = clamp(t->p[P_CHOR], 0, 3);
    const char *pg = jr_write ? "WRITE" : jr_patch ? "PATCH" : jr_view_t && jr_view == 2 ? "ENV" : PGN[jr_page % JR_NPAGE];
    uint16_t pc = jr_write ? JR_LED_ON : jr_patch ? JR_PURPLE : jr_view_t && jr_view == 2 ? JR_WHITE : JR_PAGEC[jr_page % JR_NPAGE];
    uint32_t h = jr_h(jr_h(jr_hs(jr_h(jr_h(2166136261u, (uint32_t)lvl), (uint32_t)arp), pg), ui.msg_t ? 1u : 0u), (uint32_t)ch);
    if (ui.msg_t)
        h = jr_hs(h, ui.msg);
    if (h == last && !ui.force)
        return;
    last = h;
    cv_begin(240, 24, JR_BLACK);
    cv_alpha(5, (int32_t)(24u - JR_LOGO_H) / 2, JR_LOGO_W, JR_LOGO_H, JR_LOGO, ramp(JR_WHITE, JR_BLACK));   /* the logo */
    cv_icon_mid(HEAD_BAT_X, 12, 24, batt_icon(lvl), JR_WHITE, JR_BLACK);
    if (ui.msg_t) {                                     /* a message (a pad, a button): after the logo */
        int32_t x0 = 10 + (int32_t)JR_LOGO_W;
        cv_text_in(x0, CAP_IN(S, 24), HEAD_BAT_X - 6 - x0, &AF_S, ui.msg, JR_WHITE, JR_BLACK);
    } else {
        x = HEAD_BAT_X - 6;
        x = cv_text_r(x, CAP_IN(S, 24), &AF_S, pg, pc, JR_BLACK) - 8;
        if (arp) {
            x = cv_text_r(x, CAP_IN(S, 24), &AF_S, "ARP", JR_AMBER, JR_BLACK) - 10;
            cv_rrect(x + 1, 9, 6, 6, 3, JR_AMBER, JR_BLACK);
            x -= 6;
        }
        if (ch)                                         /* the chorus mode */
            cv_text_r(x, CAP_IN(S, 24), &AF_S, CH[ch], JR_TEAL, JR_BLACK);
    }
    cv_blit(0, 0);
}

static void jr_draw_name(void)
{
    static uint32_t last;
    const track_t *t = TSEL;
    uint32_t cur = jr_cur(t);
    int dirty = jr_dirty && jr_dirty_of == cur;
    char b[24];
    uint32_t h;
    jr_name_of(cur, b);
    h = jr_h(jr_hs(jr_h(2166136261u, cur), b), (uint32_t)dirty);
    if (h == last && !ui.force)
        return;
    last = h;
    if (dirty)                                          /* changed: the asterisk (the Juno's MANUAL) */
        str_cpy(b + str_len(b), "*", sizeof b - str_len(b));
    cv_begin(240, 42, JR_RED);
    if (text_w(&AF_J, b) <= 226)                        /* the whole name, upper and lower case (AF_J, Rajdhani) */
        cv_text(8, CAP_IN(J, 42), &AF_J, b, JR_WHITE);
    else
        cv_text(8, CAP_IN(M, 42), &AF_M, b, JR_WHITE);
    cv_blit(0, 24);
}

/* one 7-segment digit: the unlit segments (a dark "8") and the lit ones */
static void jr_seg7(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t d)
{
    static const uint8_t M[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
    const int32_t t = 5, hh = h / 2;
    const int16_t S[7][4] = {
        {(int16_t)(x + t), (int16_t)y, (int16_t)(w - 2 * t), t},                   /* a */
        {(int16_t)(x + w - t), (int16_t)(y + t), t, (int16_t)(hh - t)},            /* b */
        {(int16_t)(x + w - t), (int16_t)(y + hh + 1), t, (int16_t)(hh - t)},       /* c */
        {(int16_t)(x + t), (int16_t)(y + h - t + 1), (int16_t)(w - 2 * t), t},     /* d */
        {(int16_t)x, (int16_t)(y + hh + 1), t, (int16_t)(hh - t)},                 /* e */
        {(int16_t)x, (int16_t)(y + t), t, (int16_t)(hh - t)},                      /* f */
        {(int16_t)(x + t), (int16_t)(y + hh - t / 2), (int16_t)(w - 2 * t), t},    /* g */
    };
    uint32_t k, m = M[d % 10u];
    for (k = 0; k < 7u; k++)
        cv_rect(S[k][0], S[k][1], S[k][2], S[k][3], (m >> k) & 1u ? JR_LED_ON : JR_LED_OFF);
}

static void jr_draw_bank(void)
{
    static uint32_t last;
    static const char *const D[8] = {"1", "2", "3", "4", "5", "6", "7", "8"};
    static const char *const MODEL[5] = {"JUNO-106", "JUNO-106", "JUNO-60", "JUNO-60", "USER"};
    const track_t *t = TSEL;
    uint32_t cur = jr_cur(t);
    uint32_t idx = jr_write ? JR_NFACT + jr_bank * 8u + cur % 8u : jr_patch ? jr_group * 64u + jr_bank * 8u + cur % 8u : cur;
    uint32_t grp = (idx / 64u) % 5u, bank = (idx % 64u) / 8u, num = idx % 8u, h;
    char b[12];
    h = jr_h(jr_h(jr_h(2166136261u, idx), jr_patch), jr_write);
    if (h == last && !ui.force)
        return;
    last = h;
    cv_begin(240, 64, JR_BLUE);
    str_cpy(b, "GROUP ", sizeof b);
    str_cpy(b + 6, JR_GRP[grp], sizeof b - 6);
    cv_text(12, 9, &AF_S, b, JR_WHITE);
    cv_text_r(146, 9, &AF_S, MODEL[grp], JR_WHITE, JR_BLUE);
    str_cpy(b, "BANK ", sizeof b);
    str_cpy(b + 5, D[bank], sizeof b - 5);
    cv_text(12, 22, &AF_K, b, JR_WHITE);                /* (AF_K: Rajdhani, 32 px) */
    cv_rect(158, 8, 76, 48, RGB(11, 11, 12));
    jr_seg7(166, 14, 26, 36, bank + 1u);
    jr_seg7(200, 14, 26, 36, num + 1u);
    cv_blit(0, 176);
}

/* 0..100: knob j of the page shown */
static int32_t jr_norm(const track_t *t, uint32_t j)
{
    uint32_t id;
    const param_desc_t *d;
    int32_t v, lo;
    if (jr_page == JR_VCF) {
        id = JR_IV[j];
        if (id == P_ED_FLT)
            return (t->p[P_ED_FLT] < 0 ? -t->p[P_ED_FLT] : t->p[P_ED_FLT]) * 100 / 64;
    } else if (jr_page == JR_FX) {
        static const uint8_t G[8] = {0, 0, G_RSIZE, 0, G_DTIME, G_DFDBK, 0, 0};
        static const uint8_t P[8] = {0, P_REV, 0, P_DLY, 0, 0, P_DIST, P_ITYPE};
        if (j == 0u)
            return clamp(smk_master, 0, 1023) * 100 / 1023;
        if (G[j]) {
            d = &GP[G[j]];
            v = clamp(song.g[G[j]], d->min, d->max);
            return d->max > d->min ? (v - d->min) * 100 / (d->max - d->min) : 0;
        }
        id = P[j];
    } else {
        if (j == 6u)
            return (song.g[G_TUNE] + 50);
        if (j == 7u)
            return 0;
        id = j == 1u && jr_pwm_lfo(t) ? P_LD_SHP : JR_ID[j];
    }
    d = track_desc(t, id);
    lo = id == P_LD_PIT || id == P_LD_FLT || id == P_LD_SHP ? 0 : d->min;
    v = clamp(t->p[id], lo, d->max);
    return d->max > lo ? (v - lo) * 100 / (d->max - lo) : 0;
}

static void jr_center_scope(void)
{
    static int16_t snap[SCOPE_N] __attribute__((section(".pool")));
    uint32_t w = scope_w, i, trig = 0;
    int32_t x, py = 55, peak = 1500;
    for (x = 12; x < 240; x += 24)
        cv_rect(x, 0, 1, 110, JR_GRID);
    for (x = 11; x < 110; x += 22)
        cv_rect(0, x, 240, 1, JR_GRID);
    for (i = 0; i < SCOPE_N; i++) {
        snap[i] = scope_buf[(w + i) & (SCOPE_N - 1u)];
        if (snap[i] > peak)
            peak = snap[i];
        else if (-snap[i] > peak)
            peak = -snap[i];
    }
    for (i = 1; i < SCOPE_N - 240u; i++)
        if (snap[i - 1] < 0 && snap[i] >= 0) {
            trig = i;
            break;
        }
    for (x = 0; x < 224; x++) {
        int32_t y = 55 - snap[trig + (uint32_t)x] * 46 / peak;
        if (x)
            cv_line_t(8 + x - 1, py, 8 + x, y, JR_WHITE, 2);
        py = y;
    }
}

static void jr_center_knobs(void)
{
    static const char *const L[JR_NPAGE][8] = {{"FRQ", "RES", "ENV", "KYB", "LFO", "HPF", "RTE", "DLY"},
                                               {"LFO", "PWM", "SUB", "NOI", "LVL", "POR", "TUN", ""},
                                               {"VOL", "REV", "SIZ", "DLY", "TIM", "FBK", "DRV", "INS"}};
    const track_t *t = TSEL;
    uint32_t pg = jr_page % JR_NPAGE, k;
    uint16_t col = JR_PAGEC[pg];
    cv_text(10, 4, &AF_M, jr_name, col);
    cv_text_r(232, 4, &AF_M, jr_val, JR_WHITE, JR_BLACK);
    for (k = 0; k < 8u; k++) {
        int32_t x = 8 + (int32_t)k * 28, n = jr_norm(t, k), hgt = 62 * n / 100, hot = k == jr_hot;
        uint16_t c = pg == JR_VCF && k >= 6u ? JR_AMBER : col;
        if (!L[pg][k][0])
            continue;                                   /* (an empty knob: no bar) */
        cv_rect(x + 8, 26, 12, 62, hot ? JR_WHITE : JR_TRACK);
        cv_rect(x + 10, 28, 8, 58, JR_TRACK);
        cv_rect(x + 10, 86 - hgt * 58 / 62, 8, hgt * 58 / 62, c);
        cv_text_in(x, 92, 28, &AF_S, L[pg][k], hot ? JR_WHITE : JR_GRAY, JR_BLACK);
    }
}

static void jr_center_env(void)
{
    const track_t *t = TSEL;
    int32_t a = 6 + t->p[P_ATK] * 50 / 127, d = 6 + t->p[P_DEC] * 50 / 127, r = 6 + t->p[P_REL] * 50 / 127;
    int32_t top = 22, bot = 92, s = bot - t->p[P_SUS] * (bot - top) / 127;
    int32_t x0 = 12, x1 = x0 + a, x2 = x1 + d, x3 = 228 - r, x4 = 228;
    cv_text(10, 4, &AF_M, jr_name, JR_WHITE);
    cv_text_r(232, 4, &AF_M, jr_val, JR_AMBER, JR_BLACK);
    cv_rect(8, bot, 224, 1, JR_TRACK);
    cv_line_t(x0, bot, x1, top, jr_hot == 0u ? JR_AMBER : JR_WHITE, jr_hot == 0u ? 3 : 2);
    cv_line_t(x1, top, x2, s, jr_hot == 1u ? JR_AMBER : JR_WHITE, jr_hot == 1u ? 3 : 2);
    cv_line_t(x2, s, x3, s, jr_hot == 2u ? JR_AMBER : JR_WHITE, jr_hot == 2u ? 3 : 2);
    cv_line_t(x3, s, x4, bot, jr_hot == 3u ? JR_AMBER : JR_WHITE, jr_hot == 3u ? 3 : 2);
}

/* the 8 patches of the bank chosen (PATCH), or the 8 U slots of the bank chosen (WRITE: red) */
static void jr_center_patch(void)
{
    const track_t *t = TSEL;
    uint32_t k, cur = jr_cur(t), base = jr_write ? JR_NFACT + jr_bank * 8u : jr_group * 64u + jr_bank * 8u;
    for (k = 0; k < 8u; k++) {
        uint32_t idx = base + k;
        int32_t x = k < 4u ? 6 : 122, y = 6 + (int32_t)(k % 4u) * 25;
        char n[17], l[4];
        int cur1 = idx == cur, has = jr_name_of(idx, n);
        jr_label(idx, l);
        if (cur1)
            cv_rrect(x, y, 112, 22, 4, jr_write ? RGB(70, 14, 20) : RGB(42, 35, 56), JR_BLACK);
        cv_text(x + 4, y + CAP_IN(S, 22), &AF_S, l + 1, jr_write ? JR_LED_ON : cur1 ? JR_LED_ON : JR_GRAY);
        cv_text(x + 26, y + CAP_IN(S, 22), &AF_S, has ? n : "(empty)", cur1 ? JR_WHITE : has ? JR_GRAY : JR_TRACK);
    }
}

static void jr_draw_center(void)
{
    uint32_t v = jr_patch || jr_write ? 3u : jr_view_t ? jr_view : 0u;
    if (!ui.force && (ui.frame & 1u))
        return;
    cv_begin(240, 110, JR_BLACK);
    if (v == 3u)
        jr_center_patch();
    else if (v == 2u)
        jr_center_env();
    else if (v == 1u)
        jr_center_knobs();
    else
        jr_center_scope();
    cv_blit(0, 66);
}

/* at power-on (main.c, after the session restored): the Jr-106 is one instrument. Track 1 plays JUNO (an old session
 * with another engine goes back to A11) with its patch loaded again, as the Juno at power-on (changes that were not
 * written are gone); tracks 2..4 are muted; HOME on the Jr-106 screen */
static void jr_boot(void)
{
    uint32_t i;
    for (i = 0; i < NTRK; i++) {
        track_t *t = &trk[i];
        if (eng_idx(t->eng_req) != ENGI_JUNO)
            set_engine_of(t, ENGI_JUNO);
        else if (!i) {
            char n[17];
            if (t->user && t->user <= JR_NUSER && jr_user_info(t->user - 1u, n))
                (void)up_load(t->user - 1u);
            else
                apply_preset_to(t, t->preset % JR_NFACT);
        }
        if (i)
            t->p[P_MUTE] = 1;
    }
    song.sel = 0;
    jr_group = (uint8_t)(jr_cur(TSEL) / 64u);
    jr_bank = (uint8_t)((jr_cur(TSEL) / 8u) % 8u);
    ui.home = 1;
    ui.force = 1;
}

/* the whole screen (ui_draw.c ui_draw_page, on HOME with a JUNO track) */
static void jr_draw(void)
{
    uint8_t mono = ux.mono, light = ux.light;
    if (mono || light) {                                /* the Jr-106 screen keeps its colours in any palette (GREY */
        ux.mono = ux.light = 0;                         /* and MONO would grey the text): the text ramps in colour */
        ux.gen++;
    }
    jr_draw_status();
    jr_draw_name();
    jr_draw_center();
    jr_draw_bank();
    if (mono || light) {
        ux.mono = mono;
        ux.light = light;
        ux.gen++;
    }
    if (ui.msg_t && !--ui.msg_t && ui.msg2[0]) {        /* (the timers Felucca's drawing runs) */
        str_cpy(ui.msg, ui.msg2, sizeof ui.msg);
        ui.msg2[0] = 0;
        ui.msg_t = 60;
    }
    if (ui.bpm_t)
        ui.bpm_t--;
    if (ui.hot_t)
        ui.hot_t--;
    if (ui.help_t)
        ui.help_t--;
    if (jr_view_t && !--jr_view_t)
        jr_view = 0;
    ui.force = 0;
}
#else
#define JR106 0
#endif
