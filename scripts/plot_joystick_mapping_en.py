import numpy as np
import matplotlib.pyplot as plt
import matplotlib

# Force no local fonts to avoid squares, use simple English for the plot.
# The user can just put the Chinese caption in their Word doc.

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
        y_nonlinear[i] = x[i] * abs(x[i])

# Plotting
plt.figure(figsize=(8, 6), dpi=300)

# Plot the lines
plt.plot(x, y_linear, 'k--', label='Linear Mapping (Baseline)')
plt.plot(x, y_nonlinear, 'b-', linewidth=2.5, label='Non-linear Exponential Mapping')

# Highlight the deadzone
plt.axvspan(-deadzone, deadzone, color='red', alpha=0.15, label='Deadzone Filter')

# Annotations
plt.annotate('High-speed Jump Area\n(Steep Curve)', xy=(0.8, 0.64), xytext=(0.4, 0.8),
             arrowprops=dict(facecolor='black', shrink=0.05, width=1, headwidth=6))

plt.annotate('Fine-tuning Area\n(Flat Curve)', xy=(0.3, 0.09), xytext=(0.4, 0.2),
             arrowprops=dict(facecolor='black', shrink=0.05, width=1, headwidth=6))

# Formatting
plt.xlabel('Joystick Input (-1.0 to 1.0)', fontsize=12)
plt.ylabel('Motor Output (-1.0 to 1.0)', fontsize=12)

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
plt.savefig('docs/图4.4_非线性平滑映射曲线_无乱码版.png')
print("Plot saved to docs/图4.4_非线性平滑映射曲线_无乱码版.png")

