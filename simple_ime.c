#include "simple_ime.h"
#include <rime_api.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// 直接使用 librime API（跳过 rime_input_lib 封装）
static RimeApi *rime_api = NULL;

#define MAX_PREEDIT_LENGTH 128

// 判断是否是可打印字符（参考 VRime: isPrintable）
// 包括：字母 a-z、数字 0-9、空格、以及常见标点符号
static int is_printable(SDL_Keycode key) {
    // 字母
    if (key >= SDLK_a && key <= SDLK_z) {
        return 1;
    }
    // 数字
    if (key >= SDLK_0 && key <= SDLK_9) {
        return 1;
    }
    // 空格
    if (key == SDLK_SPACE) {
        return 1;
    }
    // 标点符号（参考 VRime 的 isPrintable 正则表达式）
    // /[a-z0-9!"#$%&'()*+,./:;<=>?@[\]^_`{|}~-]/i
    switch (key) {
        case SDLK_EXCLAIM:       // !
        case SDLK_QUOTEDBL:      // "
        case SDLK_HASH:          // #
        case SDLK_DOLLAR:        // $
        case SDLK_PERCENT:       // %
        case SDLK_AMPERSAND:     // &
        case SDLK_QUOTE:         // '
        case SDLK_LEFTPAREN:     // (
        case SDLK_RIGHTPAREN:    // )
        case SDLK_ASTERISK:      // *
        case SDLK_PLUS:          // +
        case SDLK_COMMA:         // ,
        case SDLK_MINUS:         // -
        case SDLK_PERIOD:        // .
        case SDLK_SLASH:         // /
        case SDLK_COLON:         // :
        case SDLK_SEMICOLON:     // ;
        case SDLK_LESS:          // <
        case SDLK_EQUALS:       // =
        case SDLK_GREATER:       // >
        case SDLK_QUESTION:      // ?
        case SDLK_AT:            // @
        case SDLK_LEFTBRACKET:   // [
        case SDLK_BACKSLASH:     // \ (Shift+后是 |)
        case SDLK_RIGHTBRACKET:  // ]
        case SDLK_CARET:         // ^
        case SDLK_UNDERSCORE:    // _
        case SDLK_BACKQUOTE:     // ` (Shift+后是 ~)
            return 1;
        default:
            return 0;
    }
}

// 将SDL键码转换为Rime键值
// 参考 VRime 的 RIME_KEY_MAP
static int sdl_to_rime_key(SDL_Keycode key, int has_shift) {
    // 字母 - 根据 has_shift 返回大写或小写
    // 这是与 VRime 的关键区别：VRime 直接使用 event.key，自动反映 Shift 状态
    // 在 SDL 中，我们需要手动处理 Shift 对大小写的影响
    if (key >= SDLK_a && key <= SDLK_z) {
        // 如果按下了 Shift 键，返回大写字母；否则返回小写字母
        return has_shift ? (key - SDLK_a + 'A') : (key - SDLK_a + 'a');
    }
    // 数字 - 根据 has_shift 返回符号或数字
    // 注意：Shift+1='!', Shift+2='@', 等等
    if (key >= SDLK_0 && key <= SDLK_9) {
        if (has_shift) {
            // Shift + 数字键的符号映射
            const char *shift_digits = "!@#$%^&*()";
            return shift_digits[key - SDLK_0];
        } else {
            return key - SDLK_0 + '0';
        }
    }
    
    // 特殊功能键和标点符号映射
    switch (key) {
        // 特殊功能键
        case SDLK_SPACE: return 0x20;
        case SDLK_RETURN: return 0xff0d;
        case SDLK_ESCAPE: return 0xff1b;
        case SDLK_TAB: return 0xff09;
        case SDLK_BACKSPACE: return 0xff08;
        case SDLK_DELETE: return 0xffff;
        case SDLK_HOME: return 0xff50;
        case SDLK_END: return 0xff57;
        case SDLK_PAGEUP: return 0xff55;
        case SDLK_PAGEDOWN: return 0xff56;
        case SDLK_UP: return 0xff52;
        case SDLK_DOWN: return 0xff54;
        case SDLK_LEFT: return 0xff51;
        case SDLK_RIGHT: return 0xff53;
        
        // 标点符号映射（参考 VRime 的 RIME_KEY_MAP）
        case SDLK_EXCLAIM: return '!';      // !
        case SDLK_QUOTEDBL: return '"';     // "
        case SDLK_HASH: return '#';         // #
        case SDLK_DOLLAR: return '$';       // $
        case SDLK_PERCENT: return '%';      // %
        case SDLK_AMPERSAND: return '&';    // &
        case SDLK_QUOTE: return has_shift ? '"' : '\'';       // '/\" (Shift+='=\")
        case SDLK_LEFTPAREN: return '(';    // (
        case SDLK_RIGHTPAREN: return ')';  // )
        case SDLK_ASTERISK: return '*';    // *
        case SDLK_PLUS: return '+';         // +
        case SDLK_COMMA: return has_shift ? '<' : ',';        // ,< (Shift+,=<)
        case SDLK_MINUS: return '-';        // -
        case SDLK_PERIOD: return has_shift ? '>' : '.';      // .> (Shift+.=>)
        case SDLK_SLASH: return has_shift ? '?' : '/';        // /? (Shift+/=?)
        case SDLK_COLON: return ':';        // : (某些键盘布局有独立键)
        case SDLK_SEMICOLON: return has_shift ? ':' : ';';    // ;/: (Shift+;=:)
        case SDLK_LESS: return '<';         // < (某些键盘布局有独立键)
        case SDLK_EQUALS: return has_shift ? '+' : '=';       // =/+ (Shift+=+)
        case SDLK_GREATER: return '>';      // > (某些键盘布局有独立键)
        case SDLK_QUESTION: return '?';     // ? (某些键盘布局有独立键)
        case SDLK_AT: return '@';           // @
        case SDLK_LEFTBRACKET: return has_shift ? '{' : '[';  // [/{ (Shift+[])
        case SDLK_BACKSLASH: return has_shift ? '|' : '\\';    // \/| (Shift+\)
        case SDLK_RIGHTBRACKET: return has_shift ? '}' : ']'; // [}/{ (Shift+[]])
        case SDLK_CARET: return '^';       // ^
        case SDLK_UNDERSCORE: return '_';  // _
        case SDLK_BACKQUOTE: return has_shift ? '~' : '`';     // `/~ (Shift+`)
        
        // F4 - 切换输入方案
        case SDLK_F4: return 0xffbe;        // XF86Switch_VT_4 / F4
        
        default:
            return 0;
    }
}

