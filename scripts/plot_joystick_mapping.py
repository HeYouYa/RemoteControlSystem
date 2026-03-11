import numpy as np
import matplotlib.pyplot as plt
import matplotlib

# Set Chinese font for matplotlib (using a commonly available font on Linux)
try:
    matplotlib.rcParams['font.sans-serif'] = ['WenQuanYi Micro Hei', 'SimHei', 'DejaVu Sans']
    matplotlib.rcParams['axes.unicode_minus'] = False
except:
    pass

# Define the input range
x = np.linspace(-1, 1, 1000)

# 1. Linear Mapping (for baseline)
y_linear = x

# 2. Non-linear mapping with deadzone
deadzone = 0.05
y_nonlinear = np.zeros_like(x)

for i in range(len(x)):
    if abs(x[i]) <= deadzone:
        y_nonlinear[i] = 0
    else:
        # Re-scale to ensure it still reaches 1.0 or -1.0 at the extremes
        # But for simpler academic plotting, X * |X| is usually sufficient
        # We will use the exact formula from the paper
        y_nonlinear[i] = x[i] * abs(x[i])

# Plotting
plt.figure(figsize=(8, 6), dpi=150)

# Plot the lines
plt.plot(x, y_linear, 'k--', label='传统线性映射 (Linear)')
plt.plot(x, y_nonlinear, 'b-', linewidth=2.5, label='非线性指数映射 (Exponential)')

# Highlight the deadzone
plt.axvspan(-deadzone, deadzone, color='red', alpha=0.15, label='基准死区 (Deadzone)')

# Annotations
plt.annotate('大油门快速跨越区\n(曲线陡峭)', xy=(0.8, 0.64), xytext=(0.4, 0.8),
             arrowprops=dict(facecolor='black', shrink=0.05, width=1, headwidth=6))

plt.annotate('毫米级慢速微调区\n(曲线平缓)', xy=(0.3, 0.09), xytext=(0.4, 0.2),
             arrowprops=dict(facecolor='black', shrink=0.05, width=1, headwidth=6))

# Formatting
plt.title('图 4.4 死区切除与非线性指数映射曲线对比', fontsize=14, pad=15)
plt.xlabel('摇杆输入指令 (Input)', fontsize=12)
plt.ylabel('电机驱动输出 (Output)', fontsize=12)

# Grid and origin lines
plt.grid(True, linestyle=':', alpha=0.6)
plt.axhline(0, color='black', linewidth=1)
plt.axvline(0, color='black', linewidth=1)

# Limits
plt.xlim(-1.05, 1.05)
plt.ylim(-1.05, 1.05)

# Legend
plt.legend(loc='upper left', fontsize=10)

# Save the plot
plt.tight_layout()
plt.savefig('docs/图4.4_非线性平滑映射曲线.png')
print("Plot saved to docs/图4.4_非线性平滑映射曲线.png")

