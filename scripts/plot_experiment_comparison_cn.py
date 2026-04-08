#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
ROI 与降采样方案对比图（中文版）

输出：experiment/camera_tracking/data/experiment_comparison_cn.png

数据与《实验分析报告》表 3.2、3.3 一致。
"""

from pathlib import Path
import numpy as np
import matplotlib.pyplot as plt
import matplotlib.font_manager as fm
import matplotlib as mpl

FS = 12
FS_CAP = 14

FONT_PATH = "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc"


def zh(size: int) -> fm.FontProperties:
    return fm.FontProperties(fname=FONT_PATH, size=size)


mpl.rcParams["axes.unicode_minus"] = False

DATA_DIR = Path(__file__).resolve().parent.parent / "experiment/camera_tracking/data"
OUT_PATH = DATA_DIR / "experiment_comparison_cn.png"


def main():
    # ---- (a) 帧处理时间 ----
    labels_time = [
        "A组: 全图原始\n(1920×1080)",
        "B组: ROI+降采样\n(~256×256)",
    ]
    mean_ms = [92.40, 18.16]
    std_ms = [16.06, 4.12]  # 与报告一致；图上可显示一位小数
    speedup = mean_ms[0] / mean_ms[1]

    # ---- (b) 跟踪误差（Yaw / Pitch 分组柱）----
    yaw_a, yaw_b = 6.24, 4.12
    pitch_a, pitch_b = 0.43, 0.38
    total_a = 6.27
    total_b = 4.30

    fig, (ax1, ax2) = plt.subplots(
        2, 1, figsize=(11, 9), gridspec_kw={"height_ratios": [1, 1]}
    )

    x1 = np.arange(2)
    colors_bar = ["#e74c3c", "#27ae60"]
    bars1 = ax1.bar(
        x1,
        mean_ms,
        yerr=std_ms,
        capsize=6,
        width=0.55,
        color=colors_bar,
        edgecolor="black",
        linewidth=0.8,
        alpha=0.9,
    )
    ax1.set_xticks(x1)
    ax1.set_xticklabels(labels_time, fontproperties=zh(FS))
    ax1.set_ylabel("处理时间 (ms)", fontproperties=zh(FS), fontsize=FS)
    ax1.set_ylim(0, 150)
    ax1.grid(True, axis="y", linestyle="--", alpha=0.35)
    for lab in ax1.get_yticklabels():
        lab.set_fontproperties(zh(FS))

    for i, (b, m, s) in enumerate(zip(bars1, mean_ms, std_ms)):
        ax1.text(
            b.get_x() + b.get_width() / 2,
            m + s + 4,
            f"{m:.1f} ± {s:.1f}",
            ha="center",
            va="bottom",
            fontproperties=zh(FS),
        )

    y_bracket = max(mean_ms[0] + std_ms[0], mean_ms[1] + std_ms[1]) + 22
    ax1.plot([0, 0, 1, 1], [y_bracket - 3, y_bracket, y_bracket, y_bracket - 3], "b-", lw=1.2)
    ax1.text(
        0.5,
        y_bracket + 2,
        f"速度提升 {speedup:.1f} 倍",
        ha="center",
        va="bottom",
        fontproperties=zh(FS),
        fontweight="bold",
        bbox=dict(boxstyle="round,pad=0.35", facecolor="#fff9c4", edgecolor="#f39c12", alpha=0.95),
    )

    ax1.text(
        0.5,
        -0.14,
        "(a) 帧处理时间对比",
        transform=ax1.transAxes,
        ha="center",
        va="top",
        fontproperties=zh(FS_CAP),
        fontsize=FS_CAP,
        fontweight="bold",
        clip_on=False,
    )

    # ---- (b) ----
    x = np.arange(2)
    w = 0.36
    bars_yaw_a = ax2.bar(x[0] - w / 2, yaw_a, w, label="Yaw平均误差", color="#3498db", edgecolor="black", linewidth=0.6)
    bars_yaw_b = ax2.bar(x[1] - w / 2, yaw_b, w, color="#3498db", edgecolor="black", linewidth=0.6)
    bars_pi_a = ax2.bar(x[0] + w / 2, pitch_a, w, label="Pitch平均误差", color="#9b59b6", edgecolor="black", linewidth=0.6)
    bars_pi_b = ax2.bar(x[1] + w / 2, pitch_b, w, color="#9b59b6", edgecolor="black", linewidth=0.6)

    ax2.set_xticks(x)
    ax2.set_xticklabels(
        ["A组: 全图原始", "B组: ROI+降采样"],
        fontproperties=zh(FS),
    )
    ax2.set_ylabel("误差 (度)", fontproperties=zh(FS), fontsize=FS)
    ax2.set_ylim(0, 9)
    ax2.legend(loc="upper right", prop=zh(FS), framealpha=0.92)
    ax2.grid(True, axis="y", linestyle="--", alpha=0.35)
    for lab in ax2.get_yticklabels():
        lab.set_fontproperties(zh(FS))

    ax2.text(
        x[0],
        yaw_a + pitch_a + 0.35,
        f"总平均误差: {total_a:.2f}°",
        ha="center",
        va="bottom",
        fontproperties=zh(FS),
    )
    ax2.text(
        x[1],
        max(yaw_b, pitch_b) + 0.35,
        f"总平均误差: {total_b:.2f}°",
        ha="center",
        va="bottom",
        fontproperties=zh(FS),
    )

    ax2.text(
        0.5,
        -0.18,
        "(b) 跟踪误差对比",
        transform=ax2.transAxes,
        ha="center",
        va="top",
        fontproperties=zh(FS_CAP),
        fontsize=FS_CAP,
        fontweight="bold",
        clip_on=False,
    )

    fig.subplots_adjust(left=0.12, right=0.96, top=0.96, bottom=0.10, hspace=0.40)
    fig.savefig(OUT_PATH, dpi=300, bbox_inches="tight", pad_inches=0.28)
    print(f"已保存: {OUT_PATH}")


if __name__ == "__main__":
    main()