// 初始化编辑器系统（直接使用 librime API）
int simple_ime_init(void) {
    // 获取 Rime API
    rime_api = rime_get_api();
    if (!rime_api) {
        fprintf(stderr, "SimpleIME: 获取 Rime API 失败\n");
        return 0;
    }

    // 设置 Rime Traits
    RimeTraits traits = {0};
    RIME_STRUCT_INIT(RimeTraits, traits);
    traits.shared_data_dir = "/home/wulin/sdl_input_method_switch_test/rime_data";
    traits.user_data_dir = "/home/wulin/sdl_input_method_switch_test/rime_user";
    traits.app_name = "simple_ime";
    traits.distribution_name = "SimpleIME";
    traits.distribution_code_name = "simple_ime";
    traits.distribution_version = "1.0.0";
    traits.min_log_level = 0;
    traits.log_dir = "/home/wulin/sdl_input_method_switch_test/rime_logs";
    traits.prebuilt_data_dir = "/home/wulin/sdl_input_method_switch_test/rime_data/build";

    // 初始化 Rime
    rime_api->setup(&traits);
    rime_api->initialize(&traits);

    // 等待部署完成
    printf("SimpleIME: 等待部署...\n");
    rime_api->join_maintenance_thread();

    printf("SimpleIME: 初始化成功\n");
    printf("SimpleIME: 共享数据目录: %s\n", rime_api->get_shared_data_dir());
    printf("SimpleIME: 用户数据目录: %s\n", rime_api->get_user_data_dir());
    printf("SimpleIME: 版本: %s\n", rime_api->get_version());

    return 1;
}

// 关闭编辑器系统
void simple_ime_shutdown(void) {
    if (rime_api) {
        rime_api->finalize();
        rime_api = NULL;
    }
    printf("SimpleIME: 已关闭\n");
}

// 创建编辑器上下文（直接使用 librime API）
SimpleIME* simple_ime_create(TTF_Font *font, SDL_Rect *input_rect,
                              int status_offset_x, int status_offset_y) {
    if (!rime_api) {
        fprintf(stderr, "SimpleIME: Rime API 未初始化\n");
        return NULL;
    }

    SimpleIME *ime = (SimpleIME*)malloc(sizeof(SimpleIME));
    if (!ime) return NULL;

    memset(ime, 0, sizeof(SimpleIME));

    // 创建会话
    ime->session_id = rime_api->create_session();
    if (ime->session_id == 0) {
        fprintf(stderr, "SimpleIME: 创建会话失败\n");
        free(ime);
        return NULL;
    }

    ime->is_active = 0;
    ime->font = font;
    ime->input_rect_ptr = input_rect;
    ime->exclusive_shift = 0;
    ime->hover_candidate_index = -1;

    // 设置状态指示器区域（相对于输入框）
    ime->status_rect = (SDL_Rect){
        input_rect->x + status_offset_x,
        input_rect->y + status_offset_y,
        50, input_rect->h
    };

    // 设置候选词区域（在输入框下方）
    ime->candidate_rect = (SDL_Rect){
        input_rect->x,
        input_rect->y + input_rect->h + 10,
        input_rect->w + 60, 80
    };

    // 设置中文输入模式（选择 luna_pinyin 方案）
    rime_api->select_schema(ime->session_id, "luna_pinyin");
    rime_api->set_option(ime->session_id, "ascii_mode", 0);
    rime_api->set_option(ime->session_id, "simplification", 1);

    return ime;
}

// 销毁编辑器上下文（直接使用 librime API）
void simple_ime_destroy(SimpleIME *ime) {
    if (!ime) return;
    if (ime->session_id && rime_api) {
        rime_api->destroy_session(ime->session_id);
    }
    free(ime);
}

// 激活/关闭输入框（直接使用 librime API）
// 0: 关闭编辑器并清空 composition, 1: 激活编辑器
void simple_ime_set_active(SimpleIME *ime, int active) {
    if (!ime) return;
    ime->is_active = active ? 1 : 0;
    if (active) {
        rime_api->clear_composition(ime->session_id);
    }
}

