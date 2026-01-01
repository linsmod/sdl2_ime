


# PARKIME

基于 SDL 和 Rime 引擎开发的应用程序集成输入法演示程序，展示如何在应用程序中直接集成输入法支持语言输入，而不依赖系统输入法框架。

![Preview](preview.png)

## 项目简介

本项目是一个**演示程序**，展示如何在应用程序（如游戏、编辑器等）中直接集成输入法引擎来支持中文输入。程序不依赖系统输入法框架（如 IBus、Fcitx），而是通过集成 Rime 输入法引擎，在应用程序内部处理拼音转换和候选词生成。

## 核心特性

- **应用程序集成**：展示如何在应用程序中集成输入法引擎
- **不依赖系统输入法**：无需 IBus、Fcitx 等系统输入法框架
- **完整输入流程**：演示拼音输入、候选词选择、文本提交的完整流程
- **灵活的显示模式**：支持简化显示和完整显示（带预览）两种模式
- **UTF-8 支持**：完整支持中文 UTF-8 编码处理
- **独立会话管理**：应用程序内部管理输入法会话，不与系统共享状态

## 架构设计

### 应用程序集成架构

```
┌─────────────────────────────────────────────┐
│          应用程序层（演示：SDL 文本输入）     │
│  - 图形渲染（输入框、候选词窗口）            │
│  - 事件处理（键盘输入、文本提交）            │
│  - 文本绘制（使用 SDL_ttf）                 │
│  - 输入法会话管理                            │
└──────────────────┬──────────────────────────┘
                   │
┌──────────────────▼──────────────────────────┐
│         输入法引擎层 (Rime Input Lib)       │
│  - Rime 引擎封装 (rime_input_lib.c/h)       │
│  - 会话管理、按键处理、候选词获取            │
│  - 状态管理（composing/committed/idle）     │
└──────────────────┬──────────────────────────┘
                   │
┌──────────────────▼──────────────────────────┐
│           Rime 核心引擎                      │
│  - 拼音转换、词库匹配                        │
│  - 候选词生成、排序                          │
└─────────────────────────────────────────────┘
```

### 集成模式

**传统模式**：
```
应用程序 → 系统输入法框架（IBus/Fcitx）→ 输入法引擎
```

**本演示的集成模式**：
```
应用程序 → 内置输入法引擎（Rime）
```

优势：
- 不依赖系统输入法，兼容性更好
- 应用程序可完全控制输入法行为
- 适用于游戏、专用编辑器等场景

### 核心模块

#### 1. 主程序 (selfinput_main.c)
**职责**：用户界面和事件处理

**核心结构**：
- `InputMethodEditor`：输入框状态管理
  - `text`：已提交的文本
  - `preedit`：正在输入的拼音编码
  - `preedit_preview`：候选词预览（第一个候选词）
  - `composition_active`：是否处于输入状态
  - `show_candidates`：是否显示候选词窗口

**核心流程**：
```
SDL 事件循环
    ↓
handle_key_event()
    ↓
sdl_to_rime_key() - 转换按键码
    ↓
rime_input_process_key() - Rime 处理按键
    ↓
update_from_rime_result() - 更新状态
    ↓
render_text_input_box() - 渲染输入框
render_candidates() - 渲染候选词窗口
```

#### 2. Rime 封装层 (rime_input_lib.c/h)
**职责**：封装 Rime 引擎接口

**核心函数**：
- `rime_input_init()`：初始化 Rime 引擎
- `rime_input_create_session()`：创建输入会话
- `rime_input_process_key()`：处理按键事件
- `rime_input_get_context()`：获取输入上下文
- `rime_input_select_candidate()`：选择候选词

**状态管理**：
```c
typedef enum {
    RIME_STATE_IDLE = 0,        // 空闲
    RIME_STATE_COMPOSING,       // 正在输入拼音
    RIME_STATE_COMMITTED        // 已提交（生成文本）
} RimeInputState;
```

## 实现机制

### 1. 按键处理流程

