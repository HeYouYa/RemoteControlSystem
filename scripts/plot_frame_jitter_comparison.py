#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
图6.5（帧间抖动专项）：直接展示每帧的帧间Δ值对比

(a) 原始坐标帧间Δ时序 vs 滤波后坐标帧间Δ时序
(b) 两者的均值对比柱状图

数据来源：轨迹跟踪.csv，t≈47~51s（目标快速移动段）

论文排版：副标题置于子图下方；NotoSansCJK-Regular；所有文字统一 12pt。
"""

from pathlib import Path
import numpy as np
import pandas as pd
import matplotlib.pyplot as plt
import matplotlib.font_manager as fm
import matplotlib as mpl
import os
from scipy.interpolate import make_interp_spline

FS = 12  # 统一字号（pt）

# ===== 中文字体（NotoSansCJK-Regular）=====
def _find_font() -> str:
    priority = "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc"
    if os.path.isfile(priority):
        return priority
    for fp in [
        "/usr/share/fonts/opentype/noto/NotoSansCJK-Bold.ttc",
        "/usr/share/fonts/opentype/noto/NotoSansCJK-Medium.ttc",
    ]:
        if os.path.isfile(fp):
            return fp
    roots = [
        Path("/usr/share/fonts"),
        Path.home() / ".local/share/fonts",
        Path.home() / ".fonts",
    ]
    for root in roots:
        if not root.is_dir():
            continue
        for p in root.rglob("*.ttc"):
            if "NotoSansCJK" in p.name or "Noto Sans CJK" in p.name:
                return str(p)
    raise FileNotFoundError("未找到 NotoSansCJK 字体文件")


FONT_PATH = _find_font()


def zh(size: int) -> fm.FontProperties:
    return fm.FontProperties(fname=FONT_PATH, size=size)


mpl.rcParams["axes.unicode_minus"] = False

# ===== 路径 =====
DATA_DIR = Path(__file__).resolve().parent.parent / "experiment/camera_tracking/data"
TRACK_CSV = DATA_DIR / "轨迹跟踪.csv"
OUT_PATH = DATA_DIR / "图6.5_帧间抖动专项对比.png"


def main():
    df = pd.read_csv(TRACK_CSV)
    df["time_s"] = df["timestamp_ms"] / 1000.0

    raw_x = df["target_center_x"].values
    raw_y = df["target_center_y"].values
    sm_x = df["target_smoothed_x"].values
    sm_y = df["target_smoothed_y"].values
    t = df["time_s"].values

    t_min, t_max = 47.0, 51.0
    mask = (t >= t_min) & (t <= t_max)
    t_seg = t[mask]
    raw_x_s = raw_x[mask]
    raw_y_s = raw_y[mask]
    sm_x_s = sm_x[mask]
    sm_y_s = sm_y[mask]

    dx_raw = np.abs(np.diff(raw_x_s))
    dy_raw = np.abs(np.diff(raw_y_s))
    dx_sm = np.abs(np.diff(sm_x_s))
    dy_sm = np.abs(np.diff(sm_y_s))

    delta_raw = dx_raw + dy_raw
    delta_sm = dx_sm + dy_sm
    t_diff = t_seg[1:]

    mean_raw = delta_raw.mean()
    mean_sm = delta_sm.mean()
    max_raw = delta_raw.max()
    max_sm = delta_sm.max()
    reduction = (1 - mean_sm / mean_raw) * 100

    print("=== 帧间抖动统计 ===")
    print(f"字体文件: {FONT_PATH}")
    print(f"时段: {t_min}~{t_max}s ({len(t_diff)}帧)")
    print(f"原始坐标帧间抖动: 均值 {mean_raw:.2f} px, 最大 {max_raw:.2f} px")
    print(f"滤波后帧间抖动:   均值 {mean_sm:.2f} px, 最大 {max_sm:.2f} px")
    print(f"均值削减: {reduction:.0f}%")

    n_s = max(len(t_diff) * 4, 200)
    t_plot = np.linspace(t_diff[0], t_diff[-1], n_s)
    k = min(3, len(t_diff) - 1)
    delta_raw_plot = make_interp_spline(t_diff, delta_raw, k=k)(t_plot)
    delta_sm_plot = make_interp_spline(t_diff, delta_sm, k=k)(t_plot)

    fig, (ax1, ax2) = plt.subplots(
        2, 1, figsize=(13, 9), gridspec_kw={"height_ratios": [2, 1]}
    )

    # ── (a) 帧间抖动时序曲线 ──────────────────────────────────
    ax1.plot(
        t_plot, delta_raw_plot,
        color="#888888", linewidth=2.0, alpha=0.90,
        linestyle="--", dashes=(5, 2),
        label=f"原始坐标（均值 {mean_raw:.2f} px）", zorder=2,
    )
    ax1.plot(
        t_plot, delta_sm_plot,
        color="#1a56db", linewidth=2.4, alpha=0.95,
        label=f"滤波后坐标 α=0.60（均值 {mean_sm:.2f} px）", zorder=3,
    )

    ax1.axhline(
        y=mean_raw, color="#888888", linestyle=":", linewidth=1.5, alpha=0.7, zorder=1
    )
    ax1.axhline(
        y=mean_sm,  color="#1a56db", linestyle=":", linewidth=1.5, alpha=0.7, zorder=1
    )

    ax1.set_ylabel("帧间跳动量（px）", fontproperties=zh(FS), fontsize=FS)
    ax1.set_xlabel("时间（s）", fontproperties=zh(FS), fontsize=FS, labelpad=10)
    ax1.grid(True, linestyle="--", alpha=0.30)
    ax1.set_xlim(t_min, t_max)
    ax1.set_ylim(bottom=0)

    for lab in ax1.get_xticklabels() + ax1.get_yticklabels():
        lab.set_fontproperties(zh(FS))

    leg = ax1.legend(loc="upper right", prop=zh(FS), framealpha=0.92)
    for txt in leg.get_texts():
        txt.set_fontproperties(zh(FS))

    ax1.text(
        0.02, 0.97,
        f"均值削减：{mean_raw:.2f} px → {mean_sm:.2f} px（↓{reduction:.0f}%）",
        transform=ax1.transAxes, fontproperties=zh(FS),
        va="top", ha="left",
        bbox=dict(
            boxstyle="round,pad=0.45",
            facecolor="white", edgecolor="#888888", alpha=0.92,
        ),
    )

    # ── (b) 均值柱状对比 ──────────────────────────────────────
    bars = ax2.bar(
        [0, 1.5], [mean_raw, mean_sm], width=0.6,
        color=["#888888", "#1a56db"],
        alpha=0.85, edgecolor="black", linewidth=1.0,
    )

    ax2.set_xticks([0, 1.5])
    ax2.set_xticklabels(["原始坐标", "滤波后坐标"], fontproperties=zh(FS))
    ax2.set_ylabel("帧间抖动均值（px）", fontproperties=zh(FS), fontsize=FS)
    ax2.set_ylim(0, mean_raw * 1.35)
    ax2.grid(True, axis="y", linestyle="--", alpha=0.30)

    for lab in ax2.get_xticklabels() + ax2.get_yticklabels():
        lab.set_fontproperties(zh(FS))

    for bar, val in zip(bars, [mean_raw, mean_sm]):
        ax2.text(
            bar.get_x() + bar.get_width() / 2, bar.get_height() + 0.05,
            f"{val:.2f} px",
            ha="center", va="bottom",
            fontproperties=zh(FS),
        )

    mid = (bars[0].get_x() + bars[1].get_x() + bars[1].get_width()) / 2
    ax2.text(
        mid, (mean_raw + mean_sm) / 2 + 0.15,
        f"↓{reduction:.0f}%",
        ha="center", va="bottom",
        fontproperties=zh(FS),
        color="darkred", fontweight="bold",
    )

    # 副标题绑在各自子图坐标系上，避免 fig.text 与真实子图位置错位
    # clip_on=False 允许文字画在轴外；负 y 在 X 轴标签下方
    ax1.text(
        0.5,
        -0.18,
        "(a) 帧间抖动量时序对比",
        transform=ax1.transAxes,
        ha="center",
        va="top",
        fontproperties=zh(FS + 2),
        fontsize=FS + 2,
        fontweight="bold",
        clip_on=False,
    )
    ax2.text(
        0.5,
        -0.12,
        "(b) 帧间抖动均值对比",
        transform=ax2.transAxes,
        ha="center",
        va="top",
        fontproperties=zh(FS + 2),
        fontsize=FS + 2,
        fontweight="bold",
        clip_on=False,
    )

    fig.subplots_adjust(
        left=0.09, right=0.98, top=0.96, bottom=0.10, hspace=0.48
    )

    fig.savefig(OUT_PATH, dpi=300, bbox_inches="tight", pad_inches=0.28)
    print(f"\n图片已保存: {OUT_PATH}")


if __name__ == "__main__":
    main()
