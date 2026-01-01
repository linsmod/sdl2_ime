#ifndef GAME_H
#define GAME_H

#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// 游戏配置
#define WINDOW_WIDTH 800
#define WINDOW_HEIGHT 600
#define PLAYER_WIDTH 50
#define PLAYER_HEIGHT 50
#define BULLET_WIDTH 8
#define BULLET_HEIGHT 15
#define ENEMY_WIDTH 40
#define ENEMY_HEIGHT 40
#define MAX_BULLETS 100
#define MAX_ENEMIES 50

// 颜色定义
typedef struct {
    Uint8 r, g, b, a;
} Color;

// 玩家结构
typedef struct {
    SDL_Rect rect;
    int speed;
    Color color;
} Player;

// 子弹结构
typedef struct {
    SDL_Rect rect;
    int active;
    int speed;
} Bullet;

// 敌人结构
typedef struct {
    SDL_Rect rect;
    int active;
    int speed;
    Color color;
} Enemy;

// 游戏状态结构
typedef struct {
    Player player;
    Bullet bullets[MAX_BULLETS];
    Enemy enemies[MAX_ENEMIES];
    int score;
    int running;
    Uint32 last_enemy_spawn;
    Uint32 enemy_spawn_interval;
} Game;

// 游戏函数
Game* game_create(void);
void game_destroy(Game *game);
void game_handle_input(Game *game, SDL_Event *event);
void game_update(Game *game, Uint32 delta_time);
void game_render(Game *game, SDL_Renderer *renderer);
void game_spawn_bullet(Game *game);
void game_spawn_enemy(Game *game);

#ifdef __cplusplus
}
#endif

#endif // GAME_H