```
用户按键 (SDL)
    ↓
sdl_to_rime_key() - SDL 键码转 Rime 键码
    ↓
rime_input_process_key()
    ↓
Rime::simulate_key_sequence()
    ↓
Rime 处理（拼音匹配、候选词生成）
    ↓
返回结果状态：
  - RIME_STATE_COMPOSING：继续输入
  - RIME_STATE_COMMITTED：提交文本
    ↓
update_from_rime_result() - 更新 UI 状态
```

### 2. 文本管理策略

输入内容分为两部分管理：

| 状态 | 管理者 | 内容 | 说明 |
|------|--------|------|------|
| 正在输入 | Rime | Rime composition | 拼音输入、候选词选择 |
| 已提交 | 我们 | box->text | 最终的中文文本 |

**流程示例**：
```
用户输入 'ni shuo'
    ↓
composition_active=true，Rime 管理
    ↓
用户按空格选择 '你說'
    ↓
Rime 返回 committed_text='你說'
    ↓
committed_text 追加到 box->text
    ↓
composition_active=false
    ↓
用户按 Backspace → 从 box->text 删除字符
```

### 3. UTF-8 字符删除

UTF-8 编码规则：
- 首字节：`0xxxxxxx`（ASCII）或 `110xxxxx`（2字节）或 `1110xxxx`（3字节）或 `11110xxx`（4字节）
- 跟随字节：`10xxxxxx`

删除逻辑：
```c
// 向前查找首字节
while (len > 0) {
    unsigned char c = box->text[len - 1];
    // 检查是否是首字节（不是跟随字节 10xxxxxx）
    if ((c & 0xC0) != 0x80) {
        break;  // 找到首字节
    }
    len--;
}
if (len > 0) {
    len--;  // 跳过首字节
}
box->text[len] = '\0';
```

### 4. 输入框渲染

#### 简化显示模式（当前默认）
```
┌────────────────────────────────┐
│ 啊你到底 lan                   │
│        └──蓝色拼音            │
└────────────────────────────────┘
```
显示内容：
- 已提交文本（黑色）
- 正在编辑的编码（蓝色拼音）

#### 完整显示模式（带预览）
```
┌────────────────────────────────┐
│ 啊你到底 lan 蓝                │
│        └─蓝──┘ ← 绿色下划线    │
└────────────────────────────────┘
```
显示内容：
- 已提交文本（黑色）
- 正在编辑的编码（蓝色拼音）
- 预览文本（绿色下划线）：第一个候选词

**切换显示模式**：

编辑 `selfinput_main.c` 第 509 行左右的代码块，取消注释即可启用预览文本：
```c
// 预览文本（下划线样式）
if (box->composition_active && strlen(box->preedit_preview) > 0) {
    SDL_Color preview_color = {0, 150, 0, 255};
    SDL_Surface* surface = TTF_RenderUTF8_Blended(box->font, box->preedit_preview, preview_color);
    if (surface) {
        SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer, surface);
        if (texture) {
            SDL_Rect underline = {x, y + FONT_SIZE, surface->w, 2};
            SDL_SetRenderDrawColor(renderer, 0, 150, 0, 255);
            SDL_RenderFillRect(renderer, &underline);
            SDL_Rect destRect = {x, y, surface->w, surface->h};
            SDL_RenderCopy(renderer, texture, NULL, &destRect);
            SDL_DestroyTexture(texture);
            x += surface->w;
        }
        SDL_FreeSurface(surface);
    }
}
```

### 5. 候选词窗口

```
┌────────────────────────────────────────────────────────┐
│ [蓝]1. 蓝 [灰]lan | [黑]2. 篮 [灰]lan | [黑]3. 烂 ... │
│  └─高亮─┘      └─注释─┘                              │
└────────────────────────────────────────────────────────┘
```

每个候选词包含：
- 数字标签：1-9 的序号
- 候选词文本：高亮显示当前选中的候选词（蓝色）
- 拼音注释：显示每个候选词的拼音（灰色）

## 编译与运行

### 前置要求

- GCC 编译器
- SDL2 开发库
- SDL2_ttf 开发库
- X11 开发库

### 编译

```bash
make
```

编译会使用预编译的静态 Rime 库（位于 `build/rime_static/`）。

### 运行

```bash
./sdl_input
```

## 使用说明

### 基本操作

