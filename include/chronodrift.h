#ifndef CHRONODRIFT_H
#define CHRONODRIFT_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* -------------------------------------------------------------------------
 * Core constants
 * ------------------------------------------------------------------------- */
#define CD_TILE_SIZE         48.0f
#define CD_MAP_W             24
#define CD_MAP_H             15
#define CD_WORLD_W           (CD_MAP_W * CD_TILE_SIZE)
#define CD_WORLD_H           (CD_MAP_H * CD_TILE_SIZE)

#define CD_FIXED_DT          (1.0f / 60.0f)
#define CD_HISTORY_CAP       600   /* 10 seconds at 60 Hz */
#define CD_MAX_ECHOES        4
#define CD_MAX_ENEMIES       16
#define CD_MAX_PLATES        12
#define CD_MAX_GATES         12
#define CD_MAX_CORES         16
#define CD_MAX_LASERS        16
#define CD_MAX_PARTICLES     128
#define CD_MAX_LEVELS        5
#define CD_MAX_ECHO_FRAMES   600

#define CD_PLAYER_RADIUS     14.0f
#define CD_PLAYER_SPEED      215.0f
#define CD_DASH_SPEED        520.0f
#define CD_DASH_DURATION     0.16f
#define CD_DASH_COOLDOWN     1.10f
#define CD_PLAYER_MAX_HP     3

/* -------------------------------------------------------------------------
 * Input bitflags
 * ------------------------------------------------------------------------- */
typedef enum {
    CD_IN_NONE   = 0,
    CD_IN_UP     = 1 << 0,
    CD_IN_DOWN   = 1 << 1,
    CD_IN_LEFT   = 1 << 2,
    CD_IN_RIGHT  = 1 << 3,
    CD_IN_DASH   = 1 << 4,
    CD_IN_ECHO   = 1 << 5,
    CD_IN_REWIND = 1 << 6,
    CD_IN_ACTION = 1 << 7
} CdInputFlags;

/* -------------------------------------------------------------------------
 * Tile types
 * ------------------------------------------------------------------------- */
typedef enum {
    CD_TILE_EMPTY  = 0,
    CD_TILE_WALL   = 1,
    CD_TILE_PILLAR = 2,
    CD_TILE_HAZARD = 3,
    CD_TILE_EXIT   = 4
} CdTileType;

/* -------------------------------------------------------------------------
 * Basic math types
 * ------------------------------------------------------------------------- */
typedef struct {
    float x;
    float y;
} CdVec2;

/* -------------------------------------------------------------------------
 * Entities
 * ------------------------------------------------------------------------- */
typedef struct {
    float x, y;
    float vx, vy;
    float facing;
    int   hp;
    int   max_hp;
    float invuln_timer;
    float dash_timer;
    float dash_cooldown;
    float dash_dx, dash_dy;
    int   cores_collected;
    bool  alive;
} CdPlayer;

typedef struct {
    float x, y;
    float facing;
    bool  active;
} CdEchoSample;

typedef struct {
    bool         active;
    int          id;
    int          cursor;
    int          length;
    float        x, y;
    float        facing;
    CdEchoSample samples[CD_MAX_ECHO_FRAMES];
} CdEcho;

typedef enum {
    CD_ENEMY_SENTINEL = 0,
    CD_ENEMY_TURRET   = 1,
    CD_ENEMY_SEEKER   = 2
} CdEnemyKind;

typedef enum {
    CD_AI_PATROL = 0,
    CD_AI_ALERT  = 1,
    CD_AI_CHASE  = 2,
    CD_AI_CHARGE = 3
} CdAiState;

typedef struct {
    bool        active;
    CdEnemyKind kind;
    CdAiState   ai;
    float       x, y;
    float       vx, vy;
    float       facing;
    float       patrol_ax, patrol_ay;
    float       patrol_bx, patrol_by;
    bool        patrol_to_b;
    float       alert_timer;
    float       beam_angle;
    float       beam_speed;
    float       beam_len;
    float       beam_end_x, beam_end_y;
    bool        beam_hot;
    float       radius;
} CdEnemy;

