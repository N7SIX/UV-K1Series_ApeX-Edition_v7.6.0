/*
 * waterfall.c - UV-K1 Series Spectrum Waterfall Display
 * 
 * displays a rolling FFT magnitude history taking the bottom 1/4 of the LCD
 * (rows 48-63 of 64 total), while the top 3/4 shows the spectrum analyzer.
 *
 * Compiled with: UV-K1Series_ApeX-Edition_v7.6.0
 *
 * LCD Layout (64 rows total):
 *   Rows 0-47:  Spectrum display (3/4) - existing functionality
 *   Rows 48-63: Waterfall display (1/4) - new implementation
 */

#ifndef WATERFALL_H
#define WATERFALL_H

#include <stdint.h>
#include <stdbool.h>
#include "spectrum.h"

/* Waterfall configuration */
#define WATERFALL_LCD_WIDTH     128    /* LCD width in pixels */
#define WATERFALL_HISTORY_LINES 16     /* 1/4 of 64-row LCD */
#define WATERFALL_MAX_COLS     128     /* Width in frequency bins */
#define WATERFALL_COLOR_LEVELS 8       /* 8 color levels */

/* Color palette: 0=blue(weakest), 7=red(strongest) */
static const uint8_t waterfall_palette[8] = {
    0x00, /* Level 0: Blue - weakest */
    0x11, /* Level 1: Dark blue */
    0x22, /* Level 1.5 */
    0x33, /* Level 2: Light blue */
    0x44, /* Level 3: Cyan */
    0x55, /* Level 4: Green */
    0x66, /* Level 5: Yellow */
    0x77  /* Level 6: Orange/Red - strongest */
    /* Level 7 would be 0x88 but we only use 0-7 */
};

/* Waterfall state structure */
typedef struct {
    uint8_t history[WATERFALL_HISTORY_LINES][WATERFALL_WIDTH];
    /* RGB565 or LCD color values per history line per column */
    uint8_t  min_level[WATERFALL_WIDTH];
    /* Minimum RSSI value per column (for contrast) */
    uint8_t  max_level[WATERFALL_WIDTH];
    /* Maximum RSSI value per column (for scaling) */
    uint8_t  scroll_pos;
    /* Horizontal scroll position in columns */
    uint32_t sweep_count;
    /* Total number of sweeps displayed */
} waterfall_t;

/* External waterfall state (defined in spectrum.c or main.c) */
extern waterfall_t waterfall;

/* Function prototypes */
void waterfall_init(void);
void waterfall_update(uint16_t *rssi_history, uint16_t measurements);
void waterfall_draw(void);

#endif /* WATERFALL_H */

/*
 * waterfall_init - Initialize the waterfall state.
 * Resets all history, min/max levels, and scroll position.
 */
void waterfall_init(void) {
    waterfall_t *w = &waterfall;

    /* Clear history buffer */
    memset(w->history, 0, sizeof(w->history));

    /* Initialize min/max levels */
    for (int i = 0; i < WATERFALL_WIDTH; i++) {
        w->min_level[i] = 255;
        w->max_level[i] = 0;
    }

    /* Reset scroll position */
    w->scroll_pos = 0;

    /* Reset sweep counter */
    w->sweep_count = 0;
}

/*
 * waterfall_update - Update the waterfall with new spectrum data.
 *
 * Called after each spectrum sweep to add a new line to the waterfall.
 */
void waterfall_update(uint16_t *rssi_history, uint16_t measurements) {
    waterfall_t *w = &waterfall;

    /* Clamp measurements to valid range */
    if (measurements > WATERFALL_WIDTH) {
        measurements = WATERFALL_WIDTH;
    }

    /* Update min/max levels for each column */
    for (int i = 0; i < measurements; i++) {
        uint16_t rssi = rssi_history[i];

        /* Scale RSSI to color level (0-7) */
        /* RSSI range: 0-65535, map to 0-7 */
        uint8_t color_level = 0;
        if (rssi > 0) {
            /* Logarithmic scaling for better visibility */
            uint32_t log_val = (uint32_t)rssi >> 8;  /* Rough log scale */
            if (log_val > 500) log_val = 500;
            color_level = (uint8_t)((log_val * 7) / 500);
            if (color_level > 7) color_level = 7;
        }

        /* Update maximum level */
        if (color_level > w->max_level[i]) {
            w->max_level[i] = color_level;
        }

        /* Update minimum level (only if not yet set) */
        if (w->min_level[i] == 255) {
            w->min_level[i] = color_level;
        } else if (color_level < w->min_level[i]) {
            w->min_level[i] = color_level;
        }

        /* Store color level in history */
        w->history[w->scroll_pos][i] = color_level;
    }

    /* Advance scroll position */
    w->scroll_pos++;
    if (w->scroll_pos >= WATERFALL_WIDTH) {
        w->scroll_pos = 0;
    }

    /* Increment sweep counter */
    w->sweep_count++;
}

/*
 * waterfall_draw - Render the waterfall to the LCD.
 *
 * Draws the waterfall in the bottom 1/4 of the LCD (rows 48-63).
 * The top 3/4 shows the spectrum analyzer.
 */
void waterfall_draw(void) {
    waterfall_t *w = &waterfall;
    uint8_t x, y, color;

    /* Draw each history line */
    for (int line = 0; line < WATERFALL_HISTORY_LINES; line++) {
        int y = 48 + line;  /* Start at row 48 (1/4 from bottom) */

        /* Skip if outside LCD */
        if (y >= 64) break;

        /* Draw each column */
        for (int col = 0; col < WATERFALL_WIDTH; col++) {
            /* Calculate source column with scroll */
            int src_col = (col + w->scroll_pos) % WATERFALL_WIDTH;

            /* Get color level */
            color = w->history[line][src_col];

            /* Draw pixel */
            if (color > 0) {
                /* Use palette color */
                uint8_t lcd_color = waterfall_palette[color];
                UI_DrawPixel(col, y, lcd_color);
            }
        }
    }
}