// 构建 Rime 键序列字符串（参考 VRime）
static void build_rime_key_sequence(int rime_key, int modifiers, char *buffer, size_t size) {
    const char *key_name = NULL;

    // 普通可打印字符（直接使用字符本身）
    // VRime 对于普通可打印字符，即使有 Shift，也直接使用字符本身
    // 因为 Shift 的效果已经体现在字符中（例如 'A' vs 'a', '!' vs '1'）
    if (rime_key >= 32 && rime_key <= 126) {
        // 只考虑 Shift 修饰符，Ctrl/Alt 需要特殊处理
        if (modifiers == 0 || modifiers == 1) {
            // 无修饰符或只有 Shift：直接使用字符
            buffer[0] = (char)rime_key;
            buffer[1] = '\0';
            return;
        }
        // 有 Ctrl/Alt：需要包装
        key_name = (const char[]){(char)rime_key, '\0'};
    } else {
        // 特殊键，使用 RIME_KEY_MAP
        switch (rime_key) {
            case 0x20: key_name = "space"; break;
            case 0xff0d: key_name = "Return"; break;
            case 0xff1b: key_name = "Escape"; break;
            case 0xff09: key_name = "Tab"; break;
            case 0xff08: key_name = "BackSpace"; break;
            case 0xffff: key_name = "Delete"; break;
            case 0xff50: key_name = "Home"; break;
            case 0xff57: key_name = "End"; break;
            case 0xff55: key_name = "Page_Up"; break;
            case 0xff56: key_name = "Page_Down"; break;
            case 0xff52: key_name = "Up"; break;
            case 0xff54: key_name = "Down"; break;
            case 0xff51: key_name = "Left"; break;
            case 0xff53: key_name = "Right"; break;
            case 0xffbe: key_name = "F4"; break;
            default: key_name = NULL; break;
        }
    }

    if (!key_name) {
        buffer[0] = '\0';
        return;
    }

    // 构建修饰符前缀
    char prefix[64] = "";
    if (modifiers & 2) strcat(prefix, "Control+");
    if (modifiers & 4) strcat(prefix, "Alt+");
    if (modifiers & 1) strcat(prefix, "Shift+");

    // 构建完整序列
    if (modifiers == 0) {
        snprintf(buffer, size, "{%s}", key_name);
    } else {
        snprintf(buffer, size, "{%s%s}", prefix, key_name);
    }
}

// 判断是否是重要按键
// 参考 VRime: const otherImportantKeys = ['F4', 'Backspace', 'Enter']
// 这些按键即使是非编辑模式也会传递给 Rime
static int is_important_key(SDL_Keycode key) {
    switch (key) {
        case SDLK_F4:          // F4 - 切换输入方案
        case SDLK_BACKSPACE:   // BackSpace - 删除字符
        case SDLK_RETURN:      // Return - 确认/换行
            return 1;
        default:
            return 0;
    }
}

// 判断是否在 CONTROL 允许列表中
// 参考 VRime: const CONTROL_ALLOWLIST = ['`']
// 除了反引号（`）外，其他 Control+组合键都被视为快捷键，不传递给 Rime
static int is_control_allowed(SDL_Keycode key, int has_ctrl) {
    if (!has_ctrl) {
        return 1;  // 没有 Control，允许
    }
    return (key == SDLK_BACKQUOTE);  // 只有 Control+` 允许
}

// 判断是否是快捷键
// 参考 VRime: const isShortcut = hasControl || hasMeta || hasAlt || (hasShift && !isPrintableKey)
static int is_shortcut(SDL_Keycode key, int has_ctrl, int has_alt, int has_shift) {
    // Control+按键（除允许列表外）是快捷键
    if (has_ctrl && !is_control_allowed(key, has_ctrl)) {
        return 1;
    }
    // Alt+按键是快捷键
    if (has_alt) {
        return 1;
    }
    // Shift+非可打印字符键是快捷键
    if (has_shift && !is_printable(key)) {
        return 1;
    }
    return 0;
}

