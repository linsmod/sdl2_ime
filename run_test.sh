#!/bin/bash
cd /home/wulin/sdl_input_method_switch_test

echo "=== 运行 SDL 输入法程序（测试模式）==="
echo "输入 'zhong' 然后按 Ctrl+C 退出"
echo ""

timeout 10 ./sdl_input 2>&1 | grep -E "\[DEBUG\]|\[RimeContext\]|\[INFO\]|composition|candidates|schema|ascii_mode" | head -50
