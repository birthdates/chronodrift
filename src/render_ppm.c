#include "chronodrift.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    int w, h;
    uint8_t *rgb;
} Fb;

static void fb_put(Fb *fb, int x, int y, uint8_t r, uint8_t g, uint8_t b, float a) {
    if (x < 0 || y < 0 || x >= fb->w || y >= fb->h) return;
    size_t idx = ((size_t)y * (size_t)fb->w + (size_t)x) * 3u;
    float inv = 1.0f - a;
    fb->rgb[idx + 0] = (uint8_t)(fb->rgb[idx + 0] * inv + r * a);
    fb->rgb[idx + 1] = (uint8_t)(fb->rgb[idx + 1] * inv + g * a);
    fb->rgb[idx + 2] = (uint8_t)(fb->rgb[idx + 2] * inv + b * a);
}

static void fb_rect(Fb *fb, int x0, int y0, int w, int h,
                    uint8_t r, uint8_t g, uint8_t b, float a) {
    for (int y = y0; y < y0 + h; y++) {
        for (int x = x0; x < x0 + w; x++) {
            fb_put(fb, x, y, r, g, b, a);
        }
    }
}

static void fb_circle(Fb *fb, float cx, float cy, float rad,
                      uint8_t r, uint8_t g, uint8_t b, float a) {
    int x0 = (int)floorf(cx - rad - 1);
    int x1 = (int)ceilf(cx + rad + 1);
    int y0 = (int)floorf(cy - rad - 1);
    int y1 = (int)ceilf(cy + rad + 1);
    for (int y = y0; y <= y1; y++) {
        for (int x = x0; x <= x1; x++) {
            float dx = (float)x - cx;
            float dy = (float)y - cy;
            float d = sqrtf(dx * dx + dy * dy);
            if (d <= rad) {
                float edge = rad - d;
                float aa = edge < 1.2f ? edge / 1.2f : 1.0f;
                fb_put(fb, x, y, r, g, b, a * aa);
            }
        }
    }
}

static void fb_line(Fb *fb, float x0, float y0, float x1, float y1,
                    float thick, uint8_t r, uint8_t g, uint8_t b, float a) {
    float dx = x1 - x0;
    float dy = y1 - y0;
    float len = sqrtf(dx * dx + dy * dy);
    int steps = (int)ceilf(len);
    if (steps < 1) steps = 1;
    for (int i = 0; i <= steps; i++) {
        float t = (float)i / (float)steps;
        fb_circle(fb, x0 + dx * t, y0 + dy * t, thick * 0.5f, r, g, b, a);
    }
}

