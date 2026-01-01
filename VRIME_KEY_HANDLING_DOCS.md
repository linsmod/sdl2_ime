# VRime 按键处理技术文档

## 一、核心概念

### 1.1 状态定义
- **editing**: 是否正在输入拼音/选择候选词（Rime composition 激活状态）
- **showMenu**: 是否显示候选词菜单
- **exclusiveShift**: Shift 键是否被单独按下（用于切换输入语言）
- **isEnglish**: 是否处于英文输入模式（ascii_mode）
- **dragged**: 候选词菜单是否被用户拖拽过
- **currentT9Sequence**: 当前 T9 数字序列（用于 T9 输入法）
- **pinyinCandidates**: T9 输入法的拼音候选列表

### 1.2 修饰键检测
```javascript
const hasControl = e.getModifierState('Control')
const hasMeta = e.getModifierState('Meta')      // Windows 键 / Command 键
const hasAlt = e.getModifierState('Alt')
const hasShift = e.getModifierState('Shift')
```

## 二、按键分类

### 2.1 可打印字符
```javascript
function isPrintable(key: string) {
  return /^[a-z0-9!"#$%&'()*+,./:;<=>?@[\] ^_`{|}~\\-]$/i.test(key)
}
```
**包括**：字母 a-z、数字 0-9、空格、以及常见标点符号

### 2.2 快捷键
```javascript
const isShortcut = hasControl || hasMeta || hasAlt || (hasShift && !isPrintableKey)
```
**定义**：
- Ctrl+任意键
- Meta/Win/Command+任意键
- Alt+任意键
- Shift+非可打印字符键（如 Shift+Arrow）

### 2.3 重要按键
```javascript
const otherImportantKeys = ['F4', 'Backspace', 'Enter']
```
这些按键即使是非编辑模式也会传递给 Rime。

### 2.4 CONTROL 允许列表
```javascript
const CONTROL_ALLOWLIST = ['`']
```
除了反引号（`）外，其他 Control+组合键都被视为快捷键，不传递给 Rime。

## 三、Rime 键映射表 (RIME_KEY_MAP)

### 3.1 特殊功能键
| Event Key | Rime Key | 说明 |
|-----------|-----------|------|
| Escape | Escape | 退出当前输入 |
| F4 | F4 | 切换输入方案 |
| Backspace | BackSpace | 删除字符 |
| Delete | Delete | 向前删除 |
| Tab | Tab | 下一个候选词 |
| Enter | Return | 确认/换行 |
| Home | Home | 光标到行首 |
| End | End | 光标到行尾 |
| PageUp | Page_Up | 上翻页 |
| PageDown | Page_Down | 下翻页 |
| ArrowUp | Up | 上一个候选词 |
| ArrowDown | Down | 下一个候选词 |
| ArrowLeft | Left | 光标左移 |
| ArrowRight | Right | 光标右移 |
| ' ' | space | 空格/选择第一个候选词 |

### 3.2 标点符号映射
| Event Key | Rime Key | Event Key | Rime Key |
|-----------|-----------|-----------|-----------|
| ~ | asciitilde | ` | quoteleft |
| ! | exclam | @ | at |
| # | numbersign | $ | dollar |
| % | percent | ^ | asciicircum |
| & | ampersand | * | asterisk |
| ( | parenleft | ) | parenright |
| - | minus | _ | underscore |
| + | plus | = | equal |
| { | braceleft | } | braceright |
| [ | bracketleft | ] | bracketright |
| : | colon | ; | semicolon |
| " | quotedbl | ' | apostrophe |
| \| | bar | \ | backslash |
| < | less | , | comma |
| > | greater | . | period |
| ? | question | / | slash |

### 3.3 特殊键处理
| 条件 | 处理方式 |
|------|---------|
| isAlt && code === 'AltRight' | 映射为 'Alt_R' |
| code.startsWith('Numpad') | 映射为 `{KP_${code.substring(6)}}` |

## 四、按键处理流程

### 4.1 KEYDOWN 处理流程

```
┌─────────────────────────────┐
│   接收到 KEYDOWN 事件    │
└──────────┬────────────────┘
           │
           ▼
┌─────────────────────────────┐
│   debugMode 或 loading ?  │──── 是 ──→ 直接返回
└──────────┬────────────────┘
           │ 否
           ▼
┌─────────────────────────────┐
│   Android Chromium 特殊处理 │
│   key === 'Unidentified' ?   │
└──────────┬────────────────┘
           │
     ┌─────┴─────┐
     │ 是        │ 否
     ▼           ▼
