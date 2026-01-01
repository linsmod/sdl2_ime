#include "game.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// 创建游戏
Game* game_create(void) {
    Game *game = (Game*)malloc(sizeof(Game));
    if (!game) return NULL;
    
    memset(game, 0, sizeof(Game));
    
    // 初始化玩家
    game->player.rect.x = WINDOW_WIDTH / 2 - PLAYER_WIDTH / 2;
    game->player.rect.y = WINDOW_HEIGHT - PLAYER_HEIGHT - 20;
    game->player.rect.w = PLAYER_WIDTH;
    game->player.rect.h = PLAYER_HEIGHT;
    game->player.speed = 5;
    game->player.color = (Color){0, 150, 255, 255};
    
    // 初始化游戏状态
    game->score = 0;
    game->running = 1;
    game->last_enemy_spawn = 0;
    game->enemy_spawn_interval = 2000;  // 2秒生成一个敌人
    
    return game;
}

// 销毁游戏
void game_destroy(Game *game) {
    if (game) {
        free(game);
    }
}

// 处理输入
void game_handle_input(Game *game, SDL_Event *event) {
    if (!game) return;
    
    const Uint8 *keys = SDL_GetKeyboardState(NULL);
    
    // 玩家移动
    if (keys[SDL_SCANCODE_LEFT] || keys[SDL_SCANCODE_A]) {
        if (game->player.rect.x > 0) {
            game->player.rect.x -= game->player.speed;
        }
    }
    if (keys[SDL_SCANCODE_RIGHT] || keys[SDL_SCANCODE_D]) {
        if (game->player.rect.x < WINDOW_WIDTH - PLAYER_WIDTH) {
            game->player.rect.x += game->player.speed;
        }
    }
}

// 更新游戏
void game_update(Game *game, Uint32 delta_time) {
    if (!game) return;
    
    // 更新子弹
    for (int i = 0; i < MAX_BULLETS; i++) {
        if (game->bullets[i].active) {
            game->bullets[i].rect.y -= game->bullets[i].speed;
            
            // 子弹超出屏幕移除
            if (game->bullets[i].rect.y < -BULLET_HEIGHT) {
                game->bullets[i].active = 0;
            }
        }
    }
    
    // 更新敌人
    for (int i = 0; i < MAX_ENEMIES; i++) {
        if (game->enemies[i].active) {
            game->enemies[i].rect.y += game->enemies[i].speed;
            
            // 敌人超出屏幕移除
            if (game->enemies[i].rect.y > WINDOW_HEIGHT) {
                game->enemies[i].active = 0;
            }
        }
    }
    
    // 子弹与敌人碰撞检测
    for (int i = 0; i < MAX_BULLETS; i++) {
        if (!game->bullets[i].active) continue;
        
        for (int j = 0; j < MAX_ENEMIES; j++) {
            if (!game->enemies[j].active) continue;
            
            SDL_Rect bullet_rect = game->bullets[i].rect;
            SDL_Rect enemy_rect = game->enemies[j].rect;
            
            if (SDL_HasIntersection(&bullet_rect, &enemy_rect)) {
                game->bullets[i].active = 0;
                game->enemies[j].active = 0;
                game->score += 10;
                printf("Hit! Score: %d\n", game->score);
                break;
            }
        }
    }
    
    // 生成敌人
    Uint32 current_time = SDL_GetTicks();
    if (current_time - game->last_enemy_spawn > game->enemy_spawn_interval) {
        game_spawn_enemy(game);
        game->last_enemy_spawn = current_time;
        
        // 随着分数提高，加快生成速度
        if (game->enemy_spawn_interval > 500) {
            game->enemy_spawn_interval -= 10;
        }
    }
}

// 渲染游戏
void game_render(Game *game, SDL_Renderer *renderer) {
    if (!game || !renderer) return;
    
    // 渲染玩家（三角形飞机）
    SDL_SetRenderDrawColor(renderer, game->player.color.r, game->player.color.g,
                           game->player.color.b, game->player.color.a);
    
    SDL_Point points[3] = {
        {game->player.rect.x + PLAYER_WIDTH / 2, game->player.rect.y},
        {game->player.rect.x, game->player.rect.y + PLAYER_HEIGHT},
        {game->player.rect.x + PLAYER_WIDTH, game->player.rect.y + PLAYER_HEIGHT}
    };
    SDL_RenderDrawLines(renderer, points, 3);
    
    // 填充三角形
    for (int y = 0; y < PLAYER_HEIGHT; y++) {
        int x1 = game->player.rect.x + (PLAYER_WIDTH / 2) * (1 - (float)y / PLAYER_HEIGHT);
        int x2 = game->player.rect.x + PLAYER_WIDTH - (PLAYER_WIDTH / 2) * (1 - (float)y / PLAYER_HEIGHT);
        SDL_RenderDrawLine(renderer, x1, game->player.rect.y + y, x2, game->player.rect.y + y);
    }
    
    // 渲染子弹
    for (int i = 0; i < MAX_BULLETS; i++) {
        if (game->bullets[i].active) {
            SDL_SetRenderDrawColor(renderer, 255, 255, 0, 255);
            SDL_RenderFillRect(renderer, &game->bullets[i].rect);
        }
    }
    
    // 渲染敌人
    for (int i = 0; i < MAX_ENEMIES; i++) {
        if (game->enemies[i].active) {
            SDL_SetRenderDrawColor(renderer, game->enemies[i].color.r,
                                   game->enemies[i].color.g, game->enemies[i].color.b, 255);
            SDL_RenderFillRect(renderer, &game->enemies[i].rect);
        }
    }
}

// 发射子弹
void game_spawn_bullet(Game *game) {
    if (!game) return;
    
    for (int i = 0; i < MAX_BULLETS; i++) {
        if (!game->bullets[i].active) {
            game->bullets[i].rect.x = game->player.rect.x + PLAYER_WIDTH / 2 - BULLET_WIDTH / 2;
            game->bullets[i].rect.y = game->player.rect.y;
            game->bullets[i].rect.w = BULLET_WIDTH;
            game->bullets[i].rect.h = BULLET_HEIGHT;
            game->bullets[i].active = 1;
            game->bullets[i].speed = 10;
            break;
        }
    }
}

// 生成敌人
void game_spawn_enemy(Game *game) {
    if (!game) return;
    
    for (int i = 0; i < MAX_ENEMIES; i++) {
        if (!game->enemies[i].active) {
            game->enemies[i].rect.x = rand() % (WINDOW_WIDTH - ENEMY_WIDTH);
            game->enemies[i].rect.y = -ENEMY_HEIGHT;
            game->enemies[i].rect.w = ENEMY_WIDTH;
            game->enemies[i].rect.h = ENEMY_HEIGHT;
            game->enemies[i].active = 1;
            game->enemies[i].speed = 2 + rand() % 3;
            
            // 随机颜色
            game->enemies[i].color.r = 200 + rand() % 56;
            game->enemies[i].color.g = 50 + rand() % 100;
            game->enemies[i].color.b = 50 + rand() % 100;
            
            break;
        }
    }
}
