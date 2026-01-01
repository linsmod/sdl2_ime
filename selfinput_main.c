#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdbool.h>

#include "simple_ime.h"

// 窗口和界面常量
const int WINDOW_WIDTH = 1400;
const int WINDOW_HEIGHT = 700;
const int FONT_SIZE = 24;
const int CANDIDATE_FONT_SIZE = 20;
const int INPUT_BOX_WIDTH = 500;
const int INPUT_BOX_HEIGHT = 50;

// 字体路径
const char* FONT_PATHS[] = {
    "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
    "/usr/share/fonts/truetype/droid/DroidSansFallbackFull.ttf",
    "/usr/share/fonts/truetype/arphic/uming.ttc",
    "/usr/share/fonts/truetype/wqy/wqy-microhei.ttc",
    "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
    NULL
};

// 加载字体
TTF_Font* load_font(int size) {
    for (int i = 0; FONT_PATHS[i] != NULL; i++) {
        TTF_Font *font = TTF_OpenFont(FONT_PATHS[i], size);
        if (font) {
            printf("使用字体: %s\n", FONT_PATHS[i]);
            return font;
        }
    }
    return NULL;
}

// 渲染文本
void render_text(SDL_Renderer *renderer, TTF_Font *font, const char *text,
                 int x, int y, SDL_Color color) {
    if (!text || strlen(text) == 0) return;

    SDL_Surface *surface = TTF_RenderUTF8_Blended(font, text, color);
    if (surface) {
        SDL_Texture *texture = SDL_CreateTextureFromSurface(renderer, surface);
        if (texture) {
            SDL_Rect destRect = {x, y, surface->w, surface->h};
            SDL_RenderCopy(renderer, texture, NULL, &destRect);
            SDL_DestroyTexture(texture);
        }
        SDL_FreeSurface(surface);
    }
}

// 渲染输入框（由应用程序负责）
void render_input_box(SDL_Renderer *renderer, SDL_Rect *input_rect, const char *text,
                      TTF_Font *font, int cursor_visible) {
    if (!input_rect) return;

    // 绘制输入框背景和边框
    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
    SDL_RenderFillRect(renderer, input_rect);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderDrawRect(renderer, input_rect);

    // 显示输入文本
    if (text && strlen(text) > 0) {
        SDL_Color text_color = {0, 0, 0, 255};
        render_text(renderer, font, text, input_rect->x + 10,
                    input_rect->y + 12, text_color);
    }

    // 计算光标位置
    int text_w, text_h;
    TTF_SizeUTF8(font, text ? text : "", &text_w, &text_h);
    int cursor_x = input_rect->x + 10 + text_w;
    int cursor_y = input_rect->y + 12;

    // 绘制光标
    if (cursor_visible) {
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_Rect cursor_rect = {cursor_x, cursor_y, 2, text_h};
        SDL_RenderFillRect(renderer, &cursor_rect);
    }
}

// 判断一个字节是否是 UTF-8 字符的起始字节
bool is_utf8_start(unsigned char b) {
    return (b & 0x80) == 0 ||        // ASCII
           (b & 0xE0) == 0xC0 ||     // 2-byte start
           (b & 0xF0) == 0xE0 ||     // 3-byte start
           (b & 0xF8) == 0xF0;       // 4-byte start
}

// 计算 UTF-8 字符串中的 Unicode 码点数量（字符数）
size_t utf8_strlen(const char *s) {
    if (!s) return 0;
    size_t count = 0;
    const unsigned char *p = (const unsigned char *)s;
    while (*p) {
        if (is_utf8_start(*p)) {
            count++;
        }
        p++;
    }
    return count;
}

// 删除 UTF-8 字符串的最后一个字符（原地修改）
void delete_last_utf8_char(char *str) {
    if (str == NULL) return;
    size_t len = strlen(str);
    if (len == 0) return;

    // 从末尾向前找第一个起始字节
    size_t i = len - 1;
    while (i > 0 && !is_utf8_start((unsigned char)str[i])) {
        i--;
    }
    // 此时 str[i] 是最后一个字符的起始位置
    str[i] = '\0';
}

