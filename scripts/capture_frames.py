#!/usr/bin/env python3
"""
连续区域截图脚本
用法：python3 scripts/capture_frames.py
"""
import subprocess, time, os, sys

# ── 截图区域配置 ──────────────────────────────────────
# 用 xdotool getmouselocation 测量得到
REGIONS = {
    # 右侧相机画面（跟踪实验用）
    "camera_right": (994, 118, 921, 567),
    # 左侧相机画面
    "camera_left":  (10,  118, 980, 567),
    # 整个下半区（含3D模型+电机数据）
    "bottom_panel": (10,  700, 1900, 380),
    # 3D模型小窗口（需根据实际调整）
    "model_3d":     (560, 700, 230, 230),
}

# ── 运行参数 ──────────────────────────────────────────
REGION_NAME = "camera_right"   # 选择上面哪个区域
INTERVAL    = 0.5                 # 截图间隔（秒）
COUNT       = 20                 # 截图总张数
DELAY_START = 5                 # 开始前等待几秒（给你时间切到目标窗口）
OUT_DIR     = "docs/毕业论文实验/md/tracking_frames"

# ─────────────────────────────────────────────────────
x, y, w, h = REGIONS[REGION_NAME]
os.makedirs(OUT_DIR, exist_ok=True)

print(f"截图区域: {REGION_NAME}  ({x},{y}) {w}×{h}")
print(f"共截 {COUNT} 张，间隔 {INTERVAL} 秒")
print(f"保存到: {OUT_DIR}/")
print(f"\n{DELAY_START} 秒后开始，请切换到目标窗口...")

for i in range(DELAY_START, 0, -1):
    print(f"  {i}...", end='\r', flush=True)
    time.sleep(1)

print("\n开始截图！")
for i in range(COUNT):
    path = os.path.join(OUT_DIR, f"frame_{i+1:02d}.png")
    result = subprocess.run(
        ['scrot', '-a', f'{x},{y},{w},{h}', path],
        capture_output=True
    )
    if result.returncode == 0:
        print(f"  ✓ {i+1}/{COUNT}  {path}")
    else:
        print(f"  ✗ 截图失败: {result.stderr.decode()}")
        print("  请确认已安装 scrot: sudo apt install scrot")
        sys.exit(1)
    if i < COUNT - 1:
        time.sleep(INTERVAL)

print(f"\n完成！共 {COUNT} 张图片保存在 {OUT_DIR}/")