bool cd_render_ppm(const CdGame *g, const char *path, int width, int height) {
    if (width <= 0 || height <= 0) return false;
    Fb fb;
    fb.w = width;
    fb.h = height;
    fb.rgb = (uint8_t *)calloc((size_t)width * (size_t)height * 3u, 1);
    if (!fb.rgb) return false;

    /* Background gradient */
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            size_t idx = ((size_t)y * (size_t)width + (size_t)x) * 3u;
            fb.rgb[idx + 0] = (uint8_t)(10 + (y * 8) / height);
            fb.rgb[idx + 1] = (uint8_t)(14 + (y * 10) / height);
            fb.rgb[idx + 2] = (uint8_t)(26 + (x * 12) / width);
        }
    }

    int hud_top = 48;
    int hud_bot = 44;
    float avail_w = (float)(width - 24);
    float avail_h = (float)(height - hud_top - hud_bot - 16);
    float scale = avail_w / CD_WORLD_W;
    if (avail_h / CD_WORLD_H < scale) scale = avail_h / CD_WORLD_H;
    float ox = ((float)width - CD_WORLD_W * scale) * 0.5f;
    float oy = (float)hud_top + ((float)(height - hud_top - hud_bot) - CD_WORLD_H * scale) * 0.5f;

    /* Subtle grid */
    for (int ty = 0; ty <= CD_MAP_H; ty++) {
        int py = (int)(oy + ty * CD_TILE_SIZE * scale);
        fb_rect(&fb, (int)ox, py, (int)(CD_WORLD_W * scale), 1, 30, 41, 64, 0.55f);
    }
    for (int tx = 0; tx <= CD_MAP_W; tx++) {
        int px = (int)(ox + tx * CD_TILE_SIZE * scale);
        fb_rect(&fb, px, (int)oy, 1, (int)(CD_WORLD_H * scale), 30, 41, 64, 0.55f);
    }

    /* Tiles */
    for (int ty = 0; ty < CD_MAP_H; ty++) {
        for (int tx = 0; tx < CD_MAP_W; tx++) {
            uint8_t t = g->tiles[ty][tx];
            int px = (int)(ox + tx * CD_TILE_SIZE * scale);
            int py = (int)(oy + ty * CD_TILE_SIZE * scale);
            int ts = (int)ceilf(CD_TILE_SIZE * scale);
            if (t == CD_TILE_WALL) {
                fb_rect(&fb, px, py, ts, ts, 30, 41, 59, 1.0f);
                fb_rect(&fb, px + 2, py + 2, ts - 4, ts - 4, 51, 65, 85, 0.85f);
            } else if (t == CD_TILE_PILLAR) {
                fb_rect(&fb, px + 3, py + 3, ts - 6, ts - 6, 71, 85, 105, 1.0f);
                fb_rect(&fb, px + 6, py + 6, ts - 12, ts - 12, 100, 116, 139, 0.6f);
            } else if (t == CD_TILE_HAZARD) {
                fb_rect(&fb, px + 1, py + 1, ts - 2, ts - 2, 127, 29, 29, 0.7f);
                fb_rect(&fb, px + 6, py + 6, ts - 12, ts - 12, 239, 68, 68, 0.35f);
            } else if (t == CD_TILE_EXIT) {
                float cx = px + ts * 0.5f;
                float cy = py + ts * 0.5f;
                if (g->exit_unlocked) {
                    fb_circle(&fb, cx, cy, ts * 0.55f, 16, 185, 129, 0.3f);
                    fb_circle(&fb, cx, cy, ts * 0.36f, 52, 211, 153, 0.9f);
                } else {
                    fb_circle(&fb, cx, cy, ts * 0.36f, 100, 116, 139, 0.55f);
                }
            }
        }
    }

    /* Plates */
    for (int i = 0; i < g->num_plates; i++) {
        const CdPlate *pl = &g->plates[i];
        float cx = ox + pl->x * scale;
        float cy = oy + pl->y * scale;
        float r = pl->radius * scale;
        if (pl->pressed) {
            fb_circle(&fb, cx, cy, r * 1.4f, 56, 189, 248, 0.3f);
            fb_circle(&fb, cx, cy, r, 56, 189, 248, 0.95f);
        } else {
            fb_circle(&fb, cx, cy, r, 245, 158, 11, 0.55f);
            fb_circle(&fb, cx, cy, r * 0.6f, 15, 23, 42, 0.9f);
        }
    }

    /* Gates */
    for (int i = 0; i < g->num_gates; i++) {
        const CdGate *gt = &g->gates[i];
        int px = (int)(ox + gt->tx * CD_TILE_SIZE * scale);
        int py = (int)(oy + gt->ty * CD_TILE_SIZE * scale);
        int gw = (int)(gt->w * CD_TILE_SIZE * scale);
        int gh = (int)(gt->h * CD_TILE_SIZE * scale);
        if (!gt->open) {
            fb_rect(&fb, px + 4, py, gw - 8, gh, 244, 63, 94, 0.75f);
            fb_rect(&fb, px + 10, py, gw - 20, gh, 251, 113, 133, 0.9f);
        } else {
            fb_rect(&fb, px + 4, py, gw - 8, 6, 52, 211, 153, 0.65f);
            fb_rect(&fb, px + 4, py + gh - 6, gw - 8, 6, 52, 211, 153, 0.65f);
        }
    }

    /* Cores */
    for (int i = 0; i < g->num_cores; i++) {
        const CdCore *c = &g->cores[i];
        if (c->collected) continue;
        float cx = ox + c->x * scale;
        float cy = oy + c->y * scale;
        fb_circle(&fb, cx, cy, 18.0f * scale, 251, 191, 36, 0.28f);
        fb_circle(&fb, cx, cy, 9.0f * scale, 253, 224, 71, 0.95f);
    }

    /* Enemies & Turret beams */
    for (int i = 0; i < g->num_enemies; i++) {
        const CdEnemy *en = &g->enemies[i];
        float ex = ox + en->x * scale;
        float ey = oy + en->y * scale;
        if (en->kind == CD_ENEMY_TURRET) {
            float bx = ox + en->beam_end_x * scale;
            float by = oy + en->beam_end_y * scale;
            fb_line(&fb, ex, ey, bx, by, 7.0f * scale, 244, 63, 94, 0.3f);
            fb_line(&fb, ex, ey, bx, by, 2.5f * scale, 251, 113, 133, 0.95f);
            fb_circle(&fb, ex, ey, en->radius * scale, 190, 18, 60, 1.0f);
            fb_circle(&fb, ex, ey, en->radius * 0.45f * scale, 254, 205, 211, 1.0f);
        } else if (en->kind == CD_ENEMY_SENTINEL) {
            fb_circle(&fb, ex, ey, en->radius * 1.35f * scale, 239, 68, 68, 0.25f);
            fb_circle(&fb, ex, ey, en->radius * scale, 239, 68, 68, 0.95f);
        } else {
            fb_circle(&fb, ex, ey, en->radius * 1.4f * scale, 168, 85, 247, 0.3f);
            fb_circle(&fb, ex, ey, en->radius * scale, 192, 132, 252, 0.95f);
        }
    }

    /* Echo clones */
    for (int i = 0; i < CD_MAX_ECHOES; i++) {
        const CdEcho *e = &g->echoes[i];
        if (!e->active) continue;
        float ex = ox + e->x * scale;
        float ey = oy + e->y * scale;
        /* Trail */
        for (int k = 1; k <= 12; k++) {
            int idx = (e->cursor - k * 3 + e->length) % e->length;
            float tx = ox + e->samples[idx].x * scale;
            float ty = oy + e->samples[idx].y * scale;
            fb_circle(&fb, tx, ty, (10.0f - k * 0.5f) * scale, 56, 189, 248, 0.22f * (1.0f - k / 13.0f));
        }
        fb_circle(&fb, ex, ey, CD_PLAYER_RADIUS * 1.5f * scale, 56, 189, 248, 0.28f);
        fb_circle(&fb, ex, ey, CD_PLAYER_RADIUS * scale, 125, 211, 252, 0.85f);
    }

    /* Player */
    float px = ox + g->player.x * scale;
    float py = oy + g->player.y * scale;
    fb_circle(&fb, px, py, CD_PLAYER_RADIUS * 1.7f * scale, 34, 211, 238, 0.3f);
    fb_circle(&fb, px, py, CD_PLAYER_RADIUS * scale, 34, 211, 238, 1.0f);
    fb_circle(&fb, px + cosf(g->player.facing) * 6.0f * scale,
              py + sinf(g->player.facing) * 6.0f * scale,
              4.0f * scale, 255, 255, 255, 0.95f);

    /* Particles */
    for (int i = 0; i < CD_MAX_PARTICLES; i++) {
        const CdParticle *pt = &g->particles[i];
        if (!pt->active) continue;
        float a = pt->life / pt->max_life;
        uint8_t r = (pt->color >> 16) & 0xFF;
        uint8_t gr = (pt->color >> 8) & 0xFF;
        uint8_t b = pt->color & 0xFF;
        fb_circle(&fb, ox + pt->x * scale, oy + pt->y * scale, pt->size * scale, r, gr, b, a);
    }

    /* Rewind tint overlay */
    if (g->mode == CD_MODE_REWIND) {
        fb_rect(&fb, 0, hud_top, width, height - hud_top - hud_bot, 56, 189, 248, 0.14f);
    }

    /* Top & Bottom HUD bars */
    fb_rect(&fb, 0, 0, width, hud_top, 15, 23, 42, 0.95f);
    fb_rect(&fb, 0, hud_top - 1, width, 1, 56, 189, 248, 0.45f);
    fb_rect(&fb, 0, height - hud_bot, width, hud_bot, 15, 23, 42, 0.95f);
    fb_rect(&fb, 0, height - hud_bot, width, 1, 56, 189, 248, 0.45f);

    /* ChronoBuffer timeline bar in bottom HUD */
    int bar_x = 120;
    int bar_w = width - 240;
    int bar_y = height - hud_bot + 16;
    int bar_h = 12;
    fb_rect(&fb, bar_x, bar_y, bar_w, bar_h, 30, 41, 59, 1.0f);
    int fill_w = (int)((float)bar_w * ((float)g->hist_count / (float)CD_HISTORY_CAP));
    if (fill_w > 0) {
        fb_rect(&fb, bar_x, bar_y, fill_w, bar_h, 34, 211, 238, 0.9f);
    }

    /* HP pips in top HUD */
    for (int i = 0; i < g->player.max_hp; i++) {
        uint8_t r = i < g->player.hp ? 52 : 51;
        uint8_t gr = i < g->player.hp ? 211 : 65;
        uint8_t b = i < g->player.hp ? 153 : 85;
        fb_rect(&fb, 24 + i * 26, 16, 20, 16, r, gr, b, 1.0f);
    }

    FILE *fp = fopen(path, "wb");
    if (!fp) {
        free(fb.rgb);
        return false;
    }
    fprintf(fp, "P6\n%d %d\n255\n", width, height);
    fwrite(fb.rgb, 1, (size_t)width * (size_t)height * 3u, fp);
    fclose(fp);
    free(fb.rgb);
    return true;
}
