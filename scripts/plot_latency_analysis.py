#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
电机控制时延分析图（中文版）

对应 docs/毕业论文实验/md/latency_analysis_report.md 中的数据。
(a) 电机响应时延直方分布
(b) 时延组成分解

输出：docs/毕业论文实验/md/fig_latency_analysis.png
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

OUT_DIR = Path(__file__).resolve().parent.parent / "docs/毕业论文实验/md"
OUT_PATH = OUT_DIR / "fig_latency_analysis.png"


def main():
    # ---- (a) 时延分布直方图 ----
    # 原始数据区间（来自报告表 2.2）
    bins_edges = [200, 250, 300, 350, 400]
    counts = [16, 28, 29, 1]  # 200-250, 250-300, 300-350, 350-400
    labels_bins = ["200-250", "250-300", "300-350", "350-400"]
    total_samples = sum(counts)  # 74

    mean_ms = 289.4

    # ---- (b) 时延组成 ----
    components = ["通信传输", "上位机处理", "下位机处理", "电机机械响应"]
    ms_vals = [87, 29, 58, 115]
    # 对应报告中的占比（用于条形图高度，验证用）
    ratios = [0.30, 0.10, 0.20, 0.40]
    colors_b = ["#e74c3c", "#3498db", "#f39c12", "#27ae60"]

    fig, (ax1, ax2) = plt.subplots(
        2, 1, figsize=(11, 9), gridspec_kw={"height_ratios": [1, 1]}
    )

    # ========== (a) ==========
    bin_centers = [(bins_edges[i] + bins_edges[i + 1]) / 2 for i in range(len(bins_edges) - 1)]
    bar_width = 40
    ax1.bar(
        bin_centers,
        counts,
        width=bar_width,
        color="#3498db",
        edgecolor="black",
        linewidth=0.7,
        alpha=0.88,
    )

    ax1.axvline(
        x=mean_ms,
        color="#e74c3c",
        linestyle="--",
        linewidth=2.0,
        label=f"平均值 = {mean_ms:.1f} ms",
    )
    ax1.set_xlabel("时延 (ms)", fontproperties=zh(FS), fontsize=FS)
    ax1.set_ylabel("样本数", fontproperties=zh(FS), fontsize=FS)
    ax1.set_xticks(bins_edges)
    ax1.set_xticklabels([f"{b}" for b in bins_edges], fontproperties=zh(FS))
    ax1.set_ylim(0, max(counts) * 1.30)
    ax1.legend(loc="upper left", prop=zh(FS), framealpha=0.90)
    ax1.grid(True, axis="y", linestyle="--", alpha=0.35)
    for lab in ax1.get_yticklabels():
        lab.set_fontproperties(zh(FS))

    n_total = sum(counts)
    for xc, c in zip(bin_centers, counts):
        ax1.text(
            xc,
            c + 0.5,
            f"{c}\n({c / n_total * 100:.0f}%)",
            ha="center",
            va="bottom",
            fontproperties=zh(FS),
        )

    ax1.text(
        0.5,
        -0.14,
        "(a) 电机响应时延分布直方图",
        transform=ax1.transAxes,
        ha="center",
        va="top",
        fontproperties=zh(FS_CAP),
        fontsize=FS_CAP,
        fontweight="bold",
        clip_on=False,
    )

    # ========== (b) ==========
    y_pos = np.arange(len(components))[::-1]  # 从上到下排：通信在最上

    # 绝对值条
    bars = ax2.barh(
        y_pos,
        ms_vals,
        height=0.55,
        color=colors_b,
        edgecolor="black",
        linewidth=0.7,
        alpha=0.9,
    )
    ax2.set_yticks(y_pos)
    ax2.set_yticklabels(components, fontproperties=zh(FS))
    ax2.set_xlabel("时延 (ms)", fontproperties=zh(FS), fontsize=FS)
    ax2.set_xlim(0, 130)
    ax2.grid(True, axis="x", linestyle="--", alpha=0.35)
    for lab in ax2.get_xticklabels():
        lab.set_fontproperties(zh(FS))

    for bar, m, r in zip(bars, ms_vals, ratios):
        ax2.text(
            m + 2,
            bar.get_y() + bar.get_height() / 2,
            f"{m} ms  ({r * 100:.0f}%)",
            va="center",
            ha="left",
            fontproperties=zh(FS),
        )

    total_h = sum(ms_vals)
    ax2.text(
        0.98,
        0.06,
        f"总时延 ≈ {total_h} ms",
        transform=ax2.transAxes,
        ha="right",
        va="bottom",
        fontproperties=zh(FS),
        fontweight="bold",
        bbox=dict(boxstyle="round,pad=0.4", facecolor="#fff9c4", edgecolor="#f39c12", alpha=0.95),
    )

    ax2.text(
        0.5,
        -0.18,
        "(b) 时延组成分解",
        transform=ax2.transAxes,
        ha="center",
        va="top",
        fontproperties=zh(FS_CAP),
        fontsize=FS_CAP,
        fontweight="bold",
        clip_on=False,
    )

    fig.subplots_adjust(left=0.15, right=0.95, top=0.96, bottom=0.10, hspace=0.40)
    fig.savefig(OUT_PATH, dpi=300, bbox_inches="tight", pad_inches=0.28)
    print(f"已保存: {OUT_PATH}")


if __name__ == "__main__":
    main()
