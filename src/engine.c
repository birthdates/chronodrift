#include "chronodrift.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static float clampf(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

float cd_dist(float x0, float y0, float x1, float y1) {
    float dx = x1 - x0;
    float dy = y1 - y0;
    return sqrtf(dx * dx + dy * dy);
}

static void spawn_particle(CdGame *g, float x, float y, float vx, float vy,
                           float life, float size, uint32_t color) {
    for (int i = 0; i < CD_MAX_PARTICLES; i++) {
        CdParticle *p = &g->particles[i];
        if (!p->active) {
            p->active = true;
            p->x = x;
            p->y = y;
            p->vx = vx;
            p->vy = vy;
            p->life = life;
            p->max_life = life;
            p->size = size;
            p->color = color;
            return;
        }
    }
}

static void burst_particles(CdGame *g, float x, float y, int count,
                            float speed, uint32_t color) {
    for (int i = 0; i < count; i++) {
        float ang = (float)(i * 6.2831853f) / (float)(count > 0 ? count : 1);
        float spd = speed * (0.6f + 0.4f * (float)((i * 37) % 10) / 10.0f);
        spawn_particle(g, x, y, cosf(ang) * spd, sinf(ang) * spd,
                       0.35f + 0.2f * (float)(i % 3) / 3.0f, 3.5f, color);
    }
}

bool cd_tile_is_solid(const CdGame *g, int tx, int ty) {
    if (tx < 0 || ty < 0 || tx >= CD_MAP_W || ty >= CD_MAP_H) return true;
    uint8_t t = g->tiles[ty][tx];
    if (t == CD_TILE_WALL || t == CD_TILE_PILLAR) return true;

    for (int i = 0; i < g->num_gates; i++) {
        const CdGate *gt = &g->gates[i];
        if (gt->active && !gt->open) {
            if (tx >= gt->tx && tx < gt->tx + gt->w &&
                ty >= gt->ty && ty < gt->ty + gt->h) {
                return true;
            }
        }
    }
    return false;
}

void cd_resolve_circle_map(const CdGame *g, float *x, float *y, float radius) {
    int min_tx = (int)floorf((*x - radius) / CD_TILE_SIZE) - 1;
    int max_tx = (int)floorf((*x + radius) / CD_TILE_SIZE) + 1;
    int min_ty = (int)floorf((*y - radius) / CD_TILE_SIZE) - 1;
    int max_ty = (int)floorf((*y + radius) / CD_TILE_SIZE) + 1;

    for (int ty = min_ty; ty <= max_ty; ty++) {
        for (int tx = min_tx; tx <= max_tx; tx++) {
            if (!cd_tile_is_solid(g, tx, ty)) continue;
            float rx0 = tx * CD_TILE_SIZE;
            float ry0 = ty * CD_TILE_SIZE;
            float rx1 = rx0 + CD_TILE_SIZE;
            float ry1 = ry0 + CD_TILE_SIZE;

            float cx = clampf(*x, rx0, rx1);
            float cy = clampf(*y, ry0, ry1);
            float dx = *x - cx;
            float dy = *y - cy;
            float d2 = dx * dx + dy * dy;
            if (d2 < radius * radius) {
                float d = sqrtf(d2);
                if (d > 0.0001f) {
                    float push = radius - d;
                    *x += (dx / d) * push;
                    *y += (dy / d) * push;
                } else {
                    *x += radius;
                }
            }
        }
    }
}

bool cd_raycast(const CdGame *g, float x0, float y0, float x1, float y1,
                float *out_x, float *out_y, float *out_dist) {
    float dx = x1 - x0;
    float dy = y1 - y0;
    float len = sqrtf(dx * dx + dy * dy);
    if (len < 0.001f) {
        if (out_x) *out_x = x0;
        if (out_y) *out_y = y0;
        if (out_dist) *out_dist = 0.0f;
        return false;
    }

    float step = 6.0f;
    int steps = (int)ceilf(len / step);
    float nx = dx / len;
    float ny = dy / len;

    for (int i = 1; i <= steps; i++) {
        float t = (float)i * step;
        if (t > len) t = len;
        float px = x0 + nx * t;
        float py = y0 + ny * t;
        int tx = (int)floorf(px / CD_TILE_SIZE);
        int ty = (int)floorf(py / CD_TILE_SIZE);
        if (cd_tile_is_solid(g, tx, ty)) {
            if (out_x) *out_x = px;
            if (out_y) *out_y = py;
            if (out_dist) *out_dist = t;
            return true;
        }
    }

    if (out_x) *out_x = x1;
    if (out_y) *out_y = y1;
    if (out_dist) *out_dist = len;
    return false;
}