┌─────────┐  ┌──────────────────────┐
│ 记录状态 │  │ key === 'Shift' ?    │
│ 并返回   │  └──────┬───────────────┘
└─────────┘         │ 是
           ┌────────┴────────┐
           ▼                 │
┌─────────────────────┐     │
│ 设置 exclusiveShift │◀────┘
│ = true, 直接返回    │
└─────────────────────┘
           │ 否
           ▼
┌─────────────────────────────┐
│   设置 exclusiveShift=false │
└──────────┬────────────────┘
           │
           ▼
┌─────────────────────────────┐
│   检测修饰键状态          │
│   isPrintableKey ?         │
│   hasControl/Alt/Meta?    │
│   hasShift?               │
└──────────┬────────────────┘
           │
           ▼
┌─────────────────────────────┐
│   计算是否为快捷键        │
│   isShortcut = ...         │
└──────────┬────────────────┘
           │
           ▼
    ┌──────────────┐
    │ editing ?   │
    └──────┬─────┘
           │
     ┌─────┴─────┐
     │ 否        │ 是
     ▼           ▼
┌─────────┐  ┌──────────────────┐
│ 非编辑  │  │ 编辑模式        │
│ 模式    │  │ 跳过焦点检查    │
│ 检查条件│  │ 继续构建键序列  │
└────┬────┘  └────────┬─────────┘
     │                  │
     ▼                  │
┌─────────────────┐     │
│ showKeyboard ?  │ 否  │
│ textarea有焦点?│ ────┼─→ 直接返回
│ 是可打印/重要键?│     │
│ 非快捷键?       │     │
└────────┬────────┘     │
         │ 是            │
         ▼               │
┌─────────────────┐     │
│ 虚拟键盘拖拽检测│     │
│ 更新候选菜单位置│     │
└────────┬────────┘     │
         │               │
         └───────┬───────┘
                 │
                 ▼
        ┌─────────────────┐
        │ 构建 Rime 键序列 │
        │ 映射修饰键      │
        └────────┬────────┘
                 │
                 ▼
        ┌─────────────────┐
        │ editing=true   │
        │ 阻止默认行为  │
        │ 调用 input()  │
        └────────┬────────┘
                 │
                 ▼
        ┌─────────────────┐
        │ 调用 process() │
        │ 传递给 Rime   │
        └─────────────────┘
