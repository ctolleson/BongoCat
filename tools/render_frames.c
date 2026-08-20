/*
 * render_frames.c
 *
 * Host-side preview generator for the bongo cat frames. Renders each of the
 * four frames from ../Core/Inc/bongo_frames.h exactly as they appear on the
 * 128x64 OLED (the 128x40 cat centered vertically at y = 12), and writes:
 *
 *   docs/frames.txt                 - ASCII preview of all four frames
 *   docs/frame_<name>.bmp           - one 24-bit BMP per frame (scaled)
 *
 * The BMPs are converted to PNG by tools/render_frames.sh (via `sips`).
 *
 * Build & run from the project root:
 *   cc -std=c11 -I Core/Inc -o /tmp/render_frames tools/render_frames.c
 *   /tmp/render_frames
 */
#include <stdio.h>
#include <stdint.h>
#include "bongo_frames.h"

#define PANEL_W   128
#define PANEL_H   64
#define FRAME_Y   ((PANEL_H - BONGO_FRAME_H) / 2)   /* = 12, matches firmware */
#define SCALE     4                                  /* BMP upscale factor    */

struct frame { const char *name; const uint8_t *data; };

static const struct frame frames[] = {
    { "paws_on_air",       bongo_paws_on_air       },
    { "left_paw_on_table", bongo_left_paw_on_table },
    { "right_paw_on_table",bongo_right_paw_on_table},
    { "paws_on_table",     bongo_paws_on_table     },
};
#define NFRAMES (int)(sizeof(frames) / sizeof(frames[0]))

/* Value of the frame's pixel mapped onto the full 128x64 panel. */
static int panel_pixel(const uint8_t *data, int x, int y)
{
    int fy = y - FRAME_Y;
    if (fy < 0 || fy >= BONGO_FRAME_H || x < 0 || x >= BONGO_FRAME_W) {
        return 0;
    }
    int byteWidth = (BONGO_FRAME_W + 7) / 8;
    uint8_t byte = data[fy * byteWidth + x / 8];
    return (byte >> (7 - (x % 8))) & 1;
}

static void write_ascii(FILE *f)
{
    for (int k = 0; k < NFRAMES; k++) {
        fprintf(f, "=== %s (128x40, shown centered on 128x64) ===\n",
                frames[k].name);
        for (int y = 0; y < BONGO_FRAME_H; y++) {
            for (int x = 0; x < BONGO_FRAME_W; x++) {
                int byteWidth = (BONGO_FRAME_W + 7) / 8;
                uint8_t byte = frames[k].data[y * byteWidth + x / 8];
                int on = (byte >> (7 - (x % 8))) & 1;
                fputc(on ? '#' : ' ', f);
            }
            fputc('\n', f);
        }
        fputc('\n', f);
    }
}

static void put_u32le(FILE *f, uint32_t v) { fputc(v, f); fputc(v>>8, f); fputc(v>>16, f); fputc(v>>24, f); }
static void put_u16le(FILE *f, uint16_t v) { fputc(v, f); fputc(v>>8, f); }

static void write_bmp(const struct frame *fr)
{
    int W = PANEL_W * SCALE, H = PANEL_H * SCALE;
    int rowSize = ((24 * W + 31) / 32) * 4;
    int imageSize = rowSize * H;

    char path[128];
    snprintf(path, sizeof(path), "docs/frame_%s.bmp", fr->name);
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); return; }

    /* BITMAPFILEHEADER */
    fputc('B', f); fputc('M', f);
    put_u32le(f, 14 + 40 + imageSize);   /* file size */
    put_u16le(f, 0); put_u16le(f, 0);    /* reserved  */
    put_u32le(f, 14 + 40);               /* pixel data offset */
    /* BITMAPINFOHEADER */
    put_u32le(f, 40);
    put_u32le(f, W);
    put_u32le(f, H);
    put_u16le(f, 1);                     /* planes */
    put_u16le(f, 24);                    /* bpp    */
    put_u32le(f, 0);                     /* BI_RGB */
    put_u32le(f, imageSize);
    put_u32le(f, 2835); put_u32le(f, 2835); /* ~72 DPI */
    put_u32le(f, 0); put_u32le(f, 0);

    int pad = rowSize - W * 3;
    /* BMP rows are bottom-up. */
    for (int iy = H - 1; iy >= 0; iy--) {
        int y = iy / SCALE;
        for (int ix = 0; ix < W; ix++) {
            int x = ix / SCALE;
            int on = panel_pixel(fr->data, x, y);
            uint8_t v = on ? 0xFF : 0x00;   /* white on black, like the OLED */
            fputc(v, f); fputc(v, f); fputc(v, f);  /* B G R */
        }
        for (int p = 0; p < pad; p++) fputc(0, f);
    }
    fclose(f);
    printf("wrote %s (%dx%d)\n", path, W, H);
}

int main(void)
{
    FILE *txt = fopen("docs/frames.txt", "w");
    if (!txt) { perror("docs/frames.txt"); return 1; }
    write_ascii(txt);
    fclose(txt);
    printf("wrote docs/frames.txt\n");

    for (int k = 0; k < NFRAMES; k++) {
        write_bmp(&frames[k]);
    }
    return 0;
}
