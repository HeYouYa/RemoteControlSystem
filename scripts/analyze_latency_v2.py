#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
电机响应时延分析

数据来源:
  - motor_start_latency.csv  (原始74个时延样本)
输出: docs/毕业论文实验/md/fig_latency_analysis.png
"""

import pandas as pd
import numpy as np
import matplotlib.pyplot as plt
import matplotlib.font_manager as fm
import matplotlib

FONT_PATH = "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc"


def zh(size: int) -> fm.FontProperties:
    return fm.FontProperties(fname=FONT_PATH, size=size)


matplotlib.rcParams["font.family"] = ["WenQuanYi Micro Hei", "SimHei", "DejaVu Sans"]
matplotlib.rcParams["axes.unicode_minus"] = False

DATA_DIR = "/home/vip/Qt_project/RemoteControlSystem_V2/build/debug/bin/log"
OUT_DIR = "/home/vip/Qt_project/RemoteControlSystem_V2/docs/毕业论文实验/md"
OUT_PATH = f"{OUT_DIR}/fig_latency_analysis.png"

FS = 12
FS_CAP = 14

# ===== 从 motor_start_latency.csv 读取全部74个原始时延样本 =====
df_lat = pd.read_csv(f"{DATA_DIR}/motor_start_latency.csv")
latencies_arr = df_lat["latency_ms"].values  # 原始74个，不去极值

mean_val = np.mean(latencies_arr)
std_val = np.std(latencies_arr)

print(f"样本数: {len(latencies_arr)} 个")
print(f"平均值: {mean_val:.2f} ms")
print(f"标准差: {std_val:.2f} ms")
print(f"最小值: {np.min(latencies_arr):.0f} ms")
print(f"最大值: {np.max(latencies_arr):.0f} ms")

# ===== 绘图 =====
fig, axes = plt.subplots(1, 2, figsize=(14, 5))

# ---- (a) 时延分布直方图 ----
axes[0].hist(latencies_arr, bins=12, edgecolor="black", alpha=0.7, color="#3498db")
axes[0].axvline(
    mean_val, color="#e74c3c", linestyle="--", linewidth=2.0,
    label=f"平均值 = {mean_val:.1f} ms",
)
axes[0].set_xlabel("时延 (ms)", fontproperties=zh(FS), fontsize=FS)
axes[0].set_ylabel("频次", fontproperties=zh(FS), fontsize=FS)
axes[0].set_ylim(0, 12.5)
axes[0].legend(prop=zh(FS), loc="upper right")
axes[0].grid(True, alpha=0.3)
for lab in axes[0].get_xticklabels():
    lab.set_fontproperties(zh(FS))
for lab in axes[0].get_yticklabels():
    lab.set_fontproperties(zh(FS))

# (a) 标题置于子图下方
axes[0].text(
    0.5, -0.16,
    "(a) 电机响应时延分布直方图",
    transform=axes[0].transAxes,
    ha="center", va="top",
    fontproperties=zh(FS_CAP), fontsize=FS_CAP,
    fontweight="bold", clip_on=False,
)

# ---- (b) 时延时序图（74个点全部展示）----
axes[1].plot(
    range(1, len(latencies_arr) + 1),
    latencies_arr,
    "o-", markersize=8, linewidth=2.0, color="#3498db",
)
axes[1].axhline(
    mean_val, color="#e74c3c", linestyle="--", linewidth=2.0,
    label=f"平均值 = {mean_val:.1f} ms",
)
axes[1].set_xlabel("第 N 次指令", fontproperties=zh(FS), fontsize=FS)
axes[1].set_ylabel("时延 (ms)", fontproperties=zh(FS), fontsize=FS)
axes[1].set_ylim(200, 400)
axes[1].legend(prop=zh(FS), loc="upper right")
axes[1].grid(True, alpha=0.3)
for lab in axes[1].get_xticklabels():
    lab.set_fontproperties(zh(FS))
for lab in axes[1].get_yticklabels():
    lab.set_fontproperties(zh(FS))

# (b) 标题置于子图下方
axes[1].text(
    0.5, -0.16,
    "(b) 电机响应时延时序图",
    transform=axes[1].transAxes,
    ha="center", va="top",
    fontproperties=zh(FS_CAP), fontsize=FS_CAP,
    fontweight="bold", clip_on=False,
)

fig.subplots_adjust(left=0.08, right=0.97, top=0.92, bottom=0.18)
fig.savefig(OUT_PATH, dpi=300, bbox_inches="tight", pad_inches=0.28)
print(f"\n图片已保存: {OUT_PATH}")

pdf_path = f"{OUT_DIR}/fig_latency_analysis.pdf"
fig.savefig(pdf_path, format="pdf", bbox_inches="tight")
print(f"PDF 已保存: {pdf_path}")
