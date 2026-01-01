#ifndef SIMPLE_IME_NEW_H
#define SIMPLE_IME_NEW_H

#include <SDL2/SDL.h>
#include <SDL2/SDL_stdinc.h>
#include <SDL2/SDL_ttf.h>
#include <stdint.h>
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif

// 输入法事件处理结果
typedef enum {
    IME_RESULT_UNHANDLED = 0,      // 未处理，应用应该继续处理
    IME_RESULT_HANDLED = 1,        // 已处理，应用不应再处理
    IME_RESULT_COMMITTED = 2,      // 提交了文本，应用需要调用 simple_ime_get_commit() 获取
    IME_RESULT_LANGUAGE_CHANGED = 3 // 语言模式已切换
} ImeEventResult;

// 候选词信息
typedef struct {
    int index;              // 候选词索引 (0-based)
    char *text;       // 候选词文本
} ImeCandidate;


// 输入法候选窗口信息
typedef struct {
    int num_candidates;     // 候选词数量
    ImeCandidate candidates[10];  // 最多显示10个
    int selected_index;     // 当前选中的索引 (-1表示未选中)
    const char *preedit;    // 当前输入的拼音/编辑串
} ImeCandidateWindow;

// 输入法状态信息
typedef struct {
    int is_chinese;         // 是否中文模式
    int is_simplified;      // 是否简体模式
    const char *status_text; // 状态文本 ("中"/"简"/"繁"/"EN")
    SDL_Rect status_rect;   // 状态指示器位置
} ImeStatus;

// 简化的输入法上下文结构
typedef struct {
    uint64_t session_id;     // Rime会话ID
    bool is_active;
    bool max_preedit_exceeded; // 是否超过最大预编辑长度限制
    TTF_Font *font;         // 字体指针（由应用提供）
    
    // 应用提供的输入框信息
    SDL_Rect *input_rect_ptr;   // 输入框区域指针
    
    // 输入法管理的区域（相对于输入框）
    SDL_Rect status_rect;    // 状态指示器区域
    SDL_Rect candidate_rect;  // 候选词区域
    
    // 内部状态
    int exclusive_shift;     // Shift是否单独按下（用于切换语言）
    bool candinates_shown;
    
    // 候选词位置信息（用于鼠标点击检测）
    SDL_Rect candidate_rects[10];  // 最多10个候选词的位置
    int num_visible_candidates;     // 可见的候选词数量
    int hover_candidate_index;      // 当前hover的候选词索引 (-1表示没有)
    
    // 回调函数指针（由应用程序提供）
    void (*on_composing_commit)(const char *text,const char* type, void *userdata);  // 文本提交时的回调
    bool (*is_inputable_fn)(void);    // 获取输入框焦点状态的回调
} SimpleIME;

// 初始化输入法系统（程序启动时调用一次）
int simple_ime_init(void);

// 关闭输入法系统（程序退出时调用一次）
void simple_ime_shutdown(void);

typedef void (*ImeCommitCallback)(const char *text);

// 创建输入法上下文
// font: 字体指针（由应用管理，输入法不负责释放）
// input_rect: 输入框区域指针（由应用提供）
// on_commit: 文本提交回调函数，当输入法提交文本时调用
// status_offset_x, status_offset_y: 状态指示器相对于输入框的偏移
SimpleIME* simple_ime_create(TTF_Font *font, SDL_Rect *input_rect,
                              int status_offset_x, int status_offset_y);

// 销毁输入法上下文
void simple_ime_destroy(SimpleIME *ime);

// 激活/关闭输入框
void simple_ime_set_active(SimpleIME *ime, int active);

// 处理按键按下事件
bool simple_ime_onkeydown(SimpleIME *ime, SDL_KeyboardEvent *event);

// 处理按键释放事件
bool simple_ime_onkeyup(SimpleIME *ime, SDL_KeyboardEvent *event);

// 处理鼠标按下事件
bool simple_ime_onmousedown(SimpleIME *ime, SDL_MouseButtonEvent *event);

// 处理鼠标移动事件
bool simple_ime_onmousemove(SimpleIME *ime, SDL_MouseMotionEvent *event);

// 处理鼠标释放事件
bool simple_ime_onmouseup(SimpleIME *ime, SDL_MouseButtonEvent *event);

// 更新输入法状态（每帧调用，用于定时任务等）
void simple_ime_update(SimpleIME *ime);

// 渲染输入法的所有UI（候选词+状态指示器）
void simple_ime_render(SDL_Renderer *renderer, SimpleIME *ime);

#ifdef __cplusplus
}
#endif

#endif // SIMPLE_IME_NEW_H
