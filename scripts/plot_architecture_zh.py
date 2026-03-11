import matplotlib.pyplot as plt
import matplotlib.patches as patches
import os

# Set Chinese fonts
plt.rcParams['font.sans-serif'] = ['SimHei', 'WenQuanYi Micro Hei', 'Noto Sans CJK SC', 'Droid Sans Fallback']
plt.rcParams['axes.unicode_minus'] = False

fig, ax = plt.subplots(figsize=(10, 14))
ax.set_xlim(0, 100)
ax.set_ylim(0, 100)
ax.axis('off')

def draw_box(x, y, w, h, text, facecolor, edgecolor='#333333', dash=False):
    ls = '--' if dash else '-'
    rect = patches.Rectangle((x, y), w, h, linewidth=1.5, edgecolor=edgecolor, 
                             facecolor=facecolor, linestyle=ls, zorder=2)
    ax.add_patch(rect)
    
    if text:
        # Split text into bold title and normal subtitle if \n is present
        parts = text.split("\n", 1)
        if len(parts) == 2:
            ax.text(x + w/2, y + h/2 + 1.5, parts[0], ha='center', va='center', 
                    fontsize=12, fontweight='bold', zorder=3)
            ax.text(x + w/2, y + h/2 - 1.5, parts[1], ha='center', va='center', 
                    fontsize=10, color='#333333', zorder=3)
        else:
            ax.text(x + w/2, y + h/2, text, ha='center', va='center', 
                    fontsize=12, fontweight='bold', zorder=3)

def draw_arrow(x1, y1, x2, y2, text, dashed=False, text_offset_x=0):
    ls = '--' if dashed else '-'
    ax.annotate('', xy=(x2, y2), xytext=(x1, y1),
                arrowprops=dict(arrowstyle="->", color='#444444', lw=1.5, ls=ls, shrinkA=0, shrinkB=0),
                zorder=1)
    if text:
        cx_base = (x1 + x2) / 2
        cy_base = (y1 + y2) / 2
        ax.text(cx_base + text_offset_x, cy_base, text, ha='center', va='center',
                backgroundcolor='white', fontsize=9, color='#111111', zorder=4)

# Layer 1: View Layer
draw_box(10, 80, 80, 16, "", facecolor="#ECF0F1", edgecolor="#BDC3C7")
ax.text(12, 94, "视图层 (View)", fontsize=13, fontweight='bold', color="#2C3E50")
draw_box(15, 82, 30, 8, "手动控制面板", facecolor="#D6EAF8", edgecolor="#85C1E9")
draw_box(55, 82, 30, 8, "自动监控界面", facecolor="#D6EAF8", edgecolor="#85C1E9")

# Layer 2: ViewModel Layer
draw_box(10, 31, 80, 44, "", facecolor="#FDF2E9", edgecolor="#EDBB99")
ax.text(12, 73, "视图模型层 (ViewModel)", fontsize=13, fontweight='bold', color="#D35400")

# 2.1 Operation Level
draw_box(12, 53, 76, 17, "", facecolor="#FAE5D3", edgecolor="#E59866", dash=True)
ax.text(14, 68, "操作级视图模型", fontsize=11, fontweight='bold', color="#A04000")
draw_box(15, 55, 30, 10, "手动操作模型\n(输入映射与连续控制调度)", facecolor="#FAD7A1", edgecolor="#F39C12")
draw_box(55, 55, 30, 10, "自动作业模型\n(状态机流转与轨迹排队下发)", facecolor="#FAD7A1", edgecolor="#F39C12")

# 2.2 Device Level
draw_box(12, 33, 76, 17, "", facecolor="#E8F8F5", edgecolor="#A2D9CE", dash=True)
ax.text(14, 48, "设备级视图模型", fontsize=11, fontweight='bold', color="#117864")
draw_box(15, 35, 30, 10, "电机视图模型\n(多路电机协议映射抽象)", facecolor="#A3E4D7", edgecolor="#1ABC9C")
draw_box(55, 35, 30, 10, "油缸视图模型\n(六路液压开闭动作分发)", facecolor="#A3E4D7", edgecolor="#1ABC9C")

# Layer 3: Model / Service Layer
draw_box(10, 6, 80, 18, "", facecolor="#F4ECF7", edgecolor="#D2B4DE")
ax.text(12, 21.5, "模型层 (Model: 底层硬件通信服务)", fontsize=13, fontweight='bold', color="#6C3483")
draw_box(15, 9, 30, 10, "电机通信模型\n(二进制控制帧与遥测组包)", facecolor="#D7BDE2", edgecolor="#9B59B6")
draw_box(55, 9, 30, 10, "油缸通信模型\n(硬件高低电平意图装载)", facecolor="#D7BDE2", edgecolor="#9B59B6")

# Arrows: View -> VM
draw_arrow(30, 82, 30, 65, "属性数据绑定\n与函数调用", dashed=True)
draw_arrow(70, 82, 70, 65, "动作指令下发", dashed=True)

# Arrows: Operation -> Device
draw_arrow(23, 55, 23, 45, "业务意图转换为标准执行指令", text_offset_x=-7)
draw_arrow(37, 55, 63, 45, "")
draw_arrow(77, 55, 77, 45, "步骤时序信令按序触发", text_offset_x=8)
draw_arrow(63, 55, 37, 45, "")

# Arrows: Device -> Model
draw_arrow(30, 35, 30, 19, "双向信号槽\n数据流", text_offset_x=0)
draw_arrow(70, 35, 70, 19, "双向信号槽\n数据流", text_offset_x=0)

plt.tight_layout()
output_path = os.path.join(os.getcwd(), 'docs', '图4.2_基于MVVM的分层控制架构图.png')
plt.savefig(output_path, dpi=300, bbox_inches='tight')
print(f"Plot saved to: {output_path}")
