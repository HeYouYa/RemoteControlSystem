import matplotlib.pyplot as plt
import matplotlib.patches as patches
import matplotlib.patheffects as pe
from matplotlib.font_manager import FontProperties

# 选用标准的开源楷体(UKai)，完全符合国内中文期刊和毕业论文插图规范，杜绝乱码
font_prop = FontProperties(fname='/usr/share/fonts/truetype/arphic/ukai.ttc', size=15)
arrow_prop = FontProperties(fname='/usr/share/fonts/truetype/arphic/ukai.ttc', size=14)
title_font = FontProperties(fname='/usr/share/fonts/truetype/arphic/ukai.ttc', size=17, weight='bold')

fig, ax = plt.subplots(figsize=(12, 8.5))
ax.set_xlim(0, 12)
ax.set_ylim(0, 10.5)
ax.axis('off')

# 颜色定义（保持纯净的学术商务风格）
color_app = '#EAECEE'
color_twin_bg = '#F7FBFD' # 框内背景
color_twin_border = '#5DADE2'
color_twin_node = '#D6EAF8'
color_base = '#FCF3CF'  
color_model = '#EAEDED'
text_color = '#17202A'   # 加深文本颜色至接近纯黑，提高纸质打印对比度

# === 绘制外层区域框 (Twin) ===
twin_box = patches.FancyBboxPatch((0.4, 3.2), 11.2, 4.2, boxstyle="round,pad=0.2", 
                                  edgecolor=color_twin_border, facecolor=color_twin_bg, 
                                  linestyle='--', linewidth=2.5)
ax.add_patch(twin_box)

# “设备级视图模型”标题放入框内左上角位置
plt.text(0.6, 7.0, "设备级视图模型", ha='left', va='center', 
         color='#2874A6', fontproperties=title_font)

def draw_box(x, y, w, h, text, facecolor, edgecolor='none', radius=0.2):
    box = patches.FancyBboxPatch((x, y), w, h, boxstyle=f"round,pad={radius}", 
                                 edgecolor=edgecolor, facecolor=facecolor, linewidth=2.0)
    ax.add_patch(box)
    # 增加 linespacing，使得多行文字有良好行距呼吸感
    plt.text(x+w/2, y+h/2, text, ha='center', va='center', color=text_color, 
             linespacing=1.6, fontproperties=font_prop)

# === 顶层 App ===
# 稍微加宽框的尺寸，让增大的字体不会太贴边
draw_box(3.8, 8.2, 4.0, 1.6, "操作级视图模型\n(业务任务与模式调度)", color_app, '#B2BABB')
draw_box(8.2, 8.2, 3.4, 1.6, "视图层\n(前端数据绑定\n与可视化渲染)", color_app, '#B2BABB')

# === Twin 内部三个节点 (严格水平居中对齐，高度一致) === 
center_y = 3.6
height = 2.0
draw_box(0.7, center_y, 3.3, height, "下行指令防波堤\n(动作意图组装\n与硬件差异屏蔽)", color_twin_node, '#85C1E9', radius=0.15)
draw_box(4.35, center_y, 3.3, height, "多设备通用基类\n(生命周期与\n多通道状态字典)", color_base, '#F1C40F', radius=0.15)
draw_box(8.0, center_y, 3.3, height, "上行数据安全池\n(数据防抖、降频\n与泛型封装)", color_twin_node, '#85C1E9', radius=0.15)

# === 底层 Model ===
draw_box(3.8, 0.4, 4.4, 1.6, "模型层\n(底层硬件通信服务\n与协议驱动)", color_model, '#B2BABB')

# === 箭头绘制函数 ===
def draw_arrow(x1, y1, x2, y2, text, color, style='-', rad=0.0, tx_offset=0.0, ty_offset=0.0):
    ax.annotate("", xy=(x2, y2), xytext=(x1, y1),
                arrowprops=dict(arrowstyle="->", color=color, lw=2.5, ls=style, 
                                connectionstyle=f"arc3,rad={rad}"))
    if text:
        mx, my = (x1+x2)/2 + tx_offset, (y1+y2)/2 + ty_offset
        # 增加 text 的外描边(stroke)，确保即使压在箭头上依然清晰可读
        plt.text(mx, my, text, ha='center', va='center', color=color,
                 fontproperties=arrow_prop, path_effects=[pe.withStroke(linewidth=4, foreground='white')])

# 下行流 (蓝实线)
draw_arrow(5.0, 8.1, 2.6, 5.7, "下发标准归一化\n标量业务指令", '#2874A6', '-', rad=-0.1, tx_offset=-0.4, ty_offset=0)
draw_arrow(2.6, 3.5, 5.0, 2.1, "转译为设备通道寻址与驱动接口调用", '#2874A6', '-', rad=0.2, tx_offset=0.3, ty_offset=-0.4)

# 上行流 (虚线)
draw_arrow(7.0, 2.1, 9.4, 3.5, "高频遥测回执\n(角度绝对值、油缸电平等)", '#616A6B', '--', rad=0.2, tx_offset=0.4, ty_offset=-0.4)
draw_arrow(9.6, 5.7, 9.8, 8.1, "暴露平滑清洗后\n的低频泛型字典", '#616A6B', '--', rad=-0.1, tx_offset=0.9, ty_offset=0)
draw_arrow(8.8, 5.7, 6.8, 8.1, "异常防呆拦截与\n状态机流转触发", '#616A6B', '--', rad=0.1, tx_offset=-0.3, ty_offset=0)

plt.tight_layout()
plt.savefig('docs/图4.3_设备级上下行双向数据流解耦示意图.png', dpi=300, bbox_inches='tight')
print("Plot generated mapping layout successfully with strictly increased font size for academic standard.")
