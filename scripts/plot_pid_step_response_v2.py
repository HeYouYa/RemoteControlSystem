#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
图6.6：云台阶跃响应误差收敛曲线

对应论文6.3.3节：
  展示目标从画面中心快速移至偏离约31度后，
  混合控制策略驱动误差快速收敛的过程。

数据来源：静态跟踪.csv（hybrid_control_enabled=1）

滤波前速度的获取方式（EMA逆运算）：
  speed_pan     = 经过 EMA 低通平滑(α=0.30) + 输出死区后的最终速度命令
  speed_pan_rec = 从 speed_pan 出发，用 EMA 逆运算反推"若无滤波的等效原始速度"

  EMA 公式：     smoothed[k] = α * raw[k] + (1-α) * smoothed[k-1]
  逆运算公式：   raw[k] = (smoothed[k] - (1-α) * smoothed[k-1]) / α

这样灰色曲线代表"若不施加速度平滑滤波，PID输出直接驱动云台的速度特性"，
彩色曲线代表"实际经过α=0.30低通平滑后的输出速度"。

参考：SoftwareAITracker.cpp 第1316行、1318-1321行
"""

import numpy as np
import pandas as pd
import matplotlib.pyplot as plt
import matplotlib.font_manager as fm
import matplotlib as mpl
import os
from pathlib import Path
from scipy.interpolate import make_interp_spline
from scipy.signal import savgol_filter

# ===== 字号 / 字体 =====
FS = 12
FS_CAP = 14  # (a)(b) 副标题，略大于正文
T_PLOT_MAX = 4.0  # 仅绘制前 4 s

FONT_PATH = "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc"


def zh(size: int) -> fm.FontProperties:
    return fm.FontProperties(fname=FONT_PATH, size=size)


mpl.rcParams["axes.unicode_minus"] = False

# ===== 路径 =====
DATA_DIR = Path(__file__).resolve().parent.parent / "experiment/camera_tracking/data"
TRACK_CSV = DATA_DIR / "静态跟踪.csv"
OUT_PATH = DATA_DIR / "图6.6_云台阶跃响应误差收敛曲线.png"

# ===== 关键参数（与 SoftwareAITracker.h 一致）=====
DEAD_ZONE = 1.5  # 死区阈值（度）
PRE_DECEL_ZONE = 4.5  # 预减速区宽度（度）
SPEED_SMOOTH_ALPHA = 0.30  # 速度平滑系数 α


def ema_inverse(smoothed, alpha):
    """
    EMA 逆运算：从平滑后的序列反推"等效原始值"
    公式：raw[k] = (smoothed[k] - (1-α) * smoothed[k-1]) / α
    """
    n = len(smoothed)
    raw = np.zeros(n)
    for k in range(1, n):
        raw[k] = (smoothed[k] - (1.0 - alpha) * smoothed[k - 1]) / alpha
    return raw


def main():
    df = pd.read_csv(TRACK_CSV)
    df["time_s"] = df["timestamp_ms"] / 1000.0

    spd_pan = df["speed_pan"].values
    spd_tilt = df["speed_tilt"].values
    spd_raw_log = df["speed_pan_raw"].values
    spd_raw_log_t = df["speed_tilt_raw"].values

    spd_raw_pan_rec = ema_inverse(spd_pan, SPEED_SMOOTH_ALPHA)
    spd_raw_tilt_rec = ema_inverse(spd_tilt, SPEED_SMOOTH_ALPHA)

    err_total = df["error_total_deg"].values
    err_yaw = df["error_yaw_deg"].values
    err_pitch = df["error_pitch_deg"].values
    t = df["time_s"].values

    # ---- 关键分界点（全数据，用于打印核对）----
    in_dead_full = err_total <= DEAD_ZONE
    idx_dead_full = np.where(in_dead_full)[0][0]
    idx_pre_full = np.where(err_total <= PRE_DECEL_ZONE)[0][0]

    print("=== EMA 逆运算核对 ===")
    print(f"EMA逆推 Pan  前10帧: {spd_raw_pan_rec[:10].round(2)}")
    print(f"CSV记录 Pan前10帧:   {spd_raw_log[:10].round(2)}")
    print(f"EMA逆推 vs CSV记录 差值均值: {np.abs(spd_raw_pan_rec - spd_raw_log).mean():.3f}")
    print(
        f"\n进入死区时刻: EMA逆推={spd_raw_pan_rec[idx_dead_full]:.2f}, "
        f"CSV记录={spd_raw_log[idx_dead_full]:.2f}"
    )

    dsp_rec = np.abs(np.diff(spd_raw_pan_rec))
    dsp_sm = np.abs(np.diff(spd_pan))
    print(f"\n=== 性能统计（全数据）===")
    print(f"初始总误差:         {err_total[0]:.2f}°")
    print(f"收敛时间:           {t[idx_dead_full]:.2f}s（进入死区）")
    print(f"稳态误差(最后20帧): {np.mean(err_total[-20:]):.3f}°")
    print(
        f"死区内速度=0比例:    Pan={np.mean(spd_pan[in_dead_full]==0)*100:.0f}%, "
        f"Tilt={np.mean(spd_tilt[in_dead_full]==0)*100:.0f}%"
    )
    print(f"\nEMA逆推 速度抖动:  mean={dsp_rec.mean():.3f}°/s, max={dsp_rec.max():.3f}°/s")
    print(f"滤波后 速度抖动:   mean={dsp_sm.mean():.3f}°/s, max={dsp_sm.max():.3f}°/s")
    print(f"抖动削减比例:       {(1 - dsp_sm.mean() / dsp_rec.mean()) * 100:.1f}%")

    # ---- 绘图仅保留 0 ~ T_PLOT_MAX s ----
    m = t <= T_PLOT_MAX
    t = t[m]
    err_total = err_total[m]
    err_yaw = err_yaw[m]
    err_pitch = err_pitch[m]
    spd_pan = spd_pan[m]
    spd_tilt = spd_tilt[m]
    spd_raw_pan_rec = spd_raw_pan_rec[m]
    spd_raw_tilt_rec = spd_raw_tilt_rec[m]

    in_dead = err_total <= DEAD_ZONE
    idx_dead = np.where(in_dead)[0][0]
    idx_pre = np.where(err_total <= PRE_DECEL_ZONE)[0][0]

    # ============================================================
    # 绘图
    # ============================================================
    fig, (ax1, ax2) = plt.subplots(
        2,
        1,
        figsize=(12, 8),
        sharex=True,
        gridspec_kw={"height_ratios": [1, 1]},
    )

    # (a) 误差收敛曲线
    # 先用 Savitzky-Golay 轻量平滑去帧间抖动，再用三次样条生成光滑曲线
    win = max(len(t) // 8 * 2 + 1, 5)  # 窗口大小（奇数）
    poly = 3  # 多项式阶数
    err_total_sm2 = savgol_filter(err_total, win, poly)
    err_yaw_sm2 = savgol_filter(err_yaw, win, poly)
    err_pitch_sm2 = savgol_filter(err_pitch, win, poly)

    t_smooth = np.linspace(t[0], t[-1], max(len(t) * 2, 200))
    k_spline = min(3, len(t) - 1)
    spline_total = make_interp_spline(t, err_total_sm2, k=k_spline)
    spline_yaw = make_interp_spline(t, err_yaw_sm2, k=k_spline)
    spline_pitch = make_interp_spline(t, err_pitch_sm2, k=k_spline)

    err_total_plot = spline_total(t_smooth)
    err_yaw_plot = spline_yaw(t_smooth)
    err_pitch_plot = spline_pitch(t_smooth)

    ax1.plot(t_smooth, err_total_plot, "b-", linewidth=1.8, alpha=0.90, label="总误差")
    ax1.plot(
        t_smooth,
        err_yaw_plot,
        color="#0088cc",
        linestyle="-",
        linewidth=1.0,
        alpha=0.55,
        label="偏航误差",
    )
    ax1.plot(
        t_smooth,
        err_pitch_plot,
        color="#cc0088",
        linestyle="-",
        linewidth=1.0,
        alpha=0.55,
        label="俯仰误差",
    )

    ax1.axhline(
        y=DEAD_ZONE,
        color="orange",
        linestyle="--",
        linewidth=1.6,
        label=f"死区 ({DEAD_ZONE}°)",
        alpha=0.90,
    )
    ax1.axhline(
        y=PRE_DECEL_ZONE,
        color="#dd8800",
        linestyle=":",
        linewidth=1.4,
        label=f"预减速区外边界 ({PRE_DECEL_ZONE}°)",
        alpha=0.80,
    )
    ax1.axhline(y=0, color="gray", linestyle="-", linewidth=0.8, alpha=0.4)
    ax1.fill_between(t_smooth, -DEAD_ZONE, DEAD_ZONE, alpha=0.07, color="orange")
    ax1.fill_between(
        t_smooth,
        DEAD_ZONE,
        PRE_DECEL_ZONE,
        alpha=0.07,
        color="#dd8800",
        label="预减速区",
    )

    ax1.annotate(
        f"阶跃输入\n$E_0$ = {err_total[0]:.1f}°",
        xy=(t[0], err_total[0]),
        xytext=(t[0] + 0.6, err_total[0] - 4),
        fontproperties=zh(FS),
        fontsize=FS,
        color="#0044cc",
        arrowprops=dict(arrowstyle="->", color="#0044cc", lw=1.2),
        bbox=dict(
            boxstyle="round,pad=0.3", facecolor="white", edgecolor="#0044cc", alpha=0.85
        ),
    )

    ax1.axvline(x=t[idx_dead], color="blue", linestyle=":", linewidth=1.3, alpha=0.65)
    ax1.annotate(
        f"进入死区\n$t$ = {t[idx_dead]:.2f}s",
        xy=(t[idx_dead], DEAD_ZONE),
        xytext=(t[idx_dead] + 0.8, DEAD_ZONE + 4.5),
        fontproperties=zh(FS),
        fontsize=FS,
        color="#0044cc",
        arrowprops=dict(arrowstyle="->", color="#0044cc", lw=1.2),
        bbox=dict(
            boxstyle="round,pad=0.3", facecolor="white", edgecolor="#0044cc", alpha=0.85
        ),
    )

    ax1.annotate(
        "进入预减速区\n速度折扣生效",
        xy=(t[idx_pre], err_total[idx_pre]),
        xytext=(t[idx_pre] + 0.7, err_total[idx_pre] + 5.5),
        fontproperties=zh(FS),
        fontsize=FS,
        color="#996600",
        arrowprops=dict(arrowstyle="->", color="#996600", lw=1.2),
        bbox=dict(
            boxstyle="round,pad=0.3", facecolor="#fffde0", edgecolor="#996600", alpha=0.85
        ),
    )

    ax1.set_ylabel("角度误差 (°)", fontproperties=zh(FS), fontsize=FS)
    ax1.legend(loc="upper right", prop=zh(FS), framealpha=0.90)
    ax1.grid(True, linestyle="--", alpha=0.30)
    ax1.set_ylim(-0.5, 34)
    ax1.set_xlim(0, T_PLOT_MAX)
    for lab in ax1.get_xticklabels() + ax1.get_yticklabels():
        lab.set_fontproperties(zh(FS))

    ax1.text(
        0.5,
        -0.10,
        "(a) 误差收敛曲线",
        transform=ax1.transAxes,
        ha="center",
        va="top",
        fontproperties=zh(FS_CAP),
        fontsize=FS_CAP,
        fontweight="bold",
        clip_on=False,
    )

    # (b) 云台速度输出曲线
    ax2.plot(
        t,
        spd_raw_pan_rec,
        color="#bbbbbb",
        linewidth=1.2,
        alpha=0.75,
        label="Pan速度 滤波前",
    )
    ax2.plot(
        t,
        spd_raw_tilt_rec,
        color="#aaccaa",
        linewidth=1.2,
        alpha=0.75,
        label="Tilt速度 滤波前",
    )
    ax2.plot(t, spd_pan, "b-", linewidth=1.8, alpha=0.90, label="Pan速度 滤波后")
    ax2.plot(t, spd_tilt, "r-", linewidth=1.8, alpha=0.90, label="Tilt速度 滤波后")

    ax2.axhline(y=0, color="gray", linestyle="-", linewidth=0.8, alpha=0.4)
    ax2.axvline(x=t[idx_dead], color="blue", linestyle=":", linewidth=1.3, alpha=0.65)
    ax2.annotate(
        "进入死区\nspeed -> 0",
        xy=(t[idx_dead] + 0.15, 1.2),
        fontproperties=zh(FS),
        fontsize=FS,
        color="#444444",
        va="bottom",
        bbox=dict(
            boxstyle="round,pad=0.3", facecolor="white", edgecolor="gray", alpha=0.85
        ),
    )

    ax2.set_ylabel("速度命令 (°/s)", fontproperties=zh(FS), fontsize=FS)
    ax2.set_xlabel("时间 (s)", fontproperties=zh(FS), fontsize=FS, labelpad=8)
    ax2.legend(loc="upper right", prop=zh(FS), framealpha=0.90)
    ax2.grid(True, linestyle="--", alpha=0.30)
    ax2.set_xlim(0, T_PLOT_MAX)
    for lab in ax2.get_xticklabels() + ax2.get_yticklabels():
        lab.set_fontproperties(zh(FS))

    ax2.text(
        0.5,
        -0.30,
        "(b) 云台速度输出曲线",
        transform=ax2.transAxes,
        ha="center",
        va="top",
        fontproperties=zh(FS_CAP),
        fontsize=FS_CAP,
        fontweight="bold",
        clip_on=False,
    )

    fig.subplots_adjust(
        left=0.10, right=0.98, top=0.96, bottom=0.10, hspace=0.28
    )
    fig.savefig(OUT_PATH, dpi=300, bbox_inches="tight", pad_inches=0.28)
    print(f"\n图片已保存: {OUT_PATH}")


if __name__ == "__main__":
    main()
