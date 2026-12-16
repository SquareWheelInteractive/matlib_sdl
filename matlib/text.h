#pragma once

#include <stddef.h>
#include "../external/stb_truetype.h"

#define TEXT_ATLAS      512
#define TEXT_CHAR_FIRST 32
#define TEXT_CHAR_COUNT 96
#define TEXT_MAX_CHARS  1024

typedef struct {
    stbtt_bakedchar cdata[TEXT_CHAR_COUNT];
    unsigned int tex, vao, vbo, prog;
    int proj_loc, color_loc;
    float line_height;
} TextFont;

int text_font_load(TextFont *font, const char *ttf_path, float pixel_height);
void begin_text(TextFont *font, int w, int h);
void draw_text_format(TextFont *font, float x, float y, float r, float g, float b, float a, const char *fmt, ...);
void end_text(TextFont *font);
void text_font_free(TextFont *font);