static void push_snapshot(CdGame *g) {
    CdSnapshot *s = &g->history[g->hist_head];
    s->tick = g->tick;
    s->player = g->player;
    memcpy(s->enemies, g->enemies, sizeof(g->enemies));
    memcpy(s->plates, g->plates, sizeof(g->plates));
    memcpy(s->gates, g->gates, sizeof(g->gates));
    memcpy(s->cores, g->cores, sizeof(g->cores));
    s->cores_remaining = g->cores_remaining;
    s->score = g->score;

    g->hist_head = (g->hist_head + 1) % CD_HISTORY_CAP;
    if (g->hist_count < CD_HISTORY_CAP) g->hist_count++;
}

bool cd_rewind_step(CdGame *g) {
    if (g->hist_count <= 0) return false;
    g->hist_head = (g->hist_head - 1 + CD_HISTORY_CAP) % CD_HISTORY_CAP;
    g->hist_count--;

    const CdSnapshot *s = &g->history[g->hist_head];
    g->tick = s->tick;
    g->player = s->player;
    memcpy(g->enemies, s->enemies, sizeof(g->enemies));
    memcpy(g->plates, s->plates, sizeof(g->plates));
    memcpy(g->gates, s->gates, sizeof(g->gates));
    memcpy(g->cores, s->cores, sizeof(g->cores));
    g->cores_remaining = s->cores_remaining;
    g->score = s->score;
    g->mode = CD_MODE_REWIND;
    g->rewinds_used++;
    return true;
}

bool cd_spawn_echo(CdGame *g) {
    if (g->rec_count < 2) return false;

    int slot = -1;
    for (int i = 0; i < CD_MAX_ECHOES; i++) {
        if (!g->echoes[i].active) {
            slot = i;
            break;
        }
    }
    if (slot < 0) slot = g->echoes_spawned % CD_MAX_ECHOES;

    CdEcho *e = &g->echoes[slot];
    e->active = true;
    e->id = ++g->echoes_spawned;
    e->length = g->rec_count;
    e->cursor = 0;
    memcpy(e->samples, g->rec_buf, sizeof(CdEchoSample) * (size_t)g->rec_count);
    e->x = e->samples[0].x;
    e->y = e->samples[0].y;
    e->facing = e->samples[0].facing;

    burst_particles(g, g->player.x, g->player.y, 12, 120.0f, 0x38BDF8u);
    g->rec_count = 0;
    return true;
}

void cd_clear_echoes(CdGame *g) {
    memset(g->echoes, 0, sizeof(g->echoes));
    g->rec_count = 0;
}

void cd_init(CdGame *g, int level_index) {
    memset(g, 0, sizeof(*g));
    cd_load_level(g, level_index);
    g->mode = CD_MODE_PLAYING;
    g->tick = 0;
    g->elapsed_time = 0.0f;
    g->score = 0;
    g->hist_head = 0;
    g->hist_count = 0;
    g->rec_count = 0;
    push_snapshot(g);
}

void cd_reset(CdGame *g) {
    cd_init(g, g->level_index);
}

static void damage_player(CdGame *g, float knock_x, float knock_y) {
    if (g->player.invuln_timer > 0.0f || !g->player.alive) return;
    g->player.hp--;
    g->player.invuln_timer = 1.2f;
    g->shake_intensity = 9.0f;
    g->hitstop_timer = 0.06f;
    g->player.x += knock_x * 16.0f;
    g->player.y += knock_y * 16.0f;
    cd_resolve_circle_map(g, &g->player.x, &g->player.y, CD_PLAYER_RADIUS);
    burst_particles(g, g->player.x, g->player.y, 16, 170.0f, 0xF43F5Eu);
    if (g->player.hp <= 0) {
        g->player.alive = false;
        g->mode = CD_MODE_GAMEOVER;
    }
}