typedef struct {
    bool  active;
    int   id;
    int   channel;
    float x, y;
    float radius;
    bool  pressed;
} CdPlate;

typedef struct {
    bool  active;
    int   id;
    int   channel;
    int   tx, ty;
    int   w, h;
    bool  open;
    float open_amount; /* 0 = closed, 1 = open */
} CdGate;

typedef struct {
    bool  active;
    bool  collected;
    float x, y;
    float bob_phase;
} CdCore;

typedef struct {
    bool  active;
    float x, y;
    float vx, vy;
    float life;
    float max_life;
    float size;
    uint32_t color;
} CdParticle;

typedef enum {
    CD_MODE_PLAYING  = 0,
    CD_MODE_REWIND   = 1,
    CD_MODE_WON      = 2,
    CD_MODE_GAMEOVER = 3
} CdGameMode;

/* -------------------------------------------------------------------------
 * Snapshot stored in circular ChronoBuffer
 * ------------------------------------------------------------------------- */
typedef struct {
    uint32_t   tick;
    CdPlayer   player;
    CdEnemy    enemies[CD_MAX_ENEMIES];
    CdPlate    plates[CD_MAX_PLATES];
    CdGate     gates[CD_MAX_GATES];
    CdCore     cores[CD_MAX_CORES];
    int        cores_remaining;
    int        score;
} CdSnapshot;

/* -------------------------------------------------------------------------
 * Main Game State
 * ------------------------------------------------------------------------- */
typedef struct {
    int        level_index;
    uint32_t   seed;
    uint32_t   tick;
    float      elapsed_time;
    float      par_time;
    int        score;
    int        echoes_spawned;
    int        rewinds_used;
    float      shake_intensity;
    float      hitstop_timer;
    CdGameMode mode;

    uint8_t    tiles[CD_MAP_H][CD_MAP_W];
    char       level_name[48];
    char       level_hint[96];

    CdPlayer   player;
    CdEcho     echoes[CD_MAX_ECHOES];
    CdEnemy    enemies[CD_MAX_ENEMIES];
    CdPlate    plates[CD_MAX_PLATES];
    CdGate     gates[CD_MAX_GATES];
    CdCore     cores[CD_MAX_CORES];
    CdParticle particles[CD_MAX_PARTICLES];

    int        num_enemies;
    int        num_plates;
    int        num_gates;
    int        num_cores;
    int        cores_remaining;

    /* Circular rewind history */
    CdSnapshot history[CD_HISTORY_CAP];
    int        hist_head;
    int        hist_count;

    /* Active echo recording buffer */
    CdEchoSample rec_buf[CD_MAX_ECHO_FRAMES];
    int          rec_count;

    /* Edge detection for single-press buttons */
    uint32_t   prev_input;
    bool       exit_unlocked;
    float      exit_x, exit_y;
} CdGame;

/* -------------------------------------------------------------------------
 * Public API
 * ------------------------------------------------------------------------- */
void  cd_init(CdGame *g, int level_index);
void  cd_reset(CdGame *g);
void  cd_step(CdGame *g, uint32_t input_flags);
bool  cd_rewind_step(CdGame *g);
bool  cd_spawn_echo(CdGame *g);
void  cd_clear_echoes(CdGame *g);

/* Physics & raycasting helpers (exposed for testing) */
bool  cd_tile_is_solid(const CdGame *g, int tx, int ty);
void  cd_resolve_circle_map(const CdGame *g, float *x, float *y, float radius);
bool  cd_raycast(const CdGame *g, float x0, float y0, float x1, float y1,
                 float *out_x, float *out_y, float *out_dist);
float cd_dist(float x0, float y0, float x1, float y1);

/* Level loading */
int   cd_level_count(void);
void  cd_load_level(CdGame *g, int index);
void  cd_generate_procedural_level(CdGame *g, uint32_t seed);

/* JSON serialization for HTTP/UI bridge */
int   cd_serialize_state_json(const CdGame *g, char *buf, size_t buf_size);

/* Software framebuffer renderer (outputs binary PPM P6) */
bool  cd_render_ppm(const CdGame *g, const char *path, int width, int height);

#ifdef __cplusplus
}
#endif

#endif /* CHRONODRIFT_H */
