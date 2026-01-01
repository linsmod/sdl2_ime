#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <rime_api.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "simple_ime.h"

// 窗口和界面常量
const int WINDOW_WIDTH = 1400;
const int WINDOW_HEIGHT = 700;

// 全局变量
RimeApi *api = NULL;

// 初始化 Rime（使用本地静态库）
static int init_rime(void) {
  printf("\n=== Rime 初始化（静态构建） ===\n");

  // 使用 rime_input_lib 的初始化函数
  RimeInitStatus status = rime_input_init(NULL, NULL, NULL);
  if (status != RIME_INIT_SUCCESS) {
    fprintf(stderr, "错误: Rime 初始化失败 (status=%d)\n", status);
    return 0;
  }

  // 获取 API 指针
  api = rime_get_api();
  if (!api) {
    fprintf(stderr, "错误: 无法获取 Rime API\n");
    return 0;
  }

  printf("共享数据目录: %s\n", api->get_shared_data_dir());
  printf("用户数据目录: %s\n", api->get_user_data_dir());

  // 部署在初始化时自动完成

  // 获取可用的 schema 列表
  RimeSchemaList schema_list = {0};
  if (api->get_schema_list(&schema_list)) {
    printf("\n可用的输入方案:\n");
    for (size_t i = 0; i < schema_list.size; i++) {
      printf("  - %s (%s)\n", schema_list.list[i].schema_id,
             schema_list.list[i].name);
    }
    api->free_schema_list(&schema_list);
  }

  printf("\n=== Rime 初始化完成 ===\n\n");
  return 1;
}

// 关闭 Rime
static void shutdown_rime(void) {
  if (api) {
    api->finalize();
    api = NULL;
  }
}

