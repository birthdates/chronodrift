#include "chronodrift.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static int tests_run = 0;

#define RUN_TEST(fn) do { \
    printf("  [TEST] %-34s ", #fn); \
    fn(); \
    tests_run++; \
    printf("PASS\n"); \
} while (0)

static void test_init_and_bounds(void) {
    CdGame g;
    cd_init(&g, 0);
    assert(g.player.alive);
    assert(g.player.hp == CD_PLAYER_MAX_HP);
    assert(g.num_cores > 0);
    assert(cd_tile_is_solid(&g, 0, 0));
    assert(cd_tile_is_solid(&g, CD_MAP_W - 1, CD_MAP_H - 1));
    assert(cd_tile_is_solid(&g, -1, 5));
}

static void test_movement_and_collision(void) {
    CdGame g;
    cd_init(&g, 0);
    float x0 = g.player.x;
    for (int i = 0; i < 30; i++) cd_step(&g, CD_IN_RIGHT);
    assert(g.player.x > x0);

    /* Push hard into top wall and verify containment */
    for (int i = 0; i < 200; i++) cd_step(&g, CD_IN_UP);
    assert(g.player.y >= CD_TILE_SIZE + CD_PLAYER_RADIUS - 0.5f);
}

static void test_chronobuffer_rewind(void) {
    CdGame g;
    cd_init(&g, 0);
    float start_x = g.player.x;
    for (int i = 0; i < 40; i++) cd_step(&g, CD_IN_RIGHT);
    float moved_x = g.player.x;
    assert(moved_x > start_x + 40.0f);
    assert(g.hist_count >= 40);

    for (int i = 0; i < 40; i++) cd_rewind_step(&g);
    assert(fabsf(g.player.x - start_x) < 1.0f);
    assert(g.mode == CD_MODE_REWIND);
}

static void test_echo_spawn_and_replay(void) {
    CdGame g;
    cd_init(&g, 0);
    for (int i = 0; i < 25; i++) cd_step(&g, CD_IN_RIGHT);
    assert(cd_spawn_echo(&g));
    assert(g.echoes[0].active);
    assert(g.echoes[0].length == 25);

    int prev_cursor = g.echoes[0].cursor;
    cd_step(&g, CD_IN_NONE);
    assert(g.echoes[0].cursor != prev_cursor);

    cd_clear_echoes(&g);
    assert(!g.echoes[0].active);
}

static void test_raycast_occlusion(void) {
    CdGame g;
    cd_init(&g, 0);
    float hx = 0.0f, hy = 0.0f, dist = 0.0f;
    /* Ray heading straight into left outer wall */
    bool hit = cd_raycast(&g, g.player.x, g.player.y, 0.0f, g.player.y, &hx, &hy, &dist);
    assert(hit);
    assert(hx > 0.0f && hx < g.player.x);
    assert(dist > 0.0f);
}

static void test_all_levels_load(void) {
    CdGame g;
    for (int i = 0; i < cd_level_count(); i++) {
        cd_init(&g, i);
        assert(g.player.alive);
        assert(g.num_cores > 0);
        assert(strlen(g.level_name) > 0);
    }
}

static void test_procedural_determinism(void) {
    CdGame a, b;
    cd_generate_procedural_level(&a, 0x1337CAFEu);
    cd_generate_procedural_level(&b, 0x1337CAFEu);
    assert(memcmp(a.tiles, b.tiles, sizeof(a.tiles)) == 0);
    assert(a.num_cores == b.num_cores);
    assert(a.num_enemies == b.num_enemies);
}

static void test_json_serialization(void) {
    CdGame g;
    cd_init(&g, 0);
    char buf[32768];
    int n = cd_serialize_state_json(&g, buf, sizeof(buf));
    assert(n > 200);
    assert(strstr(buf, "\"player\"") != NULL);
    assert(strstr(buf, "\"tiles\"") != NULL);
    assert(strstr(buf, "\"echoes\"") != NULL);
}

int main(void) {
    printf("Running CHRONODRIFT engine test suite:\n");
    RUN_TEST(test_init_and_bounds);
    RUN_TEST(test_movement_and_collision);
    RUN_TEST(test_chronobuffer_rewind);
    RUN_TEST(test_echo_spawn_and_replay);
    RUN_TEST(test_raycast_occlusion);
    RUN_TEST(test_all_levels_load);
    RUN_TEST(test_procedural_determinism);
    RUN_TEST(test_json_serialization);
    printf("All %d tests passed.\n", tests_run);
    return 0;
}