| 按键 | 功能 |
|------|------|
| 字母键 | 输入拼音 |
| 空格键 | 选择第一个候选词并提交 |
| 数字键 1-9 | 快速选择对应的候选词 |
| 回车键 | 提交当前输入的原始拼音 |
| Backspace | 删除字符 |
| ESC | 取消当前输入 |
| 上下键 | 在候选词之间切换选择 |
| 左右键 | 移动光标位置（在拼音中） |

### 输入流程示例

**示例 1：输入"你好"**
```
1. 输入 'n' → 显示候选词：[1. 你] [2. 那] [3. 呢] ...
2. 输入 'i' → 显示候选词：[1. 你] [2. 擬] [3. 尼] ...
3. 按空格 → 提交"你"
4. 输入 'hao' → 显示候选词：[1. 好] [2. 号] [3. 毫] ...
5. 按空格 → 提交"好"
6. 输入框显示："你好"
```

**示例 2：使用数字键选择**
```
1. 输入 'zhongguo' → 显示候选词：[1. 中国] [2. 种果] [3. 钟国] ...
2. 按数字键 '1' → 快速提交"中国"
```

**示例 3：使用上下键选择**
```
1. 输入 'shi' → 显示候选词：[1. 是] [2. 时] [3. 事] ...
2. 按下键 → 高亮第二个候选词"时"
3. 按空格 → 提交"时"
```

## 调试模式

程序输出详细的调试日志，包括：
- 按键事件信息
- Rime 引擎状态
- 候选词列表
- 文本提交信息

运行后会显示：
```
[RimeInput] Created session: xxx
[DEBUG] KEYDOWN: keycode=...
[DEBUG] rime_key=...
Composition: 'ni' -> '你'
Candidates: 9
  [0] * 你
  [1]   那
  ...
```

## 项目结构

```
sdl_input_method_switch_test/
├── selfinput_main.c          # 演示程序（SDL 文本输入示例）
├── rime_input_lib.c          # Rime 引擎封装（可复用）
├── simple_ime.h          # Rime 引擎接口定义（可复用）
├── Makefile                  # 编译脚本
├── build_rime_static.sh      # Rime 静态库构建脚本
├── rime_data/                # Rime 共享数据（词库、配置）
├── rime_user/                # Rime 用户数据
├── rime_logs/                # Rime 日志
├── build/                    # 构建输出目录
│   └── rime_static/          # 预编译的 Rime 静态库
└── preview.png               # 预览截图
```

**可复用组件**：
- `rime_input_lib.c/h`：可直接集成到其他应用程序中

## 适用场景

本项目演示的集成模式特别适用于：

- **游戏**：独立管理输入法状态，避免与系统输入法冲突
- **专用编辑器**：需要完全控制输入行为的场景
- **嵌入式系统**：没有完整系统输入法环境的设备
- **跨平台应用**：统一输入法接口，简化多平台适配
- **离线应用**：无需网络连接即可使用输入法

## 集成到其他应用程序

### 基本步骤

1. **复制 Rime 封装库**：
   ```bash
   cp rime_input_lib.c simple_ime.h your_project/
   ```

2. **初始化输入法引擎**：
   ```c
   rime_input_init(rime_data_dir, rime_user_dir);
   ```

3. **创建输入会话**：
   ```c
   uint64_t session_id = rime_input_create_session();
   ```

4. **处理按键事件**：
   ```c
   rime_input_process_key(session_id, rime_key, modifiers);
   RimeInputResult* result = rime_input_get_context(session_id);
   ```

5. **渲染候选词**：根据 `result` 中的信息绘制候选词窗口

6. **销毁会话**：
   ```c
   rime_input_destroy_session(session_id);
   ```

## 技术栈

- **语言**：C11
- **图形库**：SDL2（演示程序使用）
- **字体渲染**：SDL2_ttf（演示程序使用）
- **输入法引擎**：Rime (librime)
- **词库**：luna_pinyin（朙月拼音）

**注意**：集成到其他应用程序时，只需使用 `rime_input_lib.c/h`，可以使用任何图形库（如 OpenGL、Vulkan、Qt、GTK 等）进行渲染。

## 许可证

本项目仅供学习和研究使用。