// 处理按键按下事件
// 参考 VRime 的 KEYDOWN 处理流程
bool simple_ime_onkeydown(SimpleIME *ime, SDL_KeyboardEvent *event) {
    if (!ime || !ime->is_inputable_fn || !ime->is_inputable_fn()) {
        return false;
    }

    SDL_Keycode key = event->keysym.sym;
    int has_shift = (event->keysym.mod & KMOD_SHIFT) ? 1 : 0;
    int has_ctrl = (event->keysym.mod & KMOD_CTRL) ? 1 : 0;
    int has_alt = (event->keysym.mod & KMOD_ALT) ? 1 : 0;
    int is_printable_key = is_printable(key);
    int is_important = is_important_key(key);

    // Shift单独按下标记（用于 KEYUP 切换语言）
    // 参考 VRime: if (key === 'Shift') { exclusiveShift.value = true; return; }
    if (key == SDLK_LSHIFT || key == SDLK_RSHIFT) {
        ime->exclusive_shift = 1;
        return false;  // Shift 单独按下不传递给 Rime
    }

    // 设置 exclusiveShift = false 当其他键被按下时
    // 参考 VRime: 设置 exclusiveShift=false
    ime->exclusive_shift = 0;

    // 判断是否是快捷键
    // 参考 VRime: const isShortcut = hasControl || hasAlt || (hasShift && !isPrintableKey)
    int shortcut = is_shortcut(key, has_ctrl, has_alt, has_shift);

    // 快捷键不传递给 Rime（除非是重要按键）
    // 参考 VRime: 快捷键或非可打印键使用 RIME_KEY_MAP 映射
    // 但重要按键（F4, Backspace, Enter）即使非编辑模式也会传递给 Rime
    if (shortcut && !is_important) {
        // 快捷键，不传递给 Rime
        return false;
    }

    // 非编辑模式激活条件检查
    // 参考 VRime: 非编辑模式需要满足以下条件才激活 Rime：
    // 1. 是可打印键 或 重要按键（F4/Backspace/Enter）
    // 2. 不是快捷键（除非有 Shift）
    // 3. Control+` 在允许列表中
    if (!shortcut && (is_printable_key || is_important)) {
        // 满足激活条件，继续处理
    } else if (shortcut && has_shift && !is_printable_key) {
        // Shift+非可打印字符是快捷键，但如果是重要按键可以处理
        if (is_important) {
            // 继续处理
        } else {
            return false;  // 其他快捷键不处理
        }
    }

    // 转换为Rime键值
    int rime_key = sdl_to_rime_key(key, has_shift);

    // 如果是快捷键或非可打印键，需要检查是否在映射表中
    // 参考 VRime: if (isShortcut || !isPrintableKey) { 使用 RIME_KEY_MAP 映射 }
    // 参考 VRime: if (rimeKey === undefined) { return } 未知按键，直接返回
    if ((shortcut || !is_printable_key) && rime_key == 0) {
        // 未知按键，直接返回
        return false;
    }

    // 构建修饰符掩码
    int modifiers = 0;
    if (has_shift) modifiers |= 1;
    if (has_ctrl) modifiers |= 2;
    if (has_alt) modifiers |= 4;

    // 处理按键（直接使用 RimeApi）
    if (rime_key != 0) {
        if(ime->max_preedit_exceeded){
            printf("[DEBUG] Max preedit length exceeded, simulate_key_sequence ignored \n");
        }
        else{
            {
                // 在当前按键尚未发送时，检查是否有候选词显示
                RimeContext context;
                RIME_STRUCT_INIT(RimeContext, context);
                rime_api->get_context(ime->session_id, &context);
                ime->candinates_shown = context.composition.length > 0 || context.composition.preedit;
                rime_api->free_context(&context);
            }
            char key_sequence[64];
            build_rime_key_sequence(rime_key, modifiers, key_sequence, sizeof(key_sequence));

            // 调用 Rime 的 simulate_key_sequence
            Bool processed = rime_api->simulate_key_sequence(ime->session_id, key_sequence);
            printf("[DEBUG] KEYDOWN Rime simulate_key_sequence: '%s', processed=%d\n", key_sequence, processed);
        }
    }

    // 获取并分析 Rime 结果（直接使用 RimeApi）
    RimeCommit commit;
    RIME_STRUCT_INIT(RimeCommit, commit);
    Bool has_commit = rime_api->get_commit(ime->session_id, &commit);
    printf("[DEBUG] Rime get_commit: '%s', has_commit=%d\n", commit.text ? commit.text : "null", has_commit);
    RimeContext context;
    RIME_STRUCT_INIT(RimeContext, context);
    rime_api->get_context(ime->session_id, &context);

    // 打印调试信息
    printf("[DEBUG] KEYDOWN Rime Context: composition.length=%d, preedit='%s', candidates=%d, preview='%s', highlighted=%d\n",
           context.composition.length,
           context.composition.preedit ? context.composition.preedit : "null",
           context.menu.num_candidates,
           context.commit_text_preview? context.commit_text_preview : "null",
           context.menu.highlighted_candidate_index);

    // 参考 VRime 的状态处理逻辑

    // 检查是否有提交的文本
    if (has_commit && commit.text) {
        if (ime->on_composing_commit) {
            ime->on_composing_commit(commit.text, "normal", event);
        }
        rime_api->free_commit(&commit);
        rime_api->free_context(&context);
        ime->candinates_shown = 0;
        return true;
    }
    // RIME_STATE_COMPOSING = 1: 显示候选词（composition 有内容）
    // 参考 VRime: else if (result.state === 1) { 更新预编辑文本; 显示候选词菜单; }
    else if (context.composition.length > 0) {
        if(context.composition.length >= MAX_PREEDIT_LENGTH){
            ime->max_preedit_exceeded = 1;
        }
        else{
            ime->max_preedit_exceeded = 0;
        }
        rime_api->free_context(&context);
        printf("[DEBUG] IME still composing and waiting for more keys.\n");
        return true; // composing
    }
    // RIME_STATE_IDLE = 0: UNHANDLED - 应用程序 fallback 处理
    // 参考 VRime: Fallback 策略 - 可打印字符直接插入，BackSpace 删除，Return 换行
    else {
        bool handled = ime->candinates_shown;
        // // Fallback 策略 1: 可打印字符直接插入
        // // 参考 VRime: if (result.state === 3 && isPrintable(rimeKey)) { insert(rimeKey); }
        if (rime_key >= 32 && rime_key <= 126) {
            // 可打印字符，插入到文本缓冲区
            if (ime->on_composing_commit) {
                char text[2] = {(char)rime_key, '\0'};
                ime->on_composing_commit(text, "normal", event);
            }
            // printf("[DEBUG] IME 提交伪合成\n");
            // 关闭编辑器
        }
        // else {
        //     if(rime_key == 0xff1b){ // Escape
        //         printf("[DEBUG] 应用程序自身应该处理 Escape\n");
        //     }
        //     // Fallback 策略 2: BackSpace 删除（由应用程序处理）
        //     // 参考 VRime: if (result.state === 3 && rimeKey === '{BackSpace}') { handleBackspace(); }
        //     else if (rime_key == 0xff08) {  // BackSpace
        //         printf("[DEBUG] 应用程序自身应该处理 BackSpace\n");
        //     }
        //     // Fallback 策略 3: Return 换行（由应用程序处理）
        //     // 参考 VRime: if (result.state === 3 && rimeKey === '{Return}') { insert('\n'); }
        //     else if (rime_key == 0xff0d) {  // Return
        //         printf("[DEBUG] 应用程序自身应该处理 Return\n");
        //     }
        //     else{
        //         printf("[DEBUG] 应用程序自身应该处理其他按键\n");
        //     }
        // }
        rime_api->free_context(&context);
        return handled;
    }
    rime_api->free_context(&context);
    return false;
}

