#!/bin/bash
cd /home/wulin/sdl_input_method_switch_test

echo "=== 运行 SDL 输入法程序（启用详细日志）==="
echo "日志目录: ./rime_logs"
echo "输入 'zhong' 然后按 Ctrl+C 退出"
echo ""

./sdl_input 2>&1 | tee run_output.log | grep -E "\[DEBUG\]|\[RimeContext\]|\[INFO\]|\[RimeInput\]"

echo ""
echo "=== 检查 Rime 日志 ==="
if [ -d "./rime_logs" ]; then
    echo "日志目录内容:"
    ls -lh ./rime_logs/
    if [ -f "./rime_logs/sdl_input.*" ]; then
        echo ""
        echo "最新的日志文件内容:"
        tail -50 ./rime_logs/sdl_input.* 2>/dev/null
    fi
fi
