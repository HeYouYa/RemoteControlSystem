#!/usr/bin/env bash
set -euo pipefail

APP_BIN="$(dirname "$0")/../build/release/bin/RemoteControlSystem_V2"

echo "[TEST] 启动应用 (后台) ..."
"$APP_BIN" >/dev/null 2>&1 &
APP_PID=$!
sleep 2

echo "[TEST] 模拟配置保存：请在应用内或UI触发一次保存 -> 等待5秒..."
sleep 5

echo "[TEST] 读取 StateStore 快照（通过 SystemStateViewModel 需在UI查看）。本脚本仅做流程引导。"
echo "[HINT] 查看日志与进程状态: ps -p $APP_PID; kill $APP_PID"

kill $APP_PID || true
wait $APP_PID 2>/dev/null || true
echo "[TEST] 结束"