// 处理按键释放事件（使用 RimeApi）
// 参考 VRime 的 KEYUP 处理流程
bool simple_ime_onkeyup(SimpleIME *ime, SDL_KeyboardEvent *event) {
    if (!ime || !ime->is_active || !ime->is_inputable_fn || !ime->is_inputable_fn()) {
        return false;
    }

    SDL_Keycode key = event->keysym.sym;
    int has_ctrl = (event->keysym.mod & KMOD_CTRL) ? 1 : 0;
    int has_alt = (event->keysym.mod & KMOD_ALT) ? 1 : 0;

    // Shift 单独释放 → 切换输入语言
    // 参考 VRime: if (key === 'Shift' && exclusiveShift.value) { changeLanguage(); }
    if (key == SDLK_LSHIFT || key == SDLK_RSHIFT) {
        if (ime->exclusive_shift && !has_ctrl && !has_alt) {
            // Shift 单独释放，切换 ascii_mode
            int current_mode = rime_api->get_option(ime->session_id, "ascii_mode");
            int new_mode = current_mode ? 0 : 1;
            rime_api->set_option(ime->session_id, "ascii_mode", new_mode);
            printf("[INFO] Shift切换: %s mode\n", new_mode ? "英文" : "中文");
            ime->exclusive_shift = 0;
            return true; // language switched
        }
        ime->exclusive_shift = 0;
        return true; // Shift released
    }

    // 发送 Release 事件给 Rime（仅在编辑模式下）
    // 参考 VRime: if (editing.value) { input(`{Release+${RIME_KEY_MAP[key] || key}}`); }
    // 注意：这里我们需要检查是否处于 COMPOSING 状态
    RimeContext context;
    RIME_STRUCT_INIT(RimeContext, context);
    rime_api->get_context(ime->session_id, &context);
    ime->candinates_shown = context.composition.length > 0 || context.composition.preedit;

    if (context.composition.length > 0) {
        // 打印调试信息
        printf("[KEYUP DEBUG] Rime Context: composition.length=%d, preedit='%s', candidates=%d, preview='%s', highlighted=%d\n",
            context.composition.length,
            context.composition.preedit ? context.composition.preedit : "null",
            context.menu.num_candidates,
            context.commit_text_preview? context.commit_text_preview : "null",
            context.menu.highlighted_candidate_index);
        // 编辑模式，发送 Release 事件
        // 构建 Release 键序列
        char key_sequence[64];
        build_rime_key_sequence(0, 0, key_sequence, sizeof(key_sequence));  // Release 事件
        rime_api->simulate_key_sequence(ime->session_id, key_sequence);
    }
    else{
        printf("[INFO] No composition, nothing to release.\n");
        return false; // 很大概率是其他组合按键
    }
    rime_api->free_context(&context);
    return true; // key released
}

// 更新编辑器状态（每帧调用）
void simple_ime_update(SimpleIME *ime) {
    // 可用于定时任务，如光标闪烁等
}

// 获取候选窗口信息（直接使用 RimeApi）
static int simple_ime_get_candidate_window(SimpleIME *ime, ImeCandidateWindow *window) {
    if (!ime || !ime->is_active || !window) {
        return 0;
    }

    RimeContext context;
    RIME_STRUCT_INIT(RimeContext, context);
    rime_api->get_context(ime->session_id, &context);

    memset(window, 0, sizeof(ImeCandidateWindow));
    window->num_candidates = context.menu.num_candidates;
    window->selected_index = context.menu.highlighted_candidate_index;

    // 复制preedit文本到独立内存中（避免 context 释放后指针失效）
    static char preedit_storage[MAX_PREEDIT_LENGTH];  // 静态存储preedit文本
    if (context.composition.preedit) {
        strncpy(preedit_storage, context.composition.preedit, MAX_PREEDIT_LENGTH - 1);
        preedit_storage[MAX_PREEDIT_LENGTH - 1] = '\0';
        window->preedit = preedit_storage;
    } else {
        window->preedit = "";
    }

    // 复制候选词文本到独立内存中（避免 context 释放后指针失效）
    int max_cand = (context.menu.num_candidates > 10) ? 10 : context.menu.num_candidates;
    static char cand_text_storage[10][256];  // 静态存储候选词文本
    for (int i = 0; i < max_cand; i++) {
        window->candidates[i].index = i;
        if (context.menu.candidates[i].text) {
            strncpy(cand_text_storage[i], context.menu.candidates[i].text, 255);
            cand_text_storage[i][255] = '\0';  // 确保终止符
            window->candidates[i].text = cand_text_storage[i];
        } else {
            cand_text_storage[i][0] = '\0';
            window->candidates[i].text = cand_text_storage[i];
        }
    }

    rime_api->free_context(&context);
    return 1;
}

// 获取状态信息
static int simple_ime_get_status(SimpleIME *ime, ImeStatus *status) {
    if (!ime || !status) {
        return 0;
    }

    int ascii_mode = rime_api->get_option(ime->session_id, "ascii_mode");
    int simplification = rime_api->get_option(ime->session_id, "simplification");

    status->is_chinese = !ascii_mode;
    status->is_simplified = simplification;

    if (ascii_mode == 1) {
        status->status_text = "EN";
    } else if (simplification == 1) {
        status->status_text = "简";
    } else {
        status->status_text = "繁";
    }

    status->status_rect = ime->status_rect;
    return 1;
}