```

### 4.2 非编辑模式激活条件
```javascript
if (!editing.value) {
  // 必须同时满足以下条件：
  // 1. showKeyboard=true 或者 textarea 有焦点
  // 2. 是可打印键 或 重要按键（F4/Backspace/Enter）
  // 3. 不是快捷键（除非有 Shift）
  // 4. Control+` 在允许列表中
}
```

### 4.3 构建键序列规则

#### 规则 1: 快捷键或非可打印键
```javascript
if (isShortcut || !isPrintableKey) {
  // 使用 RIME_KEY_MAP 映射
  rimeKey = /^[0-9a-z]$/i.test(key) ? key : RIME_KEY_MAP[key]
  
  if (rimeKey === undefined) {
    return  // 未知按键，直接返回
  }
  
  // 特殊处理 AltRight
  if (isAlt && code === 'AltRight') {
    rimeKey = 'Alt_R'
  }
  
  // 构建修饰键前缀
  const modifiers: string[] = []
  if (hasControl) modifiers.push('Control')
  if (hasMeta) modifiers.push('Meta')
  if (hasAlt && !isAlt) modifiers.push('Alt')
  if (hasShift) modifiers.push('Shift')
  
  // 生成完整序列: {Control+C}, {Shift+Left}, {space}
  modifiers.push(rimeKey)
  rimeKey = `{${modifiers.join('+')}}`
}
```

#### 规则 2: 数字小键盘
```javascript
else if (code.startsWith('Numpad')) {
  rimeKey = `{KP_${code.substring(6)}}`
}
```

#### 规则 3: 普通可打印键
```javascript
else {
  // 直接使用字符本身
  rimeKey = key  // 'a', 'b', '1', ' ' 等
}
```

### 4.4 候选词菜单位置更新
```javascript
if (!dragged.value) {
  const box = textarea.getBoundingClientRect()
  const caret = getCaretCoordinates(textarea, textarea.selectionStart)
  x.value = box.x + caret.left
  y.value = isMobile.value ? 8 : box.y + caret.top + caret.height - textarea.scrollTop
}
```
- 如果用户没有拖拽菜单，每次按键后更新菜单位置到光标处
- 如果用户已拖拽菜单，保持用户设置的位置

### 4.5 KEYUP 处理流程

```javascript
function onKeyup(e: KeyboardEvent) {
  const { key } = e
  
  // Shift 单独释放 → 切换输入语言
  if (key === 'Shift' && exclusiveShift.value) {
    changeLanguage()  // 切换 ascii_mode
  }
  exclusiveShift.value = false
  
  // 发送 Release 事件给 Rime（仅在编辑模式下）
  if (editing.value) {
    input(`{Release+${RIME_KEY_MAP[key] || key}}`)
  }
}
```

## 五、Rime 结果处理

### 5.1 状态定义

| 状态值 | 状态名 | 说明 |
|--------|--------|------|
| 0 | COMMITTED | 文本已提交，完成输入 |
| 1 | ACCEPTED | Rime 接受输入，显示候选词（composing） |
| 2 | REJECTED | Rime 拒绝输入（如切换方案） |
| 3 | UNHANDLED | Rime 未处理的按键 |

### 5.2 处理逻辑

#### 状态 0: COMMITTED
```javascript
if (result.state === 0) {
  editing.value = false
  showMenu.value = false
  dragged.value = false
  pinyinCandidates.value = []
  currentT9Sequence.value = ''
  insert(result.committed)  // 将提交的文本插入到文本框
}
```

#### 状态 1: ACCEPTED (COMPOSING)
```javascript
else if (result.state === 1) {
  // 更新预编辑文本
  preEditHead.value = result.head
  preEditBody.value = result.body
  preEditTail.value = result.tail
  highlighted.value = result.highlighted
  
  // 显示候选词菜单
  showMenu.value = true
  menuOptions.value = result.candidates.map((candidate, i) => {
    let label = `${result.selectLabels?.[i] || i + 1} ${candidate.text}`
    if (candidate.comment && (hideComment.value === false || 
        (hideComment.value === 'emoji' && !isEmoji(candidate.text)))) {
      label += ' ' + candidate.comment
    }
    return { label, key: i }
  })
  
  // 更新翻页按钮状态
  prevDisabled.value = result.page === 0
  nextDisabled.value = result.isLastPage
  
  // 首次显示菜单时，计算宽度是否溢出
  if (!showMenu.value) {
    showMenu.value = true
    xOverflow.value = false
  }
  nextTick(() => {
    const panelWidth = document.querySelector('.n-popover')!.getBoundingClientRect().width
    if (panelWidth > textarea.getBoundingClientRect().width) {
      xOverflow.value = true
    }
  })
  
  // 如果有已提交的部分（如分词输入）
  if (result.committed) {
    insert(result.committed)
  }

  // 更新 T9 拼音候选（仅 T9 输入法）
  const isT9IME = ime.value === 'yuyan_t9_pinyin' || ime.value === 'xiaobai_simp'
  if (isT9IME && result.body) {
    const numericSeq = result.body.match(/[2-9]+/g)?.join('') || ''
    if (numericSeq && isValidT9Sequence(numericSeq)) {
      currentT9Sequence.value = numericSeq
      const t9Seq = T9PinYinUtils.NumKey2T9Key(numericSeq)
      pinyinCandidates.value = T9PinYinUtils.t9KeyToPinyin(t9Seq)
    } else {
      pinyinCandidates.value = []
      currentT9Sequence.value = ''
    }
  } else {
    pinyinCandidates.value = []
    currentT9Sequence.value = ''
  }
}
```

#### 状态 2/3: REJECTED/UNHANDLED
```javascript
else {
  editing.value = false
  showMenu.value = false
  pinyinCandidates.value = []
  currentT9Sequence.value = ''
  
  // 状态 2: REJECTED - 切换方案
  if (result.state === 2 && result.updatedSchema) {
    await selectIME(result.updatedSchema.split('/')[0])
  }
  
  // 状态 3: UNHANDLED - 应用程序 fallback 处理
  if (result.state === 3 && isPrintable(rimeKey)) {
    // 可打印字符：直接插入
    insert(rimeKey)
  }
  
  if (result.state === 3 && rimeKey === '{BackSpace}') {
    // BackSpace：调用删除函数
    handleBackspace()
  }
  
  if (result.state === 3 && rimeKey === '{Return}') {
    // Return：插入换行
    insert('\n')
  }
}
```

## 六、应用程序 Fallback 处理

### 6.1 Fallback 触发条件
当 Rime 返回 `state === 3` (UNHANDLED) 时，应用程序需要接管按键处理。

### 6.2 Fallback 处理策略

#### 策略 1: 可打印字符直接插入
```javascript
if (result.state === 3 && isPrintable(rimeKey)) {
  insert(rimeKey)  // 直接将字符插入文本框
}
```

#### 策略 2: BackSpace 删除
```javascript
if (result.state === 3 && rimeKey === '{BackSpace}') {
  handleBackspace()
}