static float point_to_segment_dist(float px, float py, float x0, float y0, float x1, float y1) {
    float vx = x1 - x0;
    float vy = y1 - y0;
    float wx = px - x0;
    float wy = py - y0;
    float c1 = wx * vx + wy * vy;
    if (c1 <= 0.0f) return cd_dist(px, py, x0, y0);
    float c2 = vx * vx + vy * vy;
    if (c2 <= c1) return cd_dist(px, py, x1, y1);
    float t = c1 / c2;
    return cd_dist(px, py, x0 + t * vx, y0 + t * vy);
}

static void update_particles(CdGame *g, float dt) {
    for (int i = 0; i < CD_MAX_PARTICLES; i++) {
        CdParticle *p = &g->particles[i];
        if (!p->active) continue;
        p->x += p->vx * dt;
        p->y += p->vy * dt;
        p->vx *= 0.92f;
        p->vy *= 0.92f;
        p->life -= dt;
        if (p->life <= 0.0f) p->active = false;
    }
}

void cd_step(CdGame *g, uint32_t input_flags) {
    float dt = CD_FIXED_DT;

    if (g->shake_intensity > 0.0f) {
        g->shake_intensity *= 0.85f;
        if (g->shake_intensity < 0.2f) g->shake_intensity = 0.0f;
    }

    update_particles(g, dt);

    if (g->mode == CD_MODE_WON || g->mode == CD_MODE_GAMEOVER) {
        g->prev_input = input_flags;
        return;
    }

    /* Rewind while holding R */
    if (input_flags & CD_IN_REWIND) {
        cd_rewind_step(g);
        g->prev_input = input_flags;
        return;
    }
    g->mode = CD_MODE_PLAYING;

    if (g->hitstop_timer > 0.0f) {
        g->hitstop_timer -= dt;
        g->prev_input = input_flags;
        return;
    }

    /* Spawn echo on rising edge of E */
    if ((input_flags & CD_IN_ECHO) && !(g->prev_input & CD_IN_ECHO)) {
        cd_spawn_echo(g);
    }

    /* Record snapshot before stepping */
    push_snapshot(g);

    g->tick++;
    g->elapsed_time += dt;

    /* Player movement & dash */
    CdPlayer *p = &g->player;
    if (p->invuln_timer > 0.0f) p->invuln_timer -= dt;
    if (p->dash_cooldown > 0.0f) p->dash_cooldown -= dt;

    float ix = 0.0f, iy = 0.0f;
    if (input_flags & CD_IN_LEFT)  ix -= 1.0f;
    if (input_flags & CD_IN_RIGHT) ix += 1.0f;
    if (input_flags & CD_IN_UP)    iy -= 1.0f;
    if (input_flags & CD_IN_DOWN)  iy += 1.0f;
    float mag = sqrtf(ix * ix + iy * iy);
    if (mag > 0.01f) {
        ix /= mag;
        iy /= mag;
        p->facing = atan2f(iy, ix);
    }

    if ((input_flags & CD_IN_DASH) && !(g->prev_input & CD_IN_DASH) &&
        p->dash_cooldown <= 0.0f && p->dash_timer <= 0.0f) {
        p->dash_timer = CD_DASH_DURATION;
        p->dash_cooldown = CD_DASH_COOLDOWN;
        p->dash_dx = (mag > 0.01f) ? ix : cosf(p->facing);
        p->dash_dy = (mag > 0.01f) ? iy : sinf(p->facing);
        burst_particles(g, p->x, p->y, 10, 140.0f, 0x22D3EEu);
    }

    if (p->dash_timer > 0.0f) {
        p->dash_timer -= dt;
        p->vx = p->dash_dx * CD_DASH_SPEED;
        p->vy = p->dash_dy * CD_DASH_SPEED;
    } else {
        p->vx = ix * CD_PLAYER_SPEED;
        p->vy = iy * CD_PLAYER_SPEED;
    }

    p->x += p->vx * dt;
    p->y += p->vy * dt;
    cd_resolve_circle_map(g, &p->x, &p->y, CD_PLAYER_RADIUS);

    /* Record player sample for future Echo clone */
    if (g->rec_count < CD_MAX_ECHO_FRAMES) {
        CdEchoSample *rs = &g->rec_buf[g->rec_count++];
        rs->x = p->x;
        rs->y = p->y;
        rs->facing = p->facing;
        rs->active = true;
    } else {
        memmove(g->rec_buf, g->rec_buf + 1, sizeof(CdEchoSample) * (CD_MAX_ECHO_FRAMES - 1));
        CdEchoSample *rs = &g->rec_buf[CD_MAX_ECHO_FRAMES - 1];
        rs->x = p->x;
        rs->y = p->y;
        rs->facing = p->facing;
        rs->active = true;
    }

    /* Update Echo clones */
    for (int i = 0; i < CD_MAX_ECHOES; i++) {
        CdEcho *e = &g->echoes[i];
        if (!e->active || e->length <= 0) continue;
        CdEchoSample s = e->samples[e->cursor];
        e->x = s.x;
        e->y = s.y;
        e->facing = s.facing;
        e->cursor = (e->cursor + 1) % e->length;
    }

    /* Hazard tile check */
    int ptx = (int)floorf(p->x / CD_TILE_SIZE);
    int pty = (int)floorf(p->y / CD_TILE_SIZE);
    if (ptx >= 0 && pty >= 0 && ptx < CD_MAP_W && pty < CD_MAP_H) {
        if (g->tiles[pty][ptx] == CD_TILE_HAZARD && p->dash_timer <= 0.0f) {
            damage_player(g, -cosf(p->facing), -sinf(p->facing));
        }
    }

    /* Pressure plates */
    for (int i = 0; i < g->num_plates; i++) {
        CdPlate *pl = &g->plates[i];
        if (!pl->active) continue;
        bool pressed = (cd_dist(p->x, p->y, pl->x, pl->y) < pl->radius + CD_PLAYER_RADIUS * 0.6f);
        if (!pressed) {
            for (int e_i = 0; e_i < CD_MAX_ECHOES; e_i++) {
                const CdEcho *ec = &g->echoes[e_i];
                if (ec->active && cd_dist(ec->x, ec->y, pl->x, pl->y) < pl->radius + CD_PLAYER_RADIUS * 0.6f) {
                    pressed = true;
                    break;
                }
            }
        }
        pl->pressed = pressed;
    }

    /* Gates: open if ALL plates sharing the channel are pressed */
    for (int i = 0; i < g->num_gates; i++) {
        CdGate *gt = &g->gates[i];
        if (!gt->active) continue;
        int total_on_ch = 0;
        int pressed_on_ch = 0;
        for (int j = 0; j < g->num_plates; j++) {
            const CdPlate *pl = &g->plates[j];
            if (pl->active && pl->channel == gt->channel) {
                total_on_ch++;
                if (pl->pressed) pressed_on_ch++;
            }
        }
        gt->open = (total_on_ch > 0 && pressed_on_ch == total_on_ch);
        float target = gt->open ? 1.0f : 0.0f;
        gt->open_amount += (target - gt->open_amount) * 0.2f;
    }

    /* Cores pickup */
    for (int i = 0; i < g->num_cores; i++) {
        CdCore *c = &g->cores[i];
        if (!c->active || c->collected) continue;
        c->bob_phase += dt * 3.5f;
        if (cd_dist(p->x, p->y, c->x, c->y) < CD_PLAYER_RADIUS + 16.0f) {
            c->collected = true;
            p->cores_collected++;
            g->cores_remaining--;
            g->score += 250;
            burst_particles(g, c->x, c->y, 14, 150.0f, 0xFBBF24u);
        }
    }
    g->exit_unlocked = (g->cores_remaining <= 0);

    /* Enemies */
    for (int i = 0; i < g->num_enemies; i++) {
        CdEnemy *en = &g->enemies[i];
        if (!en->active) continue;

        if (en->kind == CD_ENEMY_TURRET) {
            en->beam_angle += en->beam_speed * dt;
            float tx = en->x + cosf(en->beam_angle) * en->beam_len;
            float ty = en->y + sinf(en->beam_angle) * en->beam_len;
            cd_raycast(g, en->x, en->y, tx, ty, &en->beam_end_x, &en->beam_end_y, NULL);

            if (p->dash_timer <= 0.0f) {
                float d = point_to_segment_dist(p->x, p->y, en->x, en->y,
                                                en->beam_end_x, en->beam_end_y);
                if (d < CD_PLAYER_RADIUS + 3.0f) {
                    damage_player(g, -sinf(en->beam_angle), cosf(en->beam_angle));
                }
            }
        } else if (en->kind == CD_ENEMY_SENTINEL) {
            float tx = en->patrol_to_b ? en->patrol_bx : en->patrol_ax;
            float ty = en->patrol_to_b ? en->patrol_by : en->patrol_ay;
            float dx = tx - en->x;
            float dy = ty - en->y;
            float dist = sqrtf(dx * dx + dy * dy);
            if (dist < 6.0f) {
                en->patrol_to_b = !en->patrol_to_b;
            } else {
                float spd = 95.0f;
                en->vx = (dx / dist) * spd;
                en->vy = (dy / dist) * spd;
                en->x += en->vx * dt;
                en->y += en->vy * dt;
                en->facing = atan2f(dy, dx);
            }
            if (cd_dist(p->x, p->y, en->x, en->y) < CD_PLAYER_RADIUS + en->radius) {
                float d = cd_dist(p->x, p->y, en->x, en->y) + 0.001f;
                damage_player(g, (p->x - en->x) / d, (p->y - en->y) / d);
            }
        } else if (en->kind == CD_ENEMY_SEEKER) {
            float d_player = cd_dist(en->x, en->y, p->x, p->y);
            bool hit = cd_raycast(g, en->x, en->y, p->x, p->y, NULL, NULL, NULL);
            if (d_player < 260.0f && !hit) {
                en->ai = CD_AI_CHASE;
                float dx = (p->x - en->x) / (d_player + 0.001f);
                float dy = (p->y - en->y) / (d_player + 0.001f);
                en->vx = dx * 125.0f;
                en->vy = dy * 125.0f;
                en->facing = atan2f(dy, dx);
            } else {
                en->ai = CD_AI_PATROL;
                en->vx *= 0.9f;
                en->vy *= 0.9f;
            }
            en->x += en->vx * dt;
            en->y += en->vy * dt;
            cd_resolve_circle_map(g, &en->x, &en->y, en->radius);

            if (cd_dist(p->x, p->y, en->x, en->y) < CD_PLAYER_RADIUS + en->radius) {
                float d = cd_dist(p->x, p->y, en->x, en->y) + 0.001f;
                damage_player(g, (p->x - en->x) / d, (p->y - en->y) / d);
            }
        }
    }

    /* Exit portal check */
    if (g->exit_unlocked && cd_dist(p->x, p->y, g->exit_x, g->exit_y) < 26.0f) {
        g->mode = CD_MODE_WON;
        int time_bonus = (int)((g->par_time - g->elapsed_time) * 20.0f);
        if (time_bonus > 0) g->score += time_bonus;
        g->score += 500;
        burst_particles(g, g->exit_x, g->exit_y, 24, 190.0f, 0x34D399u);
    }

    g->prev_input = input_flags;
}