int main(int argc, char *argv[]) {
    printf("=== 演示：SDL2集成输入法程序（基于 SimpleIME） ===\n\n");

    // 初始化 SDL
    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        fprintf(stderr, "SDL 初始化失败: %s\n", SDL_GetError());
        return 1;
    }

    // 禁用系统输入法
    SDL_SetHint(SDL_HINT_IME_INTERNAL_EDITING, "0");
    SDL_SetHint(SDL_HINT_IME_SHOW_UI, "0");
    SDL_StopTextInput();

    // 初始化 SDL_ttf
    if (TTF_Init() < 0) {
        fprintf(stderr, "SDL_ttf 初始化失败: %s\n", TTF_GetError());
        SDL_Quit();
        return 1;
    }

    // 初始化输入法
    if (!simple_ime_init()) {
        fprintf(stderr, "输入法初始化失败\n");
        TTF_Quit();
        SDL_Quit();
        return 1;
    }

    // 创建窗口
    SDL_Window *window = SDL_CreateWindow(
        "演示：SDL2集成输入法 - 基于 SimpleIME", SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED, WINDOW_WIDTH, WINDOW_HEIGHT, SDL_WINDOW_SHOWN);

    if (!window) {
        fprintf(stderr, "窗口创建失败: %s\n", SDL_GetError());
        simple_ime_shutdown();
        TTF_Quit();
        SDL_Quit();
        return 1;
    }

    // 创建渲染器
    SDL_Renderer *renderer = SDL_CreateRenderer(
        window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);

    if (!renderer) {
        fprintf(stderr, "渲染器创建失败: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        simple_ime_shutdown();
        TTF_Quit();
        SDL_Quit();
        return 1;
    }

    // 加载字体
    TTF_Font *font = load_font(FONT_SIZE);
    if (!font) {
        fprintf(stderr, "警告: 无法加载字体\n");
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        simple_ime_shutdown();
        TTF_Quit();
        SDL_Quit();
        return 1;
    }

    // === 应用程序管理的输入框 ===
    // 输入框位置和大小
    SDL_Rect input_rect = {(WINDOW_WIDTH - INPUT_BOX_WIDTH) / 2, 200, INPUT_BOX_WIDTH, INPUT_BOX_HEIGHT};
    
    // 最大输入字符数（Unicode字符数）
    #define MAX_INPUT_LEN 100
    
    // 文本缓冲区（由应用程序管理）
    char *input_text = strdup("");
    
    // === 消息队列 ===
    #define MAX_MESSAGES 5
    #define MAX_MESSAGE_LEN 128
    
    // 消息队列结构
    typedef struct {
        char messages[MAX_MESSAGES][MAX_MESSAGE_LEN];
        int count;
        int start;  // 循环队列起始位置
    } MessageQueue;
    
    MessageQueue msg_queue = {0};
    
    // 添加消息到队列
    void add_message(MessageQueue *queue, const char *msg) {
        if (!msg || !queue) return;
        
        // 将消息添加到队列末尾
        int index = (queue->start + queue->count) % MAX_MESSAGES;
        strncpy(queue->messages[index], msg, MAX_MESSAGE_LEN - 1);
        queue->messages[index][MAX_MESSAGE_LEN - 1] = '\0';
        
        // 如果队列已满，移除最旧的消息
        if (queue->count < MAX_MESSAGES) {
            queue->count++;
        } else {
            queue->start = (queue->start + 1) % MAX_MESSAGES;
        }
    }
    
    // 渲染消息队列
    void render_messages(SDL_Renderer *renderer, TTF_Font *font, MessageQueue *queue, int x, int y) {
        if (!queue || queue->count == 0) return;
        
        SDL_Color msg_color = {150, 150, 150, 255};
        int line_height = 24;
        
        // 从旧到新显示消息，最新的在最下面
        for (int i = 0; i < queue->count; i++) {
            int index = (queue->start + i) % MAX_MESSAGES;
            int msg_y = y + i * line_height;
            render_text(renderer, font, queue->messages[index], x, msg_y, msg_color);
        }
    }
    
    // 创建输入法（应用程序提供位置、字体、文本指针）
    // 状态指示器相对于输入框的偏移：右侧10像素，垂直对齐
    void commit_callback(const char *text, const char* type, void *userdata) {
        // 文本提交回调，将文本追加到输入缓冲区
        printf("[commit_callback] 提交文本: type='%s', text='%s'\n", type ? type : "NULL", text ? text : "NULL");
        if (text) {
            // 检查当前字符数
            size_t current_char_count = utf8_strlen(input_text);
            printf("[commit_callback] 当前字符数: %zu, 最大允许: %d\n", current_char_count, MAX_INPUT_LEN);
            
            // 计算要添加的文本的字符数
            size_t added_char_count = utf8_strlen(text);
            size_t new_char_count = current_char_count + added_char_count;
            
            // 限制输入长度
            if (new_char_count > MAX_INPUT_LEN) {
                printf("[commit_callback] 输入超过最大长度限制，忽略\n");
                return;
            }
            
            // 追加文本
            size_t old_len = strlen(input_text);
            size_t add_len = strlen(text);
            input_text = (char*)realloc(input_text, old_len + add_len + 1);
            strcpy(input_text + old_len, text);
            printf("[commit_callback] 追加文本到缓冲区成功，新缓冲区长度: %zu, 字符数: %zu\n", 
                   strlen(input_text), utf8_strlen(input_text));
        }
    };
    
    SimpleIME *ime = simple_ime_create(font, &input_rect, INPUT_BOX_WIDTH + 10, 0);
    if (!ime) {
        fprintf(stderr, "输入法创建失败\n");
        if (input_text) free(input_text);
        TTF_CloseFont(font);
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        simple_ime_shutdown();
        TTF_Quit();
        SDL_Quit();
        return 1;
    }

    // 输入框焦点状态
    int input_focused = 1;
    bool get_input_focused(){
        return input_focused;
    };
    ime->on_composing_commit = commit_callback;
    ime->is_inputable_fn = get_input_focused;
    
    // 默认激活输入法
    simple_ime_set_active(ime, 1);

    printf("\n=== 程序已启动 ===\n");
    printf("说明: 本程序使用 SimpleIME 输入法引擎，不依赖系统输入法\n");
    printf("\n操作说明:\n");
    printf("  - 输入框默认激活，可直接输入\n");
    printf("  - 直接输入拼音进行中文输入\n");
    printf("  - 数字键 1-9: 选择候选词\n");
    printf("  - 空格键: 选择第一个候选词\n");
    printf("  - 回车键: 提交当前输入并发送消息\n");
    printf("  - Backspace: 删除字符\n");
    printf("  - ESC: 退出程序\n");
    printf("  - 上下键: 选择候选词\n");
    printf("  - Shift释放: 切换中英文模式\n");
    printf("  - 点击[简/繁/EN]框: 切换简繁体或查看状态\n");
    printf("\n");

    // 主循环
    int running = 1;
    Uint32 last_time = SDL_GetTicks();
    Uint32 last_cursor_blink = 0;
    int cursor_visible = 1;
    
    // 辅助函数：同步设置输入框焦点和输入法激活状态
    void set_input_focus(int focused) {
        if (input_focused == focused) return;
        input_focused = focused;
        simple_ime_set_active(ime, focused);
        printf("[程序] 输入框%s焦点\n", focused ? "获得" : "失去");
    }

    while (running) {
        Uint32 current_time = SDL_GetTicks();
        Uint32 delta_time = current_time - last_time;
        last_time = current_time;
        
        // 光标闪烁
        if (current_time - last_cursor_blink > 500) {
            cursor_visible = !cursor_visible;
            last_cursor_blink = current_time;
        }
        
        // 处理事件
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            // 鼠标点击事件：让输入法处理
            if (event.type == SDL_MOUSEBUTTONDOWN) {
                simple_ime_onmousedown(ime, &event.button);
            }

            if (event.type == SDL_QUIT) {
                running = 0;
            } else if (event.type == SDL_KEYDOWN) {
                // 如果输入框激活，让输入法处理
                if (simple_ime_onkeydown(ime, &event.key)) {
                    continue;
                }
                
                // ESC退出程序
                if (event.key.keysym.sym == SDLK_ESCAPE) {
                    running = 0;
                    continue;
                }
                // 回车键处理
                else if (event.key.keysym.sym == SDLK_RETURN) {
                    if (input_focused) {
                        // 输入框已激活，发送消息到控制台
                        printf("[程序] 发送消息: '%s'\n", input_text);
                        
                        // 添加消息到队列
                        if (strlen(input_text) > 0) {
                            char msg_display[MAX_MESSAGE_LEN];
                            snprintf(msg_display, sizeof(msg_display), "发送: %s", input_text);
                            add_message(&msg_queue, msg_display);
                        }
                        
                        // 清空输入框
                        free(input_text);
                        input_text = strdup("");
                    } else {
                        // 输入框未激活，激活输入框
                        set_input_focus(1);
                    }
                    continue;
                }
                // BackSpace键处理
                else if (event.key.keysym.sym == SDLK_BACKSPACE && input_focused) {
                    // 删除最后一个字符
                    delete_last_utf8_char(input_text);
                    printf("[程序] 删除字符，当前内容: '%s'\n", input_text);
                    continue;
                }
            } else if (event.type == SDL_KEYUP) {
                // 如果输入框激活，让输入法处理KEYUP
                simple_ime_onkeyup(ime, &event.key);
            } else if (event.type == SDL_MOUSEMOTION) {
                // 让输入法处理鼠标移动事件（用于hover效果）
                simple_ime_onmousemove(ime, &event.motion);
            } else if (event.type == SDL_MOUSEBUTTONUP) {
                // 让输入法处理鼠标释放事件
                if (simple_ime_onmouseup(ime, &event.button)) {
                    continue;
                }
            }
        }

        // 清屏
        SDL_SetRenderDrawColor(renderer, 240, 240, 240, 255);
        SDL_RenderClear(renderer);
        
        // 更新输入法状态 - 始终激活
        simple_ime_update(ime);
        render_input_box(renderer, &input_rect, input_text, font, cursor_visible);
        
        // 渲染标题
        render_text(renderer, font, "演示：SDL2集成输入法 (基于 SimpleIME)",
                    (WINDOW_WIDTH - 400) / 2, 80, (SDL_Color){50, 50, 50, 255});

        // 渲染当前文本
        char info_text[512];
        snprintf(info_text, sizeof(info_text), "当前输入: %s", input_text);
        render_text(renderer, font, info_text, 100, 350, (SDL_Color){100, 100, 100, 255});

        // 渲染提示
        render_text(renderer, font, "提示: 直接输入拼音，使用数字键选择候选词", 100,
                    400, (SDL_Color){150, 150, 150, 255});

        // 渲染消息队列（在输入框下方）
        render_messages(renderer, font, &msg_queue, input_rect.x, input_rect.y + input_rect.h + 10);
        
        // === 输入法渲染候选词和状态指示器 ===
        simple_ime_render(renderer, ime);
        
        SDL_RenderPresent(renderer);
    }

    // 清理
    simple_ime_destroy(ime);
    if (input_text) free(input_text);
    TTF_CloseFont(font);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    simple_ime_shutdown();
    TTF_Quit();
    SDL_Quit();

    printf("\n=== 程序退出 ===\n");
    return 0;
}