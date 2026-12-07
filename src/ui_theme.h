/*
 * Stage UI Theme & Palette for Resona Box (320x172, 1.7" RGB565 display).
 * High-contrast dark palette with maximally distinct per-module colors.
 * GPL-3.0 licensed.
 */
#ifndef STAGE_UI_THEME_H
#define STAGE_UI_THEME_H

#include <stdint.h>
#include <resona/module.h>

#define UI_W 320
#define UI_H 172

/* Core surfaces */
#define COL_BG          RESONA_RGB(8, 10, 15)     /* #080A0F deep obsidian */
#define COL_SURFACE     RESONA_RGB(19, 24, 34)    /* #131822 elevated card */
#define COL_SURFACE_DIM RESONA_RGB(13, 17, 25)    /* #0D1119 recessed/off card */
#define COL_BORDER      RESONA_RGB(40, 50, 68)    /* #283244 subtle divider */
#define COL_TRACK       RESONA_RGB(34, 42, 56)    /* #222A38 bar track */

/* Focus & editing surfaces */
#define COL_FOCUS_BG    RESONA_RGB(22, 34, 48)    /* #162230 crisp focus fill */
#define COL_EDIT_BG     RESONA_RGB(48, 34, 10)    /* #30220A amber-tinted edit */
#define COL_DANGER_BG   RESONA_RGB(56, 14, 24)    /* #380E18 crimson tint */
#define COL_OK_BG       RESONA_RGB(12, 44, 28)    /* #0C2C1C emerald tint */

/* Typography & focus */
#define COL_INK         RESONA_RGB(248, 250, 252) /* #F8FAFC pure white */
#define COL_FOCUS       RESONA_RGB(255, 255, 255) /* #FFFFFF crisp white focus ring */
#define COL_SILVER      RESONA_RGB(174, 184, 200) /* #AEB8C8 secondary label */
#define COL_MUTED       RESONA_RGB(98, 108, 126)  /* #626C7E dim/off text */

/* Semantic accents */
#define COL_CYAN        RESONA_RGB(6, 182, 212)   /* #06B6D4 EQ / RPK */
#define COL_AMBER       RESONA_RGB(245, 158, 11)  /* #F59E0B edit / browse */
#define COL_GREEN       RESONA_RGB(34, 197, 94)   /* #22C55E active / saved */
#define COL_RED         RESONA_RGB(244, 63, 94)   /* #F43F5E bypass / clip / E2 */

/* Per-module distinct accents (GATE -> COMP -> NAM -> AMP -> CAB) */
#define COL_ENG_GATE    RESONA_RGB(34, 197, 94)   /* #22C55E Emerald Green */
#define COL_ENG_COMP    RESONA_RGB(59, 130, 246)  /* #3B82F6 Electric Blue */
#define COL_ENG_NAM     RESONA_RGB(244, 63, 94)   /* #F43F5E Crimson Red */
#define COL_ENG_AMP     RESONA_RGB(245, 158, 11)  /* #F59E0B Warm Gold */
#define COL_ENG_CAB     RESONA_RGB(168, 85, 247)  /* #A855F7 Vivid Violet */
#define COL_ENG_RPK     RESONA_RGB(6, 182, 212)   /* #06B6D4 Bright Cyan */

/* Deep tinted card fills for active modules */
#define COL_ENG_GATE_BG RESONA_RGB(11, 46, 26)    /* #0B2E1A deep forest */
#define COL_ENG_COMP_BG RESONA_RGB(14, 34, 66)    /* #0E2242 deep navy */
#define COL_ENG_NAM_BG  RESONA_RGB(56, 14, 26)    /* #380E1A deep wine */
#define COL_ENG_AMP_BG  RESONA_RGB(54, 35, 8)     /* #362308 deep amber */
#define COL_ENG_CAB_BG  RESONA_RGB(38, 18, 61)    /* #26123D deep plum */
#define COL_ENG_RPK_BG  RESONA_RGB(10, 43, 54)    /* #0A2B36 deep teal */

#endif /* STAGE_UI_THEME_H */