// 渲染状态指示器
static void simple_ime_render_status(SDL_Renderer *renderer, SimpleIME *ime) {
    if (!ime || !ime->is_active) return;

    ImeStatus status;
    if (!simple_ime_get_status(ime, &status)) {
        return;
    }

    // 获取候选窗口信息
    ImeCandidateWindow cand_window;
    int show_candidates = simple_ime_get_candidate_window(ime, &cand_window) && cand_window.num_candidates > 0;

    // 只有在没有候选词时才显示状态指示器
    if (!show_candidates||1) {
        // 绘制蓝色背景
        SDL_SetRenderDrawColor(renderer, 0, 100, 200, 255);
        SDL_RenderFillRect(renderer, &ime->status_rect);

        // 绘制白色文字
        SDL_Color sdl_color = {255, 255, 255, 255};
        int text_w, text_h;
        TTF_SizeUTF8(ime->font, status.status_text, &text_w, &text_h);
        int text_x = ime->status_rect.x + (ime->status_rect.w - text_w) / 2;
        int text_y = ime->status_rect.y + (ime->status_rect.h - text_h) / 2;

        SDL_Surface *surface = TTF_RenderUTF8_Blended(ime->font, status.status_text, sdl_color);
        if (surface) {
            SDL_Texture *texture = SDL_CreateTextureFromSurface(renderer, surface);
            if (texture) {
                SDL_Rect destRect = {text_x, text_y, surface->w, surface->h};
                SDL_RenderCopy(renderer, texture, NULL, &destRect);
                SDL_DestroyTexture(texture);
            }
            SDL_FreeSurface(surface);
        }
    }
}

