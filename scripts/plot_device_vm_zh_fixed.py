import matplotlib.pyplot as plt
import matplotlib.patches as patches
import matplotlib.patheffects as pe
import matplotlib.font_manager as fm

# 配置兼容性更好的中文字体，防止“差异”等字乱码
available_fonts = [f.name for f in fm.fontManager.ttflist]
zh_fonts = ['WenQuanYi Micro Hei', 'Noto Sans CJK SC', 'WenQuanYi Zen Hei', 'SimHei', 'Microsoft YaHei', 'DejaVu Sans']
chosen_font = next((f for f in zh_fonts if f in available_fonts), 'sans-serif')
plt.rcParams['font.sans-serif'] = [chosen_font]
plt.rcParams['axes.unicode_minus'] = False

fig, ax = plt.subplots(figsize=(12, 8))
ax.set_xlim(0, 12)
ax.set_ylim(0, 10)
ax.axis('off')

# 颜色定义
color_app = '#EAECEE'
color_twin_bg = '#F7FBFD' 
color_twin_border = '#5DADE2'
color_twin_node = '#D6EAF8'
color_base = '#FCF3CF'
color_model = '#EAEDED'
text_color = '#2C3E50'

# 绘制区域框 (Twin)
twin_box = patches.FancyBboxPatch((1.0, 3.2), 10.0, 3.8, boxstyle="round,pad=0.2", 
                                  edgecolor=color_twin_border, facecolor=color_twin_bg, 
                                  linestyle='--', linewidth=2)
ax.add_patch(twin_box)

# 将标题放置在虚线框内部
plt.text(6.0, 6.6, "设备级视图模型", ha='center', va='center', fontsize=16, fontweight='bold', color=color_twin_border)

def draw_box(x, y, w, h, text, facecolor, edgecolor='none', radius=0.2):
    box = patches.FancyBboxPatch((x, y), w, h, boxstyle=f"round,pad={radius}", 
                                 edgecolor=edgecolor, facecolor=facecolor, linewidth=1.5)
    ax.add_patch(box)
    plt.text(x+w/2, y+h/2, text, ha='center', va='center', fontsize=12, color=text_color, linespacing=1.6)

# 顶层 App
draw_box(4.5, 8.5, 3, 1, "操作级视图模型\n(业务任务与模式调度)", color_app, '#B2BABB')
draw_box(8.5, 8.5, 3, 1, "视图层\n(前端数据绑定与可视化渲染)", color_app, '#B2BABB')

# Twin 内部节点 - 固定统一高度 (w=2.8, h=1.5) 保持对其
box_w = 2.8
box_h = 1.5
y_center = 4.0

draw_box(1.2, y_center, box_w, box_h, "下行指令防波堤\n(动作意图组装与\n硬件差异屏蔽)", color_twin_node, '#85C1E9', radius=0.1)
draw_box(4.6, y_center, box_w, box_h, "多设备通用基类\n(生命周期与\n多通道状态字典)", color_base, '#F1C40F', radius=0.1)
draw_box(8.0, y_center, box_w, box_h, "上行数据安全池\n(数据防抖、降频与\n泛型封装)", color_twin_node, '#85C1E9', radius=0.1)

# 底层 Model
draw_box(4.5, 0.5, 3, 1, "模型层\n(底层硬件通信服务与协议驱动)", color_model, '#B2BABB')

# 箭头绘制函数
def draw_arrow(x1, y1, x2, y2, text, color, style='-', rad=0.0, dy=0):
    ax.annotate("", xy=(x2, y2), xytext=(x1, y1),
                arrowprops=dict(arrowstyle="->", color=color, lw=2, ls=style, 
                                connectionstyle=f"arc3,rad={rad}"))
    if text:
        mx, my = (x1+x2)/2, (y1+y2)/2
        plt.text(mx, my+dy, text, ha='center', va='center', fontsize=11, color=color,
                 path_effects=[pe.withStroke(linewidth=3, foreground='white')], fontweight='bold')

# 下行流 (蓝实线)
draw_arrow(4.5, 9.0, 2.6, 5.5, "下发标准归一化标量指令", '#2874A6', '-', rad=-0.1, dy=0.3)
draw_arrow(2.6, 4.0, 4.5, 1.5, "转译为设备通道寻址与驱动接口调用", '#2874A6', '-', rad=0.2, dy=-0.4)

# 上行流 (虚线)
draw_arrow(7.5, 1.5, 9.4, 4.0, "高频遥测回执\n(角度绝对值、油缸电平等)", '#7B7D7D', '--', rad=0.2, dy=-0.5)
draw_arrow(9.4, 5.5, 10.0, 8.5, "暴露出平滑清洗后的低频泛型字典", '#7B7D7D', '--', rad=-0.1, dy=0.1)
draw_arrow(9.4, 5.5, 6.0, 8.5, "异常防呆拦截与\n状态机流转触发", '#7B7D7D', '--', rad=0.1, dy=0.3)

plt.tight_layout()
plt.savefig('docs/图4.3_设备级上下行双向数据流解耦示意图.png', dpi=300, bbox_inches='tight')
print("Plot generated successfully without emojis and bad chars.")
