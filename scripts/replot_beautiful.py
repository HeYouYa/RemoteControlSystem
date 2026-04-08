import pandas as pd
import matplotlib.pyplot as plt
import os

LOCAL_CSV_PATH = 'log/buffer_analysis.csv'

plt.rcParams['figure.dpi'] = 300
plt.rcParams['font.sans-serif'] = ['SimHei', 'WenQuanYi Micro Hei']
plt.rcParams['axes.unicode_minus'] = False

def draw():
    if not os.path.exists(LOCAL_CSV_PATH):
        print(f"找不到 {LOCAL_CSV_PATH} 数据文件！")
        return
        
    df_all = pd.read_csv(LOCAL_CSV_PATH)
    
    # 高度改回稍微紧凑的 6.5
    fig, ax = plt.subplots(figsize=(14, 6.5), facecolor='#ffffff')
    
    if len(df_all) > 0:
        ax.plot(range(len(df_all)), df_all['Buffer_Size'], color='#1f77b4', linewidth=0.8, alpha=0.8, label='缓冲区实际占用字节数 (Bytes)')
        ax.fill_between(range(len(df_all)), df_all['Buffer_Size'], color='#1f77b4', alpha=0.08)
        
        splits = df_all[df_all['Event_Type'] == 'Split']
        sticks = df_all[df_all['Event_Type'] == 'Stick']
        
        ax.scatter(splits.index, splits['Buffer_Size'], color='#d62728', marker='x', s=15, alpha=0.8, label='触发断包 (截断挂起)', zorder=5)
        ax.scatter(sticks.index, sticks['Buffer_Size'], color='#ff7f0e', marker='o', s=12, alpha=0.7, label='触发粘包 (连续切分)', zorder=5)
        
        idx_splits = splits.index
        idx_sticks = sticks.index
        
        b1 = 0
        b2 = idx_splits[0] if len(idx_splits) > 0 else 300
        b3 = idx_sticks[0] if len(idx_sticks) > 0 else 750
        chaos_splits = idx_splits[idx_splits > b3]
        b4 = chaos_splits[0] if len(chaos_splits) > 0 else 1200
        b5 = len(df_all)
        
        colors = ['#ffffff', '#fcf6f5', '#fefaf0', '#f4f6f9']
        labels_text = ['基准协议测试', '高频断包测试', '极端粘包测试', '混合环境测试']
        
        bounds = [b1, b2, b3, b4, b5]
        max_y = df_all['Buffer_Size'].max()
        
        # 文字坐标放得更低一些 (0.95倍最大值)，因为图例在更上方
        text_y = max_y * 1.1
        
        for i in range(4):
            ax.axvspan(bounds[i], bounds[i+1], facecolor=colors[i], alpha=1.0, zorder=0)
            if i > 0:
                ax.axvline(x=bounds[i], color='#95a5a6', linestyle='--', linewidth=1.2, alpha=0.8, zorder=2)
            
            center_x = (bounds[i] + bounds[i+1]) / 2
            ax.text(center_x, text_y, labels_text[i], ha='center', va='center', fontsize=13, fontweight='bold', color='#34495e', zorder=10)
            
        ax.set_xticks(bounds)
        ax.set_xticklabels(['0', '300', '600', '900', '1400'], fontsize=11, fontweight='bold')
        
        ax.spines['top'].set_visible(False)
        ax.spines['right'].set_visible(False)
        ax.spines['left'].set_color('#bdc3c7')
        ax.spines['bottom'].set_color('#bdc3c7')
        
        # 把上限拉到足够避开文字 (1.3倍最高峰)
        ax.set_ylim(-2, max_y * 1.35)
    
    ax.set_xlabel('目标发包序列累计 (Frames)', fontsize=12, labelpad=10)
    ax.set_ylabel('单周期待处理缓冲区大小 (Bytes)', fontsize=12, labelpad=10)
    
    ax.tick_params(axis='y', which='major', labelsize=10, colors='#555555')
    ax.tick_params(axis='x', which='major', colors='#555555')
    ax.grid(axis='y', linestyle=':', alpha=0.5) 
    
    if len(df_all) > 0:
        # 确保图例背景为白色并略微透明，防止挡住顶部坐标线，放在右上角
        ax.legend(loc='upper right', fontsize=11, framealpha=0.98, edgecolor='#cccccc')
        
    plt.tight_layout()
    
    img_path = 'docs/毕业论文实验/md/fig7.5_buffer_dynamics.png'
    plt.savefig(img_path, dpi=300, bbox_inches='tight')
    print(f"✨ 高度微调且文字已下移的图表已生成至: {img_path}")

if __name__ == "__main__":
    draw()
