#include "chronodrift.h"
#include <string.h>
#include <stdio.h>

static uint32_t xorshift32(uint32_t *state) {
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

static void clear_map(CdGame *g) {
    memset(g->tiles, 0, sizeof(g->tiles));
    memset(g->enemies, 0, sizeof(g->enemies));
    memset(g->plates, 0, sizeof(g->plates));
    memset(g->gates, 0, sizeof(g->gates));
    memset(g->cores, 0, sizeof(g->cores));
    memset(g->echoes, 0, sizeof(g->echoes));
    memset(g->particles, 0, sizeof(g->particles));
    g->num_enemies = 0;
    g->num_plates = 0;
    g->num_gates = 0;
    g->num_cores = 0;
    g->cores_remaining = 0;
    g->exit_unlocked = false;

    for (int x = 0; x < CD_MAP_W; x++) {
        g->tiles[0][x] = CD_TILE_WALL;
        g->tiles[CD_MAP_H - 1][x] = CD_TILE_WALL;
    }
    for (int y = 0; y < CD_MAP_H; y++) {
        g->tiles[y][0] = CD_TILE_WALL;
        g->tiles[y][CD_MAP_W - 1] = CD_TILE_WALL;
    }
}

static void add_plate(CdGame *g, int tx, int ty, int channel) {
    if (g->num_plates >= CD_MAX_PLATES) return;
    CdPlate *p = &g->plates[g->num_plates++];
    p->active = true;
    p->id = g->num_plates;
    p->channel = channel;
    p->x = (tx + 0.5f) * CD_TILE_SIZE;
    p->y = (ty + 0.5f) * CD_TILE_SIZE;
    p->radius = 18.0f;
    p->pressed = false;
}

static void add_gate(CdGame *g, int tx, int ty, int w, int h, int channel) {
    if (g->num_gates >= CD_MAX_GATES) return;
    CdGate *gt = &g->gates[g->num_gates++];
    gt->active = true;
    gt->id = g->num_gates;
    gt->channel = channel;
    gt->tx = tx;
    gt->ty = ty;
    gt->w = w;
    gt->h = h;
    gt->open = false;
    gt->open_amount = 0.0f;
}

static void add_core(CdGame *g, int tx, int ty) {
    if (g->num_cores >= CD_MAX_CORES) return;
    CdCore *c = &g->cores[g->num_cores++];
    c->active = true;
    c->collected = false;
    c->x = (tx + 0.5f) * CD_TILE_SIZE;
    c->y = (ty + 0.5f) * CD_TILE_SIZE;
    c->bob_phase = (float)(g->num_cores) * 0.9f;
    g->cores_remaining++;
}

static void add_sentinel(CdGame *g, int ax, int ay, int bx, int by) {
    if (g->num_enemies >= CD_MAX_ENEMIES) return;
    CdEnemy *e = &g->enemies[g->num_enemies++];
    e->active = true;
    e->kind = CD_ENEMY_SENTINEL;
    e->ai = CD_AI_PATROL;
    e->x = (ax + 0.5f) * CD_TILE_SIZE;
    e->y = (ay + 0.5f) * CD_TILE_SIZE;
    e->patrol_ax = e->x;
    e->patrol_ay = e->y;
    e->patrol_bx = (bx + 0.5f) * CD_TILE_SIZE;
    e->patrol_by = (by + 0.5f) * CD_TILE_SIZE;
    e->patrol_to_b = true;
    e->radius = 15.0f;
}

static void add_turret(CdGame *g, int tx, int ty, float start_angle, float speed, float len) {
    if (g->num_enemies >= CD_MAX_ENEMIES) return;
    CdEnemy *e = &g->enemies[g->num_enemies++];
    e->active = true;
    e->kind = CD_ENEMY_TURRET;
    e->ai = CD_AI_PATROL;
    e->x = (tx + 0.5f) * CD_TILE_SIZE;
    e->y = (ty + 0.5f) * CD_TILE_SIZE;
    e->beam_angle = start_angle;
    e->beam_speed = speed;
    e->beam_len = len;
    e->beam_hot = true;
    e->radius = 16.0f;
}

static void add_seeker(CdGame *g, int tx, int ty) {
    if (g->num_enemies >= CD_MAX_ENEMIES) return;
    CdEnemy *e = &g->enemies[g->num_enemies++];
    e->active = true;
    e->kind = CD_ENEMY_SEEKER;
    e->ai = CD_AI_PATROL;
    e->x = (tx + 0.5f) * CD_TILE_SIZE;
    e->y = (ty + 0.5f) * CD_TILE_SIZE;
    e->patrol_ax = e->x;
    e->patrol_ay = e->y;
    e->patrol_bx = e->x + CD_TILE_SIZE * 2.0f;
    e->patrol_by = e->y;
    e->patrol_to_b = true;
    e->radius = 12.0f;
}

static void set_spawn(CdGame *g, int tx, int ty) {
    g->player.x = (tx + 0.5f) * CD_TILE_SIZE;
    g->player.y = (ty + 0.5f) * CD_TILE_SIZE;
    g->player.vx = 0.0f;
    g->player.vy = 0.0f;
    g->player.facing = 0.0f;
    g->player.hp = CD_PLAYER_MAX_HP;
    g->player.max_hp = CD_PLAYER_MAX_HP;
    g->player.invuln_timer = 0.0f;
    g->player.dash_timer = 0.0f;
    g->player.dash_cooldown = 0.0f;
    g->player.cores_collected = 0;
    g->player.alive = true;
}

static void set_exit(CdGame *g, int tx, int ty) {
    g->tiles[ty][tx] = CD_TILE_EXIT;
    g->exit_x = (tx + 0.5f) * CD_TILE_SIZE;
    g->exit_y = (ty + 0.5f) * CD_TILE_SIZE;
}

static void wall_rect(CdGame *g, int x, int y, int w, int h, uint8_t tile) {
    for (int j = y; j < y + h && j < CD_MAP_H - 1; j++) {
        for (int i = x; i < x + w && i < CD_MAP_W - 1; i++) {
            if (i >= 1 && j >= 1) g->tiles[j][i] = tile;
        }
    }
}

int cd_level_count(void) {
    return CD_MAX_LEVELS;
}

void cd_generate_procedural_level(CdGame *g, uint32_t seed) {
    clear_map(g);
    g->seed = seed ? seed : 0xC0DE1234u;
    uint32_t rng = g->seed;
    snprintf(g->level_name, sizeof(g->level_name), "SECTOR 05 // PROCEDURAL DRIFT");
    snprintf(g->level_hint, sizeof(g->level_hint), "Echoes hold dual plates. Dodge beams and collect all cores.");
    g->par_time = 42.0f;

    set_spawn(g, 2, CD_MAP_H / 2);
    set_exit(g, CD_MAP_W - 3, CD_MAP_H / 2);

    /* Symmetrical tactical cover pillars */
    for (int i = 0; i < 6; i++) {
        int px = 5 + (int)(xorshift32(&rng) % 13);
        int py = 2 + (int)(xorshift32(&rng) % 11);
        if (px == CD_MAP_W / 2) continue;
        g->tiles[py][px] = CD_TILE_PILLAR;
        g->tiles[CD_MAP_H - 1 - py][px] = CD_TILE_PILLAR;
    }

    /* Central divider with gate */
    wall_rect(g, 11, 1, 1, 5, CD_TILE_WALL);
    wall_rect(g, 11, 9, 1, 5, CD_TILE_WALL);
    add_gate(g, 11, 6, 1, 3, 1);
    add_plate(g, 7, 3, 1);
    add_plate(g, 7, 11, 1);

    /* Cores */
    add_core(g, 6, 7);
    add_core(g, 15, 3);
    add_core(g, 15, 11);
    add_core(g, 19, 7);

    /* Threats */
    add_sentinel(g, 14, 5, 14, 9);
    add_turret(g, 18, 4, 1.5f, 0.9f, 220.0f);
    add_turret(g, 18, 10, -1.5f, -0.9f, 220.0f);
    add_seeker(g, 9, 7);
}

void cd_load_level(CdGame *g, int index) {
    if (index < 0) index = 0;
    if (index >= CD_MAX_LEVELS) index = CD_MAX_LEVELS - 1;
    g->level_index = index;
    clear_map(g);

    switch (index) {
    case 0:
        snprintf(g->level_name, sizeof(g->level_name), "SECTOR 01 // ECHO THRESHOLD");
        snprintf(g->level_hint, sizeof(g->level_hint), "Step on the plate, press [E] to spawn an Echo, cross the gate.");
        g->par_time = 18.0f;
        set_spawn(g, 2, 7);
        set_exit(g, 21, 7);
        wall_rect(g, 10, 1, 1, 5, CD_TILE_WALL);
        wall_rect(g, 10, 9, 1, 5, CD_TILE_WALL);
        add_gate(g, 10, 6, 1, 3, 1);
        add_plate(g, 6, 3, 1);
        g->tiles[7][5] = CD_TILE_PILLAR;
        g->tiles[4][15] = CD_TILE_PILLAR;
        g->tiles[10][15] = CD_TILE_PILLAR;
        add_core(g, 6, 11);
        add_core(g, 16, 7);
        add_sentinel(g, 15, 2, 15, 12);
        break;

    case 1:
        snprintf(g->level_name, sizeof(g->level_name), "SECTOR 02 // PRISM CORRIDOR");
        snprintf(g->level_hint, sizeof(g->level_hint), "Hide behind pillars from turret sweeps. Hold [R] to rewind.");
        g->par_time = 24.0f;
        set_spawn(g, 2, 11);
        set_exit(g, 21, 3);
        wall_rect(g, 6, 4, 1, 6, CD_TILE_WALL);
        wall_rect(g, 17, 5, 1, 6, CD_TILE_WALL);
        g->tiles[7][10] = CD_TILE_PILLAR;
        g->tiles[7][13] = CD_TILE_PILLAR;
        g->tiles[4][12] = CD_TILE_PILLAR;
        g->tiles[10][11] = CD_TILE_PILLAR;
        add_core(g, 4, 3);
        add_core(g, 11, 2);
        add_core(g, 19, 11);
        add_turret(g, 11, 7, 0.0f, 1.05f, 240.0f);
        add_sentinel(g, 14, 11, 20, 11);
        add_plate(g, 19, 11, 1);
        add_gate(g, 19, 1, 1, 4, 1);
        break;

    case 2:
        snprintf(g->level_name, sizeof(g->level_name), "SECTOR 03 // TWIN LOCK");
        snprintf(g->level_hint, sizeof(g->level_hint), "Both plates must be held at once—use an Echo clone.");
        g->par_time = 30.0f;
        set_spawn(g, 2, 7);
        set_exit(g, 21, 7);
        wall_rect(g, 13, 1, 1, 5, CD_TILE_WALL);
        wall_rect(g, 13, 9, 1, 5, CD_TILE_WALL);
        add_gate(g, 13, 6, 1, 3, 1);
        add_plate(g, 8, 2, 1);
        add_plate(g, 8, 12, 1);
        wall_rect(g, 5, 6, 2, 3, CD_TILE_HAZARD);
        g->tiles[3][10] = CD_TILE_PILLAR;
        g->tiles[11][10] = CD_TILE_PILLAR;
        add_core(g, 8, 2);
        add_core(g, 8, 12);
        add_core(g, 17, 4);
        add_core(g, 17, 10);
        add_sentinel(g, 16, 2, 16, 12);
        add_turret(g, 19, 7, 3.14f, 0.9f, 210.0f);
        break;

    case 3:
        snprintf(g->level_name, sizeof(g->level_name), "SECTOR 04 // CROSSFIRE VAULT");
        snprintf(g->level_hint, sizeof(g->level_hint), "Dash [Space] through gaps and lure Seekers around pillars.");
        g->par_time = 35.0f;
        set_spawn(g, 2, 7);
        set_exit(g, 21, 7);
        g->tiles[4][7] = CD_TILE_PILLAR;
        g->tiles[10][7] = CD_TILE_PILLAR;
        g->tiles[4][16] = CD_TILE_PILLAR;
        g->tiles[10][16] = CD_TILE_PILLAR;
        wall_rect(g, 11, 6, 2, 3, CD_TILE_WALL);
        add_core(g, 11, 2);
        add_core(g, 12, 12);
        add_core(g, 18, 3);
        add_core(g, 18, 11);
        add_turret(g, 8, 7, 0.0f, 1.1f, 200.0f);
        add_turret(g, 15, 7, 1.57f, -1.1f, 200.0f);
        add_seeker(g, 18, 7);
        add_sentinel(g, 5, 2, 19, 2);
        break;

    case 4:
    default:
        cd_generate_procedural_level(g, 0x2026C0DEu);
        break;
    }
}