// 渲染候选词窗口
// 渲染候选词窗口
static void simple_ime_render_candidates(SDL_Renderer *renderer, SimpleIME *ime) {
    if (!ime || !ime->is_active) return;

    // 静态存储用于 fallback 候选词（当没有候选词时使用 preview 或 preedit）
    static char fallback_candidate_text[256];

    ImeCandidateWindow window;
    if (!simple_ime_get_candidate_window(ime, &window)) {
        return;
    }
    
    // 如果没有候选词但有 preedit，把 preview 或 preedit 作为候选词
    if (window.num_candidates == 0 && (window.preedit && strlen(window.preedit) > 0)) {
        // 获取 Rime context 来获取 preview
        RimeContext context;
        RIME_STRUCT_INIT(RimeContext, context);
        rime_api->get_context(ime->session_id, &context);
        
        if (context.commit_text_preview && strlen(context.commit_text_preview) > 0) {
            // 使用 preview 作为唯一候选词
            window.num_candidates = 1;
            window.selected_index = 0;
            strncpy(fallback_candidate_text, context.commit_text_preview, 255);
            fallback_candidate_text[255] = '\0';
            window.candidates[0].text = fallback_candidate_text;
            window.candidates[0].index = 0;
        } else if (window.preedit && strlen(window.preedit) > 0) {
            // 使用 preedit 作为唯一候选词
            window.num_candidates = 1;
            window.selected_index = 0;
            strncpy(fallback_candidate_text, window.preedit, 255);
            fallback_candidate_text[255] = '\0';
            window.candidates[0].text = fallback_candidate_text;
            window.candidates[0].index = 0;
        }
        
        rime_api->free_context(&context);
    }
    
    // 如果还是没有候选词，不显示
    if (window.num_candidates == 0) {
        return;
    }

    // 计算自适应高度
    int required_height = 16;  // 基础高度（上下边距）
    
    // Preedit 高度
    int preedit_height = 0;
    if (window.preedit && strlen(window.preedit) > 0) {
        int w, h;
        TTF_SizeUTF8(ime->font, window.preedit, &w, &h);
        preedit_height = h + 8;  // 文字高度 + 下边距
        required_height += preedit_height;
    }
    
    // 分隔线高度
    if (window.preedit && strlen(window.preedit) > 0) {
        required_height += 1 + 8;  // 分隔线(1px) + 间距
    }
    
    // 候选词高度（只需要计算一个候选词的高度）
    int max_display = (window.num_candidates > 8) ? 8 : window.num_candidates;
    
    // 初始化候选词位置信息
    ime->num_visible_candidates = max_display;
    for (int i = 0; i < 10; i++) {
        ime->candidate_rects[i] = (SDL_Rect){0, 0, 0, 0};
    }
    
    if (max_display > 0) {
        int cand_h;
        TTF_SizeUTF8(ime->font, "1·测试", NULL, &cand_h);
        required_height += cand_h + 8;  // 候选词高度 + 下边距
    }
    
    // 更新候选框高度（自适应）
    ime->candidate_rect.h = required_height;
    
    // 计算动态宽度
    int required_width = 24;  // 左右边距（12px * 2）
    
    // Preedit 宽度
    int preedit_width = 0;
    if (window.preedit && strlen(window.preedit) > 0) {
        int w, h;
        TTF_SizeUTF8(ime->font, window.preedit, &w, &h);
        preedit_width = w;
    }
    
    // 候选词总宽度
    int candidates_width = 0;
    // printf("[DEBUG] 候选词宽度信息：\n");
    for (int i = 0; i < max_display; i++) {
        char item_text[64];
        snprintf(item_text, sizeof(item_text), "%d·%s", i + 1, window.candidates[i].text);
        
        // 测量单个候选词的实际渲染宽度
        SDL_Surface *test_surface = TTF_RenderUTF8_Blended(ime->font, item_text, (SDL_Color){0, 0, 0, 255});
        if (test_surface) {
            int item_w = test_surface->w;
            candidates_width += item_w + 24; // 24px 为间距
            // printf("  候选词[%d]: 完整文本='%s' -> 实际渲染宽度=%dpx\n", i, item_text, item_w);
            SDL_FreeSurface(test_surface);
        }
    }
    
    // 取 preedit 和候选词的最大宽度
    int max_content_width = (preedit_width > candidates_width) ? preedit_width : candidates_width;
    required_width += max_content_width;
    
    // printf("[DEBUG] 宽度计算：preedit_width=%dpx, candidates_width=%dpx, max_content_width=%dpx, required_before_limit=%dpx\n", 
    //        preedit_width, candidates_width, max_content_width, required_width);
    
    // 最小宽度限制（避免候选框太窄）
    if (required_width < 320) {
        required_width = 320;
    }
    
    // 更新候选框宽度（自适应）
    ime->candidate_rect.w = required_width;
    
    // 商业化配色方案（参考微软输入法）
    // 背景：白色，边框：浅灰色，高亮：浅蓝色
    SDL_Rect cand_rect = ime->candidate_rect;
    
    // 白色背景
    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
    SDL_RenderFillRect(renderer, &cand_rect);
    
    // 浅灰色边框
    SDL_SetRenderDrawColor(renderer, 220, 220, 220, 255);
    SDL_RenderDrawRect(renderer, &cand_rect);

    int y_offset = 8;  // 顶部边距

    // 显示 preedit（独立区域，深灰色文字）
    if (window.preedit && strlen(window.preedit) > 0) {
        SDL_Color preedit_color = {51, 51, 51, 255};  // 深灰色
        SDL_Surface *preedit_surface = TTF_RenderUTF8_Blended(ime->font, window.preedit, preedit_color);
        if (preedit_surface) {
            SDL_Texture *preedit_texture = SDL_CreateTextureFromSurface(renderer, preedit_surface);
            if (preedit_texture) {
                SDL_Rect preedit_destRect = {cand_rect.x + 12, cand_rect.y + y_offset, preedit_surface->w, preedit_surface->h};
                SDL_RenderCopy(renderer, preedit_texture, NULL, &preedit_destRect);
                SDL_DestroyTexture(preedit_texture);
                y_offset += preedit_surface->h + 8;  // 更新 y 偏移
            }
            SDL_FreeSurface(preedit_surface);
        }
    }

    // 分隔线（preedit 和候选词之间）
    if (window.preedit && strlen(window.preedit) > 0) {
        SDL_SetRenderDrawColor(renderer, 235, 235, 235, 255);  // 浅灰色分隔线
        SDL_Rect separator = {cand_rect.x + 8, cand_rect.y + y_offset, cand_rect.w - 16, 1};
        SDL_RenderFillRect(renderer, &separator);
        y_offset += 8;  // 分隔线后增加间距
    }

    // 绘制候选词文字（深灰色，类似微软输入法）
    // 逐个渲染候选词，选中的候选词使用高亮样式
    int cand_y = (window.preedit && strlen(window.preedit) > 0) ? cand_rect.y + y_offset : cand_rect.y + 12;
    int x_offset = 12;  // 左边距
    
    for (int i = 0; i < max_display; i++) {
        char item_text[64];
        snprintf(item_text, sizeof(item_text), "%d·%s", i + 1, window.candidates[i].text);
        
        int item_w, item_h;
        TTF_SizeUTF8(ime->font, item_text, &item_w, &item_h);
        
        // 记录候选词的渲染位置（包括左右各4px的padding）
        ime->candidate_rects[i] = (SDL_Rect){
            cand_rect.x + x_offset - 4,
            cand_y - 2,
            item_w + 8,
            item_h + 4
        };
        
        // 检查是否是选中的候选词
        if (i == window.selected_index) {
            // 高亮样式：浅蓝色背景 + 蓝色文字
            SDL_Color highlight_bg = {230, 240, 255, 255};  // 浅蓝色背景
            SDL_Color highlight_fg = {0, 102, 204, 255};      // 蓝色文字
            
            // 绘制高亮背景（左右各留 4px padding）
            SDL_Rect highlight_rect = {cand_rect.x + x_offset - 4, cand_y - 2, item_w + 8, item_h + 4};
            SDL_SetRenderDrawColor(renderer, highlight_bg.r, highlight_bg.g, highlight_bg.b, highlight_bg.a);
            SDL_RenderFillRect(renderer, &highlight_rect);
            
            // 绘制高亮文字
            SDL_Color cand_color = highlight_fg;
            SDL_Surface *cand_surface = TTF_RenderUTF8_Blended(ime->font, item_text, cand_color);
            if (cand_surface) {
                SDL_Texture *cand_texture = SDL_CreateTextureFromSurface(renderer, cand_surface);
                if (cand_texture) {
                    SDL_Rect destRect = {cand_rect.x + x_offset, cand_y, cand_surface->w, cand_surface->h};
                    SDL_RenderCopy(renderer, cand_texture, NULL, &destRect);
                    SDL_DestroyTexture(cand_texture);
                }
                SDL_FreeSurface(cand_surface);
            }
        } else {
            // 普通样式：深灰色文字
            SDL_Color cand_color = {51, 51, 51, 255};  // 深灰色
            SDL_Surface *cand_surface = TTF_RenderUTF8_Blended(ime->font, item_text, cand_color);
            if (cand_surface) {
                SDL_Texture *cand_texture = SDL_CreateTextureFromSurface(renderer, cand_surface);
                if (cand_texture) {
                    SDL_Rect destRect = {cand_rect.x + x_offset, cand_y, cand_surface->w, cand_surface->h};
                    SDL_RenderCopy(renderer, cand_texture, NULL, &destRect);
                    SDL_DestroyTexture(cand_texture);
                }
                SDL_FreeSurface(cand_surface);
            }
        }
        
        x_offset += item_w + 24;  // 移动到下一个候选词位置（间距 24px）
    }
}