function handleBackspace() {
  const textarea = getTextarea()
  const { selectionStart, selectionEnd } = textarea
  
  let newSelectionStart, newSelectionEnd
  if (selectionStart !== selectionEnd) {
    // 删除选中文本
    text.value = text.value.slice(0, selectionStart) + text.value.slice(selectionEnd)
    newSelectionStart = selectionStart
    newSelectionEnd = selectionStart
  } else {
    // 删除光标前一个字符
    text.value = text.value.slice(0, selectionStart - 1) + text.value.slice(selectionEnd)
    newSelectionStart = selectionStart - 1
    newSelectionEnd = selectionStart - 1
  }
  
  // 自动复制功能
  if (autoCopy.value) {
    navigator.clipboard.writeText(text.value)
    copiedText.value = text.value
  }
  
  nextTick(() => {
    textarea.selectionStart = newSelectionStart
    textarea.selectionEnd = newSelectionEnd
  })
}
```

#### 策略 3: Return 换行
```javascript
if (result.state === 3 && rimeKey === '{Return}') {
  insert('\n')
}
```

### 6.3 insert() 函数实现
```javascript
function insert(toInsert: string) {
  const textarea = getTextarea()
  const { selectionStart, selectionEnd } = textarea
  
  // 在光标位置插入文本
  text.value = text.value.slice(0, selectionStart) + toInsert + text.value.slice(selectionEnd)
  
  // 自动复制功能
  if (autoCopy.value) {
    navigator.clipboard.writeText(text.value)
    copiedText.value = text.value
  }
  
  nextTick(() => {
    textarea.selectionEnd = selectionStart + toInsert.length
    textarea.selectionStart = selectionStart + toInsert.length
  })
}
```

## 七、虚拟键盘处理

### 7.1 虚拟键盘按键流程

虚拟键盘的按键通过 `MainView.vue` 的 `triggerPanelKeyDown` 函数转发到 `MyPanel`：

```javascript
function triggerPanelKeyDown(button: string | KeyboardEvent) {
  if (button instanceof KeyboardEvent) {
    // 直接传递真实的键盘事件
    panel.value?.onKeydown(button)
    return
  }
  
  // 虚拟键盘按钮映射
  if (button === '{bksp}') {
    panel.value?.onKeydown(
      new KeyboardEvent('keydown', { key: 'Backspace', keyCode: 8 })
    )
    return
  }
  
  if (button === '{space}') {
    panel.value?.onKeydown(
      new KeyboardEvent('keydown', { key: ' ', code: 'Space', keyCode: 32 })
    )
    return
  }
  
  // ... 其他按键映射
}
```

### 7.2 T9 键盘特殊处理

T9 键盘在数字键处理时有特殊逻辑：

```javascript
function onKeyPress(button: string) {
  const num = parseInt(button, 10)
  const isValidNum = !isNaN(num)

  if (isValidNum) {
    if (ime.value === 'xiaobai_simp') {
      // 发送为小键盘按键
      emit('onKeyPress', new KeyboardEvent('keydown', {
        key: `${num}`,
        keyCode: NUMPAD0_KEYCODE + num,
        code: `Numpad${num}`
      }))
    } else {
      // 发送为普通数字键
      emit('onKeyPress', new KeyboardEvent('keydown', {
        key: `${num}`,
        keyCode: NUM_0_KEYCODE + num,
        code: `Digit${num}`
      }))
    }
    return
  }
  
  // Fallback 到默认处理
  emit('onKeyPress', button)
}
```

### 7.3 虚拟键盘快捷键

#### BackSpace
```javascript
if (button === '{bksp}') {
  panel.value?.onKeydown(
    new KeyboardEvent('keydown', { key: 'Backspace', keyCode: 8 })
  )
}
```

#### Escape
```javascript
if (button === '{esc}') {
  panel.value?.onKeydown(new KeyboardEvent('keydown', { key: 'Escape', keyCode: 27 }))
}
```

#### Enter
```javascript
if (button === '{enter}') {
  panel.value?.onKeydown(
    new KeyboardEvent('keydown', { key: 'Enter', code: 'Enter', keyCode: 13 })
  )
}
```

#### Shift
```javascript
if (button === '{shift}' || button === '{lock}') {
  panel.value?.onKeydown(
    new KeyboardEvent('keydown', { key: 'Shift', code: 'Shift', keyCode: 16 })
  )
}
```

#### 语言切换
```javascript
if (button === '{lang}') changeLanguage()
```

#### 分词
```javascript
if (button === '{segment}') {
  // 发送 Shift+Left 进行分词
  panel.value?.onKeydown(
    new KeyboardEvent('keydown', {
      key: 'Left',
      code: 'ArrowLeft',
      keyCode: 37,
      shiftKey: true
    })
  )
}
```

### 7.4 非编辑模式下的虚拟键盘行为

```javascript
if (button === '，' || button === '。') {
  // 非编辑模式下直接添加字符
  if (!panel.value?.editing) {
    const mapping = {
      '。': { key: '.', code: 'Period', keyCode: 190 },
      '，': { key: ',', code: 'Comma', keyCode: 188 }
    }
    panel.value?.onKeydown(new KeyboardEvent('keydown', mapping[button]))
    return
  }
}
```

### 7.5 T9 拼音候选点击

```javascript
function onPinyinClick(pinyin: string) {
  // 清除当前输入
  emit('onKeyPress', '{esc}')

  // 逐字母发送拼音
  setTimeout(() => {
    for (const letter of pinyin) {
      emit('onKeyPress', new KeyboardEvent('keydown', {
        key: letter,
        code: `Key${letter.toUpperCase()}`,
        keyCode: letter.charCodeAt(0)
      }))
    }
  }, 50) // 延迟确保 Escape 先处理
}
```

## 八、关键设计要点

### 8.1 编辑模式切换
- **进入编辑模式**：第一次成功输入拼音后，`editing` 设为 `true`
- **退出编辑模式**：收到 COMMITTED 或 REJECTED/UNHANDLED 状态

### 8.2 修饰键处理
- **Shift 单击**：切换中英文输入模式（调用 `changeLanguage()`）
- **Ctrl/Alt/Meta**：作为快捷键，不传递给 Rime（除非特殊情况）
- **Control+`**：在允许列表中，可以传递给 Rime

