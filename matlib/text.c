#include "text.h"

#include "../external/glad/glad.h"
#include "mat_misc.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <stdbool.h>

#define STB_TRUETYPE_IMPLEMENTATION
#include "../external/stb_truetype.h"

static unsigned int text__compile(GLenum type, const char *src) {
    unsigned int s = glCreateShader(type);
    glShaderSource(s, 1, &src, NULL);
    glCompileShader(s);
    int ok;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512];
        glGetShaderInfoLog(s, sizeof log, NULL, log);
        fprintf(stderr, "text shader error: %s\n", log);
    }
    return s;
}

int text_font_load(TextFont *font, const char *ttf_path, float pixel_height) {
    unsigned char *ttf = (unsigned char*)get_file_content(ttf_path);
    if (!ttf) {
        fprintf(stderr, "text: can't read %s\n", ttf_path);
        return 0;
    }

    unsigned char *bitmap = (unsigned char *)malloc(TEXT_ATLAS * TEXT_ATLAS);
    int r = stbtt_BakeFontBitmap(ttf, 0, pixel_height, bitmap, TEXT_ATLAS, TEXT_ATLAS,
                                 TEXT_CHAR_FIRST, TEXT_CHAR_COUNT, font->cdata);
    free(ttf);
    if (r <= 0) {
        fprintf(stderr, "text: atlas too small for %.0fpx (%d)\n", pixel_height, r);
        free(bitmap);
        return 0;
    }
    font->line_height = pixel_height;

    int prev_align;
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &prev_align);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

    glGenTextures(1, &font->tex);
    glBindTexture(GL_TEXTURE_2D, font->tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, TEXT_ATLAS, TEXT_ATLAS, 0,
                 GL_RED, GL_UNSIGNED_BYTE, bitmap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);

    glPixelStorei(GL_UNPACK_ALIGNMENT, prev_align);
    free(bitmap);

    const char *vs =
        "#version 330 core\n"
        "layout(location=0) in vec2 v_pos;\n"
        "layout(location=1) in vec2 v_uv;\n"
        "uniform mat4 proj;\n"
        "out vec2 uv;\n"
        "void main(){ uv = v_uv; gl_Position = proj * vec4(v_pos, 0.0, 1.0); }\n";
    const char *fs =
        "#version 330 core\n"
        "in vec2 uv;\n"
        "uniform sampler2D u_tex;\n"
        "uniform vec4 text_color;\n"
        "out vec4 FragColor;\n"
        "void main(){ float a = texture(u_tex, uv).r;\n"
        "             FragColor = vec4(text_color.rgb, text_color.a * a); }\n";
    unsigned int v = text__compile(GL_VERTEX_SHADER, vs);
    unsigned int f = text__compile(GL_FRAGMENT_SHADER, fs);
    font->prog = glCreateProgram();
    glAttachShader(font->prog, v);
    glAttachShader(font->prog, f);
    glLinkProgram(font->prog);
    glDeleteShader(v);
    glDeleteShader(f);
    font->proj_loc  = glGetUniformLocation(font->prog, "proj");
    font->color_loc = glGetUniformLocation(font->prog, "text_color");
    glUseProgram(font->prog);
    glUniform1i(glGetUniformLocation(font->prog, "u_tex"), 0);
    glUseProgram(0);

    glGenVertexArrays(1, &font->vao);
    glGenBuffers(1, &font->vbo);
    glBindVertexArray(font->vao);
    glBindBuffer(GL_ARRAY_BUFFER, font->vbo);
    glBufferData(GL_ARRAY_BUFFER, TEXT_MAX_CHARS * 6 * 4 * sizeof(float), NULL, GL_DYNAMIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void *)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void *)(2 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    return 1;
}

void begin_text(TextFont *font, int w, int h) {
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    float m[16] = {0};
    m[0] = 2.0f / w;  m[5] = -2.0f / h;  m[10] = -1.0f;
    m[12] = -1.0f;    m[13] = 1.0f;      m[15] = 1.0f;

    glUseProgram(font->prog);
    glUniformMatrix4fv(font->proj_loc, 1, GL_FALSE, m);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, font->tex);
    glBindVertexArray(font->vao);
}

static void text_draw(TextFont *font, float x, float y, const char *s, float r, float g, float b, float a) {
    static float verts[TEXT_MAX_CHARS * 6 * 4];
    int n = 0;
    float x0 = x;

    for (; *s && n < TEXT_MAX_CHARS; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '\n') {
            x = x0;
            y += font->line_height * 1.2f;
            continue;
        }
        if (c < TEXT_CHAR_FIRST || c >= TEXT_CHAR_FIRST + TEXT_CHAR_COUNT) continue;

        stbtt_aligned_quad q;
        stbtt_GetBakedQuad(font->cdata, TEXT_ATLAS, TEXT_ATLAS, c - TEXT_CHAR_FIRST, &x, &y, &q, 1);

        float quad[6][4] = {
            { q.x0, q.y0, q.s0, q.t0 }, { q.x1, q.y0, q.s1, q.t0 },
            { q.x1, q.y1, q.s1, q.t1 }, { q.x0, q.y0, q.s0, q.t0 },
            { q.x1, q.y1, q.s1, q.t1 }, { q.x0, q.y1, q.s0, q.t1 },
        };
        for (int i = 0; i < 6; ++i)
            for (int j = 0; j < 4; ++j)
                verts[n * 24 + i * 4 + j] = quad[i][j];
        n++;
    }
    if (!n) return;

    glUniform4f(font->color_loc, r, g, b, a);
    glBindBuffer(GL_ARRAY_BUFFER, font->vbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, n * 24 * sizeof(float), verts);
    glDrawArrays(GL_TRIANGLES, 0, n * 6);
}

void draw_text_format(TextFont *font, float x, float y, float r, float g, float b, float a, const char *fmt, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    text_draw(font, x, y, buf, r, g, b, a);
}

void end_text(TextFont *font) {
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glUseProgram(0);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glDisable(GL_BLEND);
}

void text_font_free(TextFont *font) {
    glDeleteTextures(1, &font->tex);
    glDeleteBuffers(1, &font->vbo);
    glDeleteVertexArrays(1, &font->vao);
    glDeleteProgram(font->prog);
}