int cd_serialize_state_json(const CdGame *g, char *buf, size_t buf_size) {
    size_t off = 0;
    #define APP(...) do { \
        if (off < buf_size) { \
            int _n = snprintf(buf + off, buf_size - off, __VA_ARGS__); \
            if (_n > 0) off += (size_t)_n; \
        } \
    } while (0)

    APP("{\"level\":%d,\"name\":\"%s\",\"hint\":\"%s\",\"tick\":%u,"
        "\"time\":%.2f,\"par\":%.1f,\"score\":%d,\"mode\":%d,"
        "\"coresRemaining\":%d,\"exitUnlocked\":%s,\"exitX\":%.1f,\"exitY\":%.1f,"
        "\"histCount\":%d,\"histCap\":%d,\"recCount\":%d,\"echoesSpawned\":%d,"
        "\"rewindsUsed\":%d,\"shake\":%.2f,\"mapW\":%d,\"mapH\":%d,\"tileSize\":%.1f,",
        g->level_index, g->level_name, g->level_hint, g->tick,
        g->elapsed_time, g->par_time, g->score, (int)g->mode,
        g->cores_remaining, g->exit_unlocked ? "true" : "false",
        g->exit_x, g->exit_y,
        g->hist_count, CD_HISTORY_CAP, g->rec_count, g->echoes_spawned,
        g->rewinds_used, g->shake_intensity, CD_MAP_W, CD_MAP_H, CD_TILE_SIZE);

    APP("\"player\":{\"x\":%.1f,\"y\":%.1f,\"vx\":%.1f,\"vy\":%.1f,"
        "\"facing\":%.2f,\"hp\":%d,\"maxHp\":%d,\"invuln\":%.2f,"
        "\"dashTimer\":%.2f,\"dashCd\":%.2f,\"alive\":%s},",
        g->player.x, g->player.y, g->player.vx, g->player.vy,
        g->player.facing, g->player.hp, g->player.max_hp,
        g->player.invuln_timer, g->player.dash_timer,
        g->player.dash_cooldown, g->player.alive ? "true" : "false");

    APP("\"tiles\":[");
    for (int y = 0; y < CD_MAP_H; y++) {
        APP("[");
        for (int x = 0; x < CD_MAP_W; x++) {
            APP("%s%u", x ? "," : "", g->tiles[y][x]);
        }
        APP("]%s", y < CD_MAP_H - 1 ? "," : "");
    }
    APP("],");

    APP("\"echoes\":[");
    int first = 1;
    for (int i = 0; i < CD_MAX_ECHOES; i++) {
        const CdEcho *e = &g->echoes[i];
        if (!e->active) continue;
        APP("%s{\"id\":%d,\"x\":%.1f,\"y\":%.1f,\"facing\":%.2f,\"cursor\":%d,\"length\":%d}",
            first ? "" : ",", e->id, e->x, e->y, e->facing, e->cursor, e->length);
        first = 0;
    }
    APP("],");

    APP("\"plates\":[");
    for (int i = 0; i < g->num_plates; i++) {
        const CdPlate *pl = &g->plates[i];
        APP("%s{\"x\":%.1f,\"y\":%.1f,\"r\":%.1f,\"ch\":%d,\"pressed\":%s}",
            i ? "," : "", pl->x, pl->y, pl->radius, pl->channel, pl->pressed ? "true" : "false");
    }
    APP("],");

    APP("\"gates\":[");
    for (int i = 0; i < g->num_gates; i++) {
        const CdGate *gt = &g->gates[i];
        APP("%s{\"tx\":%d,\"ty\":%d,\"w\":%d,\"h\":%d,\"ch\":%d,\"open\":%s,\"amt\":%.2f}",
            i ? "," : "", gt->tx, gt->ty, gt->w, gt->h, gt->channel,
            gt->open ? "true" : "false", gt->open_amount);
    }
    APP("],");

    APP("\"cores\":[");
    for (int i = 0; i < g->num_cores; i++) {
        const CdCore *c = &g->cores[i];
        APP("%s{\"x\":%.1f,\"y\":%.1f,\"collected\":%s,\"phase\":%.2f}",
            i ? "," : "", c->x, c->y, c->collected ? "true" : "false", c->bob_phase);
    }
    APP("],");

    APP("\"enemies\":[");
    for (int i = 0; i < g->num_enemies; i++) {
        const CdEnemy *en = &g->enemies[i];
        APP("%s{\"kind\":%d,\"ai\":%d,\"x\":%.1f,\"y\":%.1f,\"facing\":%.2f,"
            "\"bx\":%.1f,\"by\":%.1f,\"r\":%.1f}",
            i ? "," : "", (int)en->kind, (int)en->ai, en->x, en->y,
            en->facing, en->beam_end_x, en->beam_end_y, en->radius);
    }
    APP("],");

    APP("\"particles\":[");
    first = 1;
    for (int i = 0; i < CD_MAX_PARTICLES; i++) {
        const CdParticle *pt = &g->particles[i];
        if (!pt->active) continue;
        APP("%s{\"x\":%.1f,\"y\":%.1f,\"life\":%.2f,\"max\":%.2f,\"s\":%.1f,\"c\":%u}",
            first ? "" : ",", pt->x, pt->y, pt->life, pt->max_life, pt->size, pt->color);
        first = 0;
    }
    APP("]}");

    #undef APP
    return (int)off;
}