// 渲染编辑器的所有UI（候选词+状态指示器）
void simple_ime_render(SDL_Renderer *renderer, SimpleIME *ime) {
    if (!ime || !ime->is_active) return;

    simple_ime_render_status(renderer, ime);
    simple_ime_render_candidates(renderer, ime);
}

// 处理鼠标按下事件
bool simple_ime_onmousedown(SimpleIME *ime, SDL_MouseButtonEvent *event) {
    if (!ime || !ime->is_active) {
        return false;
    }
    
    // 只处理左键点击
    if (event->button != SDL_BUTTON_LEFT) {
        return false;
    }
    
    // 获取点击位置
    int mouse_x = event->x;
    int mouse_y = event->y;
    
    printf("[DEBUG] MouseDown: (%d, %d)\n", mouse_x, mouse_y);
    
    // 检查是否点击了状态指示器（切换简体/繁体）
    SDL_Rect *status_rect = &ime->status_rect;
    if (mouse_x >= status_rect->x && mouse_x <= status_rect->x + status_rect->w &&
        mouse_y >= status_rect->y && mouse_y <= status_rect->y + status_rect->h) {
        // 获取当前的 ascii_mode 和 simplification 状态
        int ascii_mode = rime_api->get_option(ime->session_id, "ascii_mode");
        
        if (!ascii_mode) {
            // 在中文模式下，切换简体/繁体
            int simplification = rime_api->get_option(ime->session_id, "simplification");
            int new_simplification = simplification ? 0 : 1;
            rime_api->set_option(ime->session_id, "simplification", new_simplification);
            printf("[INFO] 点击状态指示器: %s模式\n", new_simplification ? "简体" : "繁体");
        } else {
            printf("[INFO] 英文模式下无法切换简体/繁体\n");
        }
        return true;
    }
    
    // 检查是否点击了候选词
    for (int i = 0; i < ime->num_visible_candidates; i++) {
        SDL_Rect *cand_rect = &ime->candidate_rects[i];
        if (cand_rect->w > 0 && cand_rect->h > 0) {
            if (mouse_x >= cand_rect->x && mouse_x <= cand_rect->x + cand_rect->w &&
                mouse_y >= cand_rect->y && mouse_y <= cand_rect->y + cand_rect->h) {
                // 点击了第 i 个候选词
                printf("[DEBUG] Clicked candidate %d\n", i);
                
                // 获取当前 context
                RimeContext context;
                RIME_STRUCT_INIT(RimeContext, context);
                rime_api->get_context(ime->session_id, &context);
                
                // 检查是否有候选词
                if (context.menu.num_candidates > 0 && i < context.menu.num_candidates) {
                    // 选择候选词
                    rime_api->select_candidate(ime->session_id, i);
                    
                    // 获取提交的文本
                    RimeCommit commit;
                    RIME_STRUCT_INIT(RimeCommit, commit);
                    Bool has_commit = rime_api->get_commit(ime->session_id, &commit);
                    
                    if (has_commit && commit.text) {
                        printf("[DEBUG] Commit from mouse click: '%s'\n", commit.text);
                        if (ime->on_composing_commit) {
                            ime->on_composing_commit(commit.text, "mouse", NULL);
                        }
                        rime_api->free_commit(&commit);
                    }
                    
                    rime_api->free_context(&context);
                    return true;
                }
                
                rime_api->free_context(&context);
            }
        }
    }
    
    return false;
}

// 处理鼠标移动事件（用于hover效果）
bool simple_ime_onmousemove(SimpleIME *ime, SDL_MouseMotionEvent *event) {
    if (!ime || !ime->is_active) {
        return false;
    }
    
    // 获取鼠标位置
    int mouse_x = event->x;
    int mouse_y = event->y;
    
    // 检查鼠标是否在候选词上
    int old_hover_index = ime->hover_candidate_index;
    ime->hover_candidate_index = -1;
    
    for (int i = 0; i < ime->num_visible_candidates; i++) {
        SDL_Rect *cand_rect = &ime->candidate_rects[i];
        if (cand_rect->w > 0 && cand_rect->h > 0) {
            if (mouse_x >= cand_rect->x && mouse_x <= cand_rect->x + cand_rect->w &&
                mouse_y >= cand_rect->y && mouse_y <= cand_rect->y + cand_rect->h) {
                ime->hover_candidate_index = i;
                break;
            }
        }
    }
    
    // 如果hover状态改变，返回true表示需要重新渲染
    if (old_hover_index != ime->hover_candidate_index) {
        printf("[DEBUG] Hover index changed: %d -> %d\n", old_hover_index, ime->hover_candidate_index);
        return true;
    }
    
    return false;
}

// 处理鼠标释放事件
bool simple_ime_onmouseup(SimpleIME *ime, SDL_MouseButtonEvent *event) {
    if (!ime || !ime->is_active) {
        return false;
    }
    
    // 只处理左键点击
    if (event->button != SDL_BUTTON_LEFT) {
        return false;
    }
    
    printf("[DEBUG] MouseUp: (%d, %d)\n", event->x, event->y);
    
    // 鼠标释放事件暂时不需要特殊处理
    return false;
}