// 主函数
int main(int argc, char *argv[]) {
  printf("=== SDL 自主输入法程序 ===\n\n");

  // 初始化 Rime
  if (!init_rime()) {
    fprintf(stderr, "Rime 初始化失败\n");
    return 1;
  }

  // 初始化 SDL
  if (SDL_Init(SDL_INIT_VIDEO) < 0) {
    fprintf(stderr, "SDL 初始化失败: %s\n", SDL_GetError());
    shutdown_rime();
    return 1;
  }

  // 禁用 SDL 的系统输入法（IME），使用我们自己的 Rime 输入法
  SDL_SetHint(SDL_HINT_IME_INTERNAL_EDITING, "0");
  SDL_SetHint(SDL_HINT_IME_SHOW_UI, "0");
  SDL_SetHint(SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS, "0");

  // 初始化 SDL_ttf
  if (TTF_Init() < 0) {
    fprintf(stderr, "SDL_ttf 初始化失败: %s\n", TTF_GetError());
    SDL_Quit();
    shutdown_rime();
    return 1;
  }

  // 创建窗口
  SDL_Window *window = SDL_CreateWindow(
      "SDL 自主输入法 - 基于 Rime", SDL_WINDOWPOS_CENTERED,
      SDL_WINDOWPOS_CENTERED, WINDOW_WIDTH, WINDOW_HEIGHT, SDL_WINDOW_SHOWN);

  if (!window) {
    fprintf(stderr, "窗口创建失败: %s\n", SDL_GetError());
    TTF_Quit();
    SDL_Quit();
    shutdown_rime();
    return 1;
  }

  // 创建渲染器
  SDL_Renderer *renderer = SDL_CreateRenderer(
      window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);

  if (!renderer) {
    fprintf(stderr, "渲染器创建失败: %s\n", SDL_GetError());
    SDL_DestroyWindow(window);
    TTF_Quit();
    SDL_Quit();
    shutdown_rime();
    return 1;
  }

  // 明确禁用 SDL 的文本输入，确保不使用系统输入法
  // 独立程序只需要接收原始键盘事件
  SDL_StopTextInput();

  // 加载字体
  const char *font_paths[] = {
      "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
      "/usr/share/fonts/truetype/droid/DroidSansFallbackFull.ttf",
      "/usr/share/fonts/truetype/arphic/uming.ttc",
      "/usr/share/fonts/truetype/wqy/wqy-microhei.ttc", NULL};

  TTF_Font *font = NULL;
  for (int i = 0; font_paths[i] != NULL; i++) {
    font = TTF_OpenFont(font_paths[i], FONT_SIZE);
    if (font) {
      printf("使用字体: %s\n", font_paths[i]);
      break;
    }
  }

  if (!font) {
    fprintf(stderr, "警告: 无法加载中文字体\n");
    font = TTF_OpenFont("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
                        FONT_SIZE);
    if (!font) {
      SDL_DestroyRenderer(renderer);
      SDL_DestroyWindow(window);
      TTF_Quit();
      SDL_Quit();
      shutdown_rime();
      return 1;
    }
  }

  TTF_Font *candidate_font = TTF_OpenFont(
      font_paths[0] ? font_paths[0]
                    : "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
      CANDIDATE_FONT_SIZE);
  if (!candidate_font) {
    candidate_font = font;
  }

  // 创建文本输入框
  InputMethodEditor *input_box = create_text_input_box(
      (WINDOW_WIDTH - INPUT_BOX_WIDTH) / 2, 200, font, candidate_font);

  if (!input_box) {
    fprintf(stderr, "错误: 无法创建输入框\n");
    TTF_CloseFont(font);
    if (candidate_font != font)
      TTF_CloseFont(candidate_font);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    TTF_Quit();
    SDL_Quit();
    shutdown_rime();
    return 1;
  }

  printf("\n=== 程序已启动 ===\n");
  printf("说明: 本程序使用 Rime 输入法引擎，不依赖系统输入法\n");
  printf("\n操作说明:\n");
  printf("  - 直接输入拼音进行中文输入\n");
  printf("  - 数字键 1-9: 选择候选词\n");
  printf("  - 空格键: 选择第一个候选词\n");
  printf("  - 回车键: 提交当前输入\n");
  printf("  - Backspace: 删除字符\n");
  printf("  - ESC: 取消当前输入\n");
  printf("  - 上下键: 选择候选词\n");
  printf("  - Ctrl+Space: 切换中英文模式\n");
  printf("  - 点击[简/繁]框: 切换简繁体\n");
  printf("  - 点击[SHIFT]按钮: 切换中英文模式\n");
  printf("\n");

  // 主循环
  int running = 1;
  Uint32 last_time = SDL_GetTicks();

  while (running) {
    Uint32 current_time = SDL_GetTicks();
    Uint32 delta_time = current_time - last_time;
    last_time = current_time;

    // 处理事件
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
      if (event.type == SDL_QUIT) {
        running = 0;
      } else if (event.type == SDL_KEYDOWN) {
        printf("[DEBUG] KEYDOWN: keycode=%d, scancode=%d\n",
               event.key.keysym.sym, event.key.keysym.scancode);
        handle_key_event(input_box, &event.key);
      } else if (event.type == SDL_KEYUP) {
        // Shift 键抬起时切换中英文模式并释放按钮效果（但如果有组合键则不切换）
        if (event.key.keysym.sym == SDLK_LSHIFT ||
            event.key.keysym.sym == SDLK_RSHIFT) {
          input_box->shift_pressed = 0;
          // 检查是否有其他修饰键（Ctrl、Alt等），如果有则不切换模式
          if (!(event.key.keysym.mod & (KMOD_CTRL | KMOD_ALT))) {
            // 在 Shift 键抬起时切换中英文模式
            int current_mode = rime_input_get_option(input_box->session_id, "ascii_mode");
            int new_mode = current_mode ? 0 : 1;
            rime_input_set_option(input_box->session_id, "ascii_mode", new_mode);
            printf("[INFO] Toggle input mode on KEYUP: %s mode (ascii_mode=%d)\n",
                   new_mode == 0 ? "中文" : "英文", new_mode);
            // 如果正在输入拼音，取消输入
            if (input_box->composition_active) {
              rime_input_clear(input_box->session_id);
              update_from_rime_result(input_box);
            }
          } else {
            printf("[DEBUG] Shift released with modifiers, not toggling mode\n");
          }
        }
      } else if (event.type == SDL_MOUSEBUTTONDOWN) {
        // 鼠标左键点击
        if (event.button.button == SDL_BUTTON_LEFT) {
          int mouse_x = event.button.x;
          int mouse_y = event.button.y;
          SDL_Rect *rect = &input_box->status_rect;

          // 检查是否点击了状态指示器
          if (mouse_x >= rect->x && mouse_x <= rect->x + rect->w &&
              mouse_y >= rect->y && mouse_y <= rect->y + rect->h) {
            // 检查是否在英文模式下，如果是则不允许切换简繁体
            int ascii_mode =
                rime_input_get_option(input_box->session_id, "ascii_mode");
            if (ascii_mode == 1) {
              printf("[INFO] 在英文模式下不允许切换简繁体\n");
            } else {
              // 切换简繁体
              int current_simplification = rime_input_get_option(
                  input_box->session_id, "simplification");
              int new_simplification = current_simplification ? 0 : 1;
              rime_input_set_option(input_box->session_id, "simplification",
                                    new_simplification);
              printf("[INFO] Toggle simplification: %s (simplification=%d)\n",
                     new_simplification == 1 ? "简体" : "繁体",
                     new_simplification);

              // 如果正在输入拼音，清空输入
              if (input_box->composition_active) {
                rime_input_clear(input_box->session_id);
                update_from_rime_result(input_box);
              }
            }
          }

          // 检查是否点击了 SHIFT 按钮
          SDL_Rect *shift_rect = &input_box->shift_rect;
          if (mouse_x >= shift_rect->x && mouse_x <= shift_rect->x + shift_rect->w &&
              mouse_y >= shift_rect->y && mouse_y <= shift_rect->y + shift_rect->h) {
            input_box->shift_pressed = 1;

            // 切换中英文输入模式
            int current_mode = rime_input_get_option(input_box->session_id, "ascii_mode");
            int new_mode = current_mode ? 0 : 1;
            rime_input_set_option(input_box->session_id, "ascii_mode", new_mode);
            printf("[INFO] Toggle input mode via SHIFT button: %s mode (ascii_mode=%d)\n",
                   new_mode == 0 ? "中文" : "英文", new_mode);

            // 如果正在输入拼音，清空输入
            if (input_box->composition_active) {
              rime_input_clear(input_box->session_id);
              update_from_rime_result(input_box);
            }
          }
        }
      } else if (event.type == SDL_MOUSEBUTTONUP) {
        // 鼠标抬起时释放 SHIFT 按钮
        if (event.button.button == SDL_BUTTON_LEFT) {
          input_box->shift_pressed = 0;
        }
      }
    }

    // 更新
    update_cursor(input_box, delta_time);

    // 清屏
    SDL_SetRenderDrawColor(renderer, 240, 240, 240, 255);
    SDL_RenderClear(renderer);

    // 渲染标题
    render_text(renderer, font, "SDL 自主输入法 (基于 Rime)",
                (WINDOW_WIDTH - 400) / 2, 80, (Color){50, 50, 50, 255});

    // 渲染状态指示器（EN/简/繁）
    render_status_indicator(renderer, input_box);

    // 渲染 SHIFT 按钮
    render_shift_button(renderer, input_box);

    // 渲染输入框
    render_text_input_box(renderer, input_box);

    // 渲染当前文本
    char info_text[512];
    snprintf(info_text, sizeof(info_text), "当前输入: %s", input_box->text);
    render_text(renderer, font, info_text, 100, 350, (Color){100, 100, 100, 255});

    // 渲染提示
    render_text(renderer, font, "提示: 直接输入拼音，使用数字键选择候选词", 100,
                400, (Color){150, 150, 150, 255});

    // 显示当前输入方案
    const char *schema_id =
        rime_input_get_current_schema(input_box->session_id);
    char schema_text[256];
    snprintf(schema_text, sizeof(schema_text), "当前方案: %s",
             schema_id ? schema_id : "未知");
    render_text(renderer, font, schema_text, 100, 450, (Color){150, 150, 150, 255});

    SDL_RenderPresent(renderer);
  }

  // 清理
  destroy_text_input_box(input_box);
  TTF_CloseFont(font);
  if (candidate_font != font)
    TTF_CloseFont(candidate_font);
  SDL_DestroyRenderer(renderer);
  SDL_DestroyWindow(window);
  TTF_Quit();
  SDL_Quit();
  shutdown_rime();

  printf("\n=== 程序退出 ===\n");
  return 0;
}