### 8.3 空格键处理
- 空格键被标记为**可打印字符** (`isPrintable(' ')` = true)
- 因此它**不是快捷键**
- 直接传递 `' '` 字符给 Rime
- Rime 根据当前状态决定：
  - 如果有候选词：选择第一个候选词
  - 如果无候选词：插入空格

### 8.4 非编辑模式激活条件
```javascript
if (!editing.value) {
  // 必须满足以下条件才激活 Rime：
  // 1. showKeyboard=true 或者 textarea 有焦点
  // 2. 是可打印键 或 重要按键（F4/Backspace/Enter）
  // 3. 不是快捷键（除非有 Shift）
  // 4. Control+` 在允许列表中
}
```

### 8.5 Android Chromium 特殊处理
```javascript
if (key === 'Unidentified') {
  if (code !== 'Backspace') {
    androidChromium = true
    acStart = textarea.selectionStart
    acEnd = textarea.selectionEnd
    return
  } else {
    // 硬件键盘在 Android 中，Backspace 需要特殊处理
    key = code
  }
}
```

通过 watch 监听文本变化，检测软键盘输入并回退：
```javascript
watch(text, (acNewText, acText) => {
  if (!androidChromium) return
  androidChromium = false
  if (acText.length + 1 === acNewText.length &&
    acText.substring(0, acStart) === acNewText.substring(0, acStart) &&
    acText.substring(acEnd) === acNewText.substring(acEnd + 1)) {
    const textarea = getTextarea()
    text.value = acText
    nextTick(() => {
      editing.value = true
      textarea.selectionEnd = acStart
      input(acNewText[acStart])
    })
  }
})
```

### 8.6 自动复制功能
当 `autoCopy.value` 为 true 时，每次文本更新都会自动复制到剪贴板。

### 8.7 候选词菜单拖拽
- 用户可以拖拽候选词菜单到任意位置
- 拖拽后菜单位置固定，不再跟随光标
- 按 Escape 或重新输入可重置位置

## 九、与 C 代码对比检查清单

- [x] 可打印字符判断逻辑是否一致
- [x] RIME_KEY_MAP 是否完整
- [x] 快捷键判断逻辑是否一致
- [x] 编辑模式切换是否正确
- [x] Shift 单击切换语言是否实现
- [x] 空格键是否作为可打印字符处理
- [x] Rime 结果状态处理是否完整
- [x] KEYUP 的 Release 事件是否发送
- [x] Fallback 处理逻辑是否完整
- [x] 虚拟键盘按键映射是否正确
- [x] T9 输入法特殊处理
- [x] Android Chromium 兼容性处理
- [x] 候选词菜单拖拽功能
- [x] 自动复制功能
