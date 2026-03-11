import matplotlib.pyplot as plt
import matplotlib.patches as patches
import matplotlib.patheffects as pe
from matplotlib.font_manager import FontProperties

# 采用指定字体，避免某些字符（如“差异”、“与”）因为日文字体映射原因渲染成方块乱码
font_prop = FontProperties(fname='/usr/share/fonts/truetype/arphic/ukai.ttc', size=11)
title_font = FontProperties(fname='/usr/share/fonts/truetype/arphic/ukai.ttc', size=14, weight='bold')

fig, ax = plt.subplots(figsize=(12, 8))
ax.set_xlim(0, 12)
ax.set_ylim(0, 10)
ax.axis('off')

# 颜色定义
color_app = '#EAECEE'
color_twin_bg = '#F7FBFD' # 孪生背景
color_twin_border = '#5DADE2'
color_twin_node = '#D6EAF8'
color_base = '#FCF3CF'  # 黄色
color_model = '#EAEDED'
text_color = '#2C3E50'

# === 绘制外层区域框 (Twin) ===
# 框坐标：左下角(0.5, 3.2), 宽11, 高3.6
twin_box = patches.FancyBboxPatch((0.5, 3.2), 11.0, 3.6, boxstyle="round,pad=0.2", 
                                  edgecolor=color_twin_border, facecolor=color_twin_bg, 
                                  linestyle='--', linewidth=2)
ax.add_patch(twin_box)

# “设备级视图模型”标题放入框内左上角位置，并且去掉了“硬件数字孪生体系”
plt.text(0.8, 6.4, "设备级视图模型", ha='left', va='center', 
         color=color_twin_border, fontproperties=title_font)

def draw_box(x, y, w, h, text, facecolor, edgecolor='none', radius=0.2):
    box = patches.FancyBboxPatch((x, y), w, h, boxstyle=f"round,pad={radius}", 
                                 edgecolor=edgecolor, facecolor=facecolor, linewidth=1.5)
    ax.add_patch(box)
    plt.text(x+w/2, y+h/2, text, ha='center', va='center', color=text_color, 
             linespacing=1.5, fontproperties=font_prop)

# === 顶层 App ===
draw_box(4.5, 8.5, 3, 1.2, "操作级视图模型\n(业务任务与模式调度)", color_app, '#B2BABB')
draw_box(8.5, 8.5, 2.6, 1.2, "视图层\n(前端数据\n绑定与可视化渲染)", color_app, '#B2BABB')

# === Twin 内部三个节点 === 
# 严格保持同样的高度 h=1.6，宽度 w=2.8，底边对齐 (y=3.6，中心 y=4.4)
center_y = 3.6
height = 1.6
draw_box(1.0, center_y, 2.8, height, "下行指令防波堤\n(动作意图组装\n与硬件差异屏蔽)", color_twin_node, '#85C1E9', radius=0.1)
draw_box(4.6, center_y, 2.8, height, "多设备通用基类\n(生命周期与\n多通道状态字典)", color_base, '#F1C40F', radius=0.1)
draw_box(8.2, center_y, 2.8, height, "上行数据安全池\n(数据防抖、降频\n与泛型封装)", color_twin_node, '#85C1E9', radius=0.1)

# === 底层 Model ===
draw_box(4.5, 0.8, 3, 1.2, "模型层\n(底层硬件通信服务\n与协议驱动)", color_model, '#B2BABB')

# === 箭头绘制函数 ===
def draw_arrow(x1, y1, x2, y2, text, color, style='-', rad=0.0):
    ax.annotate("", xy=(x2, y2), xytext=(x1, y1),
                arrowprops=dict(arrowstyle="->", color=color, lw=2, ls=style, 
                                connectionstyle=f"arc3,rad={rad}"))
    if text:
        mx, my = (x1+x2)/2, (y1+y2)/2
        plt.text(mx, my+0.2, text, ha='center', va='center', color=color,
                 fontproperties=font_prop, path_effects=[pe.withStroke(linewidth=3, foreground='white')])

# 下行流 (蓝实线)
draw_arrow(4.5, 9.1, 2.4, 5.4, "下发标准归一化标量指令", '#2874A6', '-', rad=-0.1)
draw_arrow(2.4, 3.4, 4.5, 1.4, "转译为设备通道寻址与驱动接口调用", '#2874A6', '-', rad=0.2)

# 上行流 (虚线)
draw_arrow(7.5, 1.4, 9.6, 3.4, "高频遥测回执\n(角度绝对值、油缸电平等)", '#7B7D7D', '--', rad=0.2)
draw_arrow(9.6, 5.4, 9.8, 8.3, "暴露出平滑清洗后的\n低频泛型字典", '#7B7D7D', '--', rad=-0.1)
draw_arrow(9.2, 5.4, 6.0, 8.3, "异常防呆拦截与\n状态机流转触发", '#7B7D7D', '--', rad=0.1)

plt.tight_layout()
plt.savefig('docs/图4.3_设备级上下行双向数据流解耦示意图.png', dpi=300, bbox_inches='tight')
print("High-quality clean Chinese plot generated successfully.")
