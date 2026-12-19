#include "chronodrift.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int cd_run_server(int port);

static void run_demo_preview(const char *out_dir) {
    static CdGame g;
    char path[256];

    /* Scene 1: Sector 01 moving toward plate and core */
    cd_init(&g, 0);
    for (int i = 0; i < 65; i++) cd_step(&g, CD_IN_RIGHT);
    for (int i = 0; i < 45; i++) cd_step(&g, CD_IN_UP);
    cd_spawn_echo(&g);
    for (int i = 0; i < 55; i++) cd_step(&g, CD_IN_DOWN);
    for (int i = 0; i < 30; i++) cd_step(&g, CD_IN_RIGHT);
    snprintf(path, sizeof(path), "%s/gameplay.ppm", out_dir);
    cd_render_ppm(&g, path, 960, 600);

    /* Scene 2: Sector 03 Twin Lock with active Echo */
    cd_init(&g, 2);
    for (int i = 0; i < 70; i++) cd_step(&g, CD_IN_RIGHT);
    for (int i = 0; i < 55; i++) cd_step(&g, CD_IN_UP);
    cd_spawn_echo(&g);
    for (int i = 0; i < 90; i++) cd_step(&g, CD_IN_DOWN);
    snprintf(path, sizeof(path), "%s/echo_puzzle.ppm", out_dir);
    cd_render_ppm(&g, path, 960, 600);

    /* Scene 3: Sector 02 Rewind timeline active */
    cd_init(&g, 1);
    for (int i = 0; i < 120; i++) cd_step(&g, CD_IN_RIGHT | CD_IN_UP);
    for (int i = 0; i < 20; i++) cd_step(&g, CD_IN_REWIND);
    snprintf(path, sizeof(path), "%s/rewind_timeline.ppm", out_dir);
    cd_render_ppm(&g, path, 960, 600);

    printf("Rendered 3 preview frames to %s/\n", out_dir);
}

int main(int argc, char **argv) {
    if (argc >= 2 && strcmp(argv[1], "--preview") == 0) {
        const char *dir = argc >= 3 ? argv[2] : "docs/screenshots";
        run_demo_preview(dir);
        return 0;
    }

    int port = 8080;
    if (argc >= 2 && strcmp(argv[1], "--port") == 0 && argc >= 3) {
        port = atoi(argv[2]);
        if (port <= 0 || port > 65535) port = 8080;
    }

    return cd_run_server(port);
}
