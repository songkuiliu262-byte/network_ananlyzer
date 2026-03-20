#!/usr/bin/env python3
# -*- coding: utf-8 -*-

"""
罗德岛网络安全中心 - 战术指挥界面 [RHODES ISLAND TACTICAL COMMAND v2.0]
使用tkinter构建暗色系战术风格界面
"""

import tkinter as tk
from tkinter import ttk, scrolledtext, messagebox, filedialog
import subprocess
import threading
import queue
import os
import sys
import json
import webbrowser
import time
import re
from pathlib import Path
from datetime import datetime

# ── 导入可视化模块 ─────────────────────────────────────────────────────────
try:
    from visualize import GraphVisualizer
    VISUALIZE_AVAILABLE = True
except ImportError:
    VISUALIZE_AVAILABLE = False

try:
    from visualize import DatasetVisualizer
    DATASET_VIZ_AVAILABLE = True
except ImportError:
    DATASET_VIZ_AVAILABLE = False

# ══════════════════════════════════════════════════════════════════════════════
#  颜色常量 —— Rhodes Island 战术配色
# ══════════════════════════════════════════════════════════════════════════════
RI = {
    'bg':        '#0a0c14',
    'panel':     '#0d1120',
    'panel2':    '#111828',
    'border':    '#1e3a5f',
    'amber':     '#e8a030',
    'amber_dim': '#8a5c10',
    'cyan':      '#00d4ff',
    'cyan_dim':  '#00607a',
    'red':       '#e84040',
    'red_dim':   '#5a1010',
    'green':     '#39c97a',
    'text':      '#c8d8e8',
    'text_dim':  '#4a6a8a',
    'text_hi':   '#ffffff',
    'select':    '#1a3a5a',
    'mono':      ('Courier New', 10),
    'mono_sm':   ('Courier New', 9),
    'head':      ('Courier New', 11, 'bold'),
    'head_lg':   ('Courier New', 13, 'bold'),
    'title':     ('Courier New', 14, 'bold'),
}


class RITheme:
    """统一控件样式应用器"""

    @staticmethod
    def apply(root):
        style = ttk.Style(root)
        style.theme_use('clam')

        # ── Frame/LabelFrame
        style.configure('TFrame',       background=RI['bg'])
        style.configure('Panel.TFrame', background=RI['panel'])
        style.configure('TLabelframe',
            background=RI['panel'], foreground=RI['amber'],
            bordercolor=RI['border'], relief='flat',
            font=('Courier New', 9, 'bold')
        )
        style.configure('TLabelframe.Label',
            background=RI['panel'], foreground=RI['amber'],
            font=('Courier New', 9, 'bold')
        )

        # ── Button
        style.configure('TButton',
            background=RI['panel2'], foreground=RI['text'],
            bordercolor=RI['border'], relief='flat',
            font=('Courier New', 9), padding=(8, 4),
            focusthickness=0
        )
        style.map('TButton',
            background=[('active', RI['select']), ('pressed', RI['border'])],
            foreground=[('active', RI['amber'])],
            bordercolor=[('active', RI['amber'])]
        )

        style.configure('Accent.TButton',
            background=RI['red_dim'], foreground=RI['red'],
            bordercolor=RI['red_dim'], font=('Courier New', 9, 'bold')
        )
        style.map('Accent.TButton',
            background=[('active', '#3a0a0a')],
            foreground=[('active', '#ff6060')],
            bordercolor=[('active', RI['red'])]
        )

        style.configure('Cyan.TButton',
            background=RI['cyan_dim'], foreground=RI['cyan'],
            bordercolor=RI['cyan_dim'], font=('Courier New', 9)
        )
        style.map('Cyan.TButton',
            background=[('active', '#003040')],
            foreground=[('active', '#60e8ff')]
        )

        # ── Entry
        style.configure('TEntry',
            fieldbackground=RI['panel2'], foreground=RI['cyan'],
            insertcolor=RI['amber'], bordercolor=RI['border'],
            font=('Courier New', 10), relief='flat', padding=(6, 4)
        )
        style.map('TEntry',
            bordercolor=[('focus', RI['amber'])],
            fieldbackground=[('focus', '#0f1830')]
        )

        # ── Combobox
        style.configure('TCombobox',
            fieldbackground=RI['panel2'], background=RI['panel2'],
            foreground=RI['cyan'], selectbackground=RI['select'],
            selectforeground=RI['amber'], bordercolor=RI['border'],
            arrowcolor=RI['amber'], font=('Courier New', 10)
        )
        style.map('TCombobox', bordercolor=[('focus', RI['amber'])])

        # ── Label
        style.configure('TLabel',
            background=RI['bg'], foreground=RI['text'],
            font=('Courier New', 10)
        )
        style.configure('Amber.TLabel',
            background=RI['panel'], foreground=RI['amber'],
            font=('Courier New', 10, 'bold')
        )
        style.configure('Dim.TLabel',
            background=RI['panel'], foreground=RI['text_dim'],
            font=('Courier New', 9)
        )
        style.configure('Status.TLabel',
            background=RI['bg'], foreground=RI['cyan'],
            font=('Courier New', 9)
        )

        # ── Scrollbar
        style.configure('Vertical.TScrollbar',
            background=RI['border'], troughcolor=RI['bg'],
            arrowcolor=RI['amber'], bordercolor=RI['bg']
        )

        # ── Notebook
        style.configure('TNotebook',
            background=RI['bg'], bordercolor=RI['border']
        )
        style.configure('TNotebook.Tab',
            background=RI['panel2'], foreground=RI['text_dim'],
            padding=(12, 5), font=('Courier New', 9, 'bold')
        )
        style.map('TNotebook.Tab',
            background=[('selected', RI['panel'])],
            foreground=[('selected', RI['amber'])],
            bordercolor=[('selected', RI['amber'])]
        )

        # ── Separator
        style.configure('TSeparator', background=RI['border'])

        # ── Spinbox
        style.configure('TSpinbox',
            fieldbackground=RI['panel2'], foreground=RI['cyan'],
            bordercolor=RI['border'], arrowcolor=RI['amber'],
            font=('Courier New', 10)
        )


# ══════════════════════════════════════════════════════════════════════════════
#  小部件工厂
# ══════════════════════════════════════════════════════════════════════════════
def ri_label(parent, text, style='TLabel', **kw):
    return ttk.Label(parent, text=text, style=style, **kw)

def ri_btn(parent, text, cmd, style='TButton', **kw):
    return ttk.Button(parent, text=text, command=cmd, style=style, **kw)

def ri_entry(parent, textvariable=None, width=24, **kw):
    return ttk.Entry(parent, textvariable=textvariable, width=width, style='TEntry', **kw)

def ri_sep(parent, orient='horizontal'):
    return ttk.Separator(parent, orient=orient, style='TSeparator')


# ══════════════════════════════════════════════════════════════════════════════
#  主界面
# ══════════════════════════════════════════════════════════════════════════════
class NetworkAnalyzerGUI:

    ASCII_HEADER = (
        "╔══════════════════════════════════════════════════════════════╗\n"
        "║  ██████╗ ██╗  ██╗ ██████╗ ██████╗ ███████╗███████╗          ║\n"
        "║  ██╔══██╗██║  ██║██╔═══██╗██╔══██╗██╔════╝██╔════╝          ║\n"
        "║  ██████╔╝███████║██║   ██║██║  ██║█████╗  ███████╗          ║\n"
        "║  ██╔══██╗██╔══██║██║   ██║██║  ██║██╔══╝  ╚════██║          ║\n"
        "║  ██║  ██║██║  ██║╚██████╔╝██████╔╝███████╗███████║          ║\n"
        "║  ╚═╝  ╚═╝╚═╝  ╚═╝ ╚═════╝ ╚═════╝ ╚══════╝╚══════╝ ISLAND  ║\n"
        "║                                                              ║\n"
        "║   >> NETWORK SECURITY CENTER  //  TACTICAL ANALYSIS v2.0 << ║\n"
        "║   >> 罗德岛网络安全中心 // 战术流量分析系统                       ║\n"
        "╚══════════════════════════════════════════════════════════════╝\n"
    )

    def __init__(self, root: tk.Tk):
        self.root = root
        self.root.title("Rhodes Island — Network Tactical Command")
        self.root.geometry("1280x820")
        self.root.minsize(1024, 680)
        self.root.configure(bg=RI['bg'])

        RITheme.apply(root)

        # 子进程 & 队列
        self.process = None
        self.output_queue = queue.Queue()
        self.running = True

        # 状态
        self.data_file    = tk.StringVar(value="network_data.csv")
        self.graph_built  = False
        self.node_list    = []

        # 构建界面
        self._build_header()
        self._build_menu()
        self._build_toolbar()
        self._build_main()
        self._build_statusbar()
        self._build_shortcuts()

        # 启动输出轮询 & 时钟
        self._poll_output()
        self._tick_clock()

        # 自动加载
        self.root.after(300, self._auto_load)

    # ── 标题栏 ──────────────────────────────────────────────────────────────
    def _build_header(self):
        hdr = tk.Frame(self.root, bg=RI['panel'], height=50)
        hdr.pack(fill='x', side='top')
        hdr.pack_propagate(False)

        # 左侧
        left = tk.Frame(hdr, bg=RI['panel'])
        left.pack(side='left', fill='y', padx=12)

        # 菱形 logo
        logo_canvas = tk.Canvas(left, width=32, height=32, bg=RI['panel'],
                                highlightthickness=0)
        logo_canvas.pack(side='left', padx=(0, 10), pady=9)
        logo_canvas.create_polygon(16,2, 30,16, 16,30, 2,16,
                                   fill=RI['amber'], outline='')
        logo_canvas.create_text(16, 16, text='RI', fill='#000',
                                font=('Courier New', 9, 'bold'))

        tk.Label(left, text='RHODES ISLAND  TACTICAL COMMAND',
                 bg=RI['panel'], fg=RI['amber'],
                 font=('Courier New', 13, 'bold')).pack(side='left', pady=4)
        tk.Label(left, text='  //  网络安全中心  //  v2.0',
                 bg=RI['panel'], fg=RI['text_dim'],
                 font=('Courier New', 9)).pack(side='left', pady=4)

        # 右侧状态徽章
        right = tk.Frame(hdr, bg=RI['panel'])
        right.pack(side='right', padx=16, fill='y')

        self._stat_node = self._header_badge(right, '0', 'NODES')
        self._stat_edge = self._header_badge(right, '0', 'EDGES')
        self._stat_clock = self._header_badge(right, '--:--:--', 'LOCAL TIME')

        # 顶部分隔线（amber）
        tk.Frame(self.root, bg=RI['amber'], height=2).pack(fill='x')

    def _header_badge(self, parent, val, lbl):
        sep = tk.Frame(parent, bg=RI['border'], width=1)
        sep.pack(side='left', fill='y', padx=10)
        frame = tk.Frame(parent, bg=RI['panel'])
        frame.pack(side='left', pady=8)
        val_lbl = tk.Label(frame, text=val, bg=RI['panel'], fg=RI['cyan'],
                           font=('Courier New', 16, 'bold'))
        val_lbl.pack()
        tk.Label(frame, text=lbl, bg=RI['panel'], fg=RI['text_dim'],
                 font=('Courier New', 8)).pack()
        return val_lbl

    # ── 菜单 ─────────────────────────────────────────────────────────────────
    def _build_menu(self):
        menubar = tk.Menu(self.root, bg=RI['panel'], fg=RI['text'],
                          activebackground=RI['select'], activeforeground=RI['amber'],
                          relief='flat', bd=0)

        def add_menu(label, items):
            m = tk.Menu(menubar, tearoff=0, bg=RI['panel2'], fg=RI['text'],
                        activebackground=RI['select'], activeforeground=RI['amber'],
                        relief='flat')
            for item in items:
                if item is None:
                    m.add_separator()
                else:
                    m.add_command(label=item[0], command=item[1])
            menubar.add_cascade(label=label, menu=m)

        add_menu('[ FILE ]', [
            ('Open Data File  (Ctrl+O)', self.open_file),
            ('Reload          (Ctrl+R)', self.reload_data),
            None,
            ('Exit            (Ctrl+Q)', self.quit_app),
        ])
        add_menu('[ ANALYSIS ]', [
            ('Summary         (Ctrl+1)', self.run_summary),
            ('Traffic Rank    (Ctrl+2)', self.run_rank),
            ('HTTPS Nodes     (Ctrl+3)', self.run_https),
            ('Suspect Nodes   (Ctrl+4)', self.run_suspect),
            ('Star Topology   (Ctrl+5)', self.run_star),
            None,
            ('Path Finder     (Ctrl+P)', self.open_path_dialog),
            ('Security Rule   (Ctrl+L)', self.open_rule_dialog),
        ])
        add_menu('[ VISUALIZE ]', [
            ('Subgraph View   (Ctrl+V)', self.open_visualize_dialog),
            None,
            ('生成 HTML 分析报告 (Ctrl+H)', self.generate_html_report),
        ])
        add_menu('[ HELP ]', [
            ('Manual          (F1)',      self.show_help),
            ('About',                     self.show_about),
        ])

        self.root.config(menu=menubar)

    # ── 工具栏 ───────────────────────────────────────────────────────────────
    def _build_toolbar(self):
        bar = tk.Frame(self.root, bg=RI['panel'], height=40)
        bar.pack(fill='x')
        bar.pack_propagate(False)
        tk.Frame(self.root, bg=RI['border'], height=1).pack(fill='x')

        # 文件路径
        tk.Label(bar, text=' FILE:', bg=RI['panel'], fg=RI['text_dim'],
                 font=('Courier New', 9)).pack(side='left', padx=(10,4))
        ri_entry(bar, textvariable=self.data_file, width=32
                 ).pack(side='left', padx=(0, 4), pady=6)

        ri_btn(bar, '▸ LOAD',    self.reload_data,  'Cyan.TButton'
               ).pack(side='left', padx=2)
        ri_btn(bar, '◉ BUILD',   self.build_graph,  'TButton'
               ).pack(side='left', padx=2)
        ri_btn(bar, '⟳ RELOAD',  self.reload_data,  'TButton'
               ).pack(side='left', padx=2)

        tk.Frame(bar, bg=RI['border'], width=1).pack(side='left', fill='y', padx=8)

        ri_btn(bar, '① SUMMARY', self.run_summary,  'TButton').pack(side='left', padx=2)
        ri_btn(bar, '② RANK',    self.run_rank,     'TButton').pack(side='left', padx=2)
        ri_btn(bar, '③ HTTPS',   self.run_https,    'TButton').pack(side='left', padx=2)
        ri_btn(bar, '④ SUSPECT', self.run_suspect,  'Accent.TButton').pack(side='left', padx=2)
        ri_btn(bar, '⑤ STAR',    self.run_star,     'TButton').pack(side='left', padx=2)

        tk.Frame(bar, bg=RI['border'], width=1).pack(side='left', fill='y', padx=8)
        ri_btn(bar, '◈ VISUALIZE', self.open_visualize_dialog, 'Cyan.TButton'
               ).pack(side='left', padx=2)
        ri_btn(bar, '⊞ HTML REPORT', self.generate_html_report, 'Cyan.TButton'
               ).pack(side='left', padx=2)

        # 右侧连接状态
        self._conn_dot = tk.Label(bar, text='●', bg=RI['panel'], fg=RI['red'],
                                  font=('Courier New', 12))
        self._conn_dot.pack(side='right', padx=(0,6))
        self._conn_label = tk.Label(bar, text='OFFLINE', bg=RI['panel'],
                                    fg=RI['text_dim'], font=('Courier New', 9))
        self._conn_label.pack(side='right')

    # ── 主体 ─────────────────────────────────────────────────────────────────
    def _build_main(self):
        pane = tk.PanedWindow(self.root, orient='horizontal',
                              bg=RI['bg'], sashwidth=4,
                              sashrelief='flat', bd=0,
                              sashpad=0)
        pane.pack(fill='both', expand=True, padx=0, pady=0)

        # ─── 左侧输出区 ───────────────────────────────────────────────────
        left = tk.Frame(pane, bg=RI['bg'])
        pane.add(left, minsize=600)

        # 标签页
        nb = ttk.Notebook(left, style='TNotebook')
        nb.pack(fill='both', expand=True, padx=6, pady=6)

        # Tab 1: 输出
        out_tab = tk.Frame(nb, bg=RI['bg'])
        nb.add(out_tab, text='▶  ANALYSIS OUTPUT')

        # 输出头
        out_hdr = tk.Frame(out_tab, bg=RI['panel'])
        out_hdr.pack(fill='x')
        tk.Label(out_hdr, text='// STREAM OUTPUT //',
                 bg=RI['panel'], fg=RI['amber'],
                 font=('Courier New', 9, 'bold')).pack(side='left', padx=10, pady=4)
        ri_btn(out_hdr, '× CLEAR', self.clear_output, 'TButton'
               ).pack(side='right', padx=6, pady=3)

        # 文本框
        txt_frame = tk.Frame(out_tab, bg=RI['bg'])
        txt_frame.pack(fill='both', expand=True)

        self.output_text = tk.Text(
            txt_frame,
            bg=RI['bg'], fg=RI['text'],
            insertbackground=RI['amber'],
            selectbackground=RI['select'],
            font=('Courier New', 10),
            wrap='word', relief='flat', bd=0,
            padx=10, pady=8,
            state='disabled'
        )
        vsb = ttk.Scrollbar(txt_frame, orient='vertical',
                            command=self.output_text.yview,
                            style='Vertical.TScrollbar')
        self.output_text.config(yscrollcommand=vsb.set)
        vsb.pack(side='right', fill='y')
        self.output_text.pack(fill='both', expand=True)

        # 文本标签配置
        self.output_text.tag_config('banner',  foreground=RI['amber'],
                                    font=('Courier New', 10, 'bold'))
        self.output_text.tag_config('cmd',     foreground=RI['cyan'])
        self.output_text.tag_config('success', foreground=RI['green'])
        self.output_text.tag_config('warn',    foreground=RI['amber'])
        self.output_text.tag_config('error',   foreground=RI['red'])
        self.output_text.tag_config('title',   foreground=RI['amber'],
                                    font=('Courier New', 10, 'bold'))
        self.output_text.tag_config('data',    foreground='#8abcdc')
        self.output_text.tag_config('dim',     foreground=RI['text_dim'])

        # 右键菜单
        ctx = tk.Menu(self.output_text, tearoff=0, bg=RI['panel2'], fg=RI['text'],
                      activebackground=RI['select'], activeforeground=RI['amber'])
        ctx.add_command(label='复制', command=self._copy_text)
        ctx.add_command(label='全选', command=self._select_all)
        ctx.add_separator()
        ctx.add_command(label='清空', command=self.clear_output)
        self.output_text.bind('<Button-3>', lambda e: ctx.tk_popup(e.x_root, e.y_root))

        # Tab 2: 命令行
        cmd_tab = tk.Frame(nb, bg=RI['bg'])
        nb.add(cmd_tab, text='⌨  COMMAND LINE')
        self._build_cmd_tab(cmd_tab)

        # ─── 右侧控制区 ──────────────────────────────────────────────────
        right = tk.Frame(pane, bg=RI['panel'], width=290)
        pane.add(right, minsize=250)

        self._build_right_panel(right)

    def _build_cmd_tab(self, parent):
        """命令行标签页"""
        tk.Label(parent, text='// DIRECT COMMAND INPUT //', bg=RI['bg'],
                 fg=RI['text_dim'], font=('Courier New', 9)).pack(
            anchor='w', padx=10, pady=(8,2))

        cmd_frame = tk.Frame(parent, bg=RI['bg'])
        cmd_frame.pack(fill='x', padx=6, pady=4)

        self.cmd_var = tk.StringVar()
        cmd_entry = ri_entry(cmd_frame, textvariable=self.cmd_var, width=50)
        cmd_entry.pack(side='left', fill='x', expand=True, padx=(0,4))
        cmd_entry.bind('<Return>', lambda e: self._send_raw_cmd())

        ri_btn(cmd_frame, '▸ SEND', self._send_raw_cmd, 'Cyan.TButton').pack(side='left')

        tk.Label(parent, text='// COMMAND HISTORY //', bg=RI['bg'],
                 fg=RI['text_dim'], font=('Courier New', 9)).pack(
            anchor='w', padx=10, pady=(8,2))

        self.cmd_history = tk.Listbox(
            parent,
            bg=RI['panel2'], fg=RI['cyan'],
            selectbackground=RI['select'], selectforeground=RI['amber'],
            font=('Courier New', 10), relief='flat', bd=0,
            highlightthickness=0
        )
        self.cmd_history.pack(fill='both', expand=True, padx=6, pady=(0,6))
        self.cmd_history.bind('<Double-Button-1>', self._recall_cmd)

    def _build_right_panel(self, parent):
        """右侧面板"""

        # ── 节点选择 ─────────────────────────────────────
        nf = ttk.LabelFrame(parent, text='◈  NODE INTEL', padding=8)
        nf.pack(fill='x', padx=6, pady=(8,4))

        ri_label(nf, 'SELECT TARGET NODE:', 'Dim.TLabel').pack(anchor='w')

        self.node_var   = tk.StringVar()
        self.node_combo = ttk.Combobox(nf, textvariable=self.node_var,
                                       style='TCombobox', width=26)
        self.node_combo.pack(fill='x', pady=(4, 8))

        btn_grid = tk.Frame(nf, bg=RI['panel'])
        btn_grid.pack(fill='x')
        for i, (txt, cmd) in enumerate([
            ('EDGES',     self.show_node_edges),
            ('VISUALIZE', self.visualize_node),
            ('DEGREE',    self.show_node_degree),
            ('COMPONENT', self.show_component),
        ]):
            r, c = divmod(i, 2)
            b = ri_btn(btn_grid, txt, cmd, 'TButton')
            b.grid(row=r, column=c, padx=2, pady=2, sticky='ew')
        btn_grid.columnconfigure(0, weight=1)
        btn_grid.columnconfigure(1, weight=1)

        # ── 路径查找 ─────────────────────────────────────
        pf = ttk.LabelFrame(parent, text='▸▸  PATH FINDER', padding=8)
        pf.pack(fill='x', padx=6, pady=4)

        ri_label(pf, 'SOURCE IP:', 'Dim.TLabel').pack(anchor='w')
        self.path_src = tk.StringVar()
        ri_entry(pf, textvariable=self.path_src).pack(fill='x', pady=(2,6))

        ri_label(pf, 'DESTINATION IP:', 'Dim.TLabel').pack(anchor='w')
        self.path_dst = tk.StringVar()
        ri_entry(pf, textvariable=self.path_dst).pack(fill='x', pady=(2,6))

        ri_btn(pf, '◉  FIND PATH', self.run_path, 'Cyan.TButton').pack(fill='x')

        # ── 快速操作 ─────────────────────────────────────
        qf = ttk.LabelFrame(parent, text='⚡  QUICK OPS', padding=8)
        qf.pack(fill='x', padx=6, pady=4)

        ri_btn(qf, '  LIST ALL NODES', self.list_nodes, 'TButton').pack(fill='x', pady=2)
        ri_btn(qf, '  OPEN RULE CHECK', self.open_rule_dialog, 'TButton').pack(fill='x', pady=2)
        ri_btn(qf, '⚠ SUSPECT SCAN', self.run_suspect, 'Accent.TButton').pack(fill='x', pady=2)

        # ── 系统信息 ─────────────────────────────────────
        sf = ttk.LabelFrame(parent, text='◉  SYSTEM', padding=8)
        sf.pack(fill='x', padx=6, pady=4)

        self._sys_rows = {}
        for key, val, tag in [
            ('ENGINE',  'C++17 BACKEND', 'info'),
            ('STATUS',  'OFFLINE',        'warn'),
            ('PHYSICS', 'READY',          'info'),
        ]:
            row = tk.Frame(sf, bg=RI['panel'])
            row.pack(fill='x', pady=1)
            tk.Label(row, text=key, bg=RI['panel'], fg=RI['text_dim'],
                     font=('Courier New', 9), width=10, anchor='w').pack(side='left')
            lbl = tk.Label(row, text=val, bg=RI['panel'],
                           fg=RI['amber'] if tag=='warn' else RI['cyan'],
                           font=('Courier New', 9, 'bold'))
            lbl.pack(side='right')
            self._sys_rows[key] = lbl

    # ── 状态栏 ───────────────────────────────────────────────────────────────
    def _build_statusbar(self):
        tk.Frame(self.root, bg=RI['border'], height=1).pack(fill='x')
        bar = tk.Frame(self.root, bg=RI['bg'], height=22)
        bar.pack(fill='x')
        bar.pack_propagate(False)

        self._status_dot = tk.Label(bar, text='●', bg=RI['bg'], fg=RI['text_dim'],
                                    font=('Courier New', 9))
        self._status_dot.pack(side='left', padx=(10,4))
        self._status_msg = tk.Label(bar, text='SYSTEM READY', bg=RI['bg'],
                                    fg=RI['text_dim'], font=('Courier New', 9))
        self._status_msg.pack(side='left')

        # 快捷键提示
        hints = [('Ctrl+O','OPEN'),('Ctrl+R','RELOAD'),
                 ('Ctrl+1','SUMMARY'),('Ctrl+2','RANK'),
                 ('Ctrl+4','SUSPECT'),('Ctrl+P','PATH'),
                 ('Ctrl+V','VISUAL'),('Ctrl+H','HTML'),('F1','HELP')]
        hint_text = '  '.join(f'{k}={v}' for k,v in hints)
        tk.Label(bar, text=hint_text, bg=RI['bg'], fg=RI['text_dim'],
                 font=('Courier New', 8)).pack(side='right', padx=10)

    # ── 快捷键 ───────────────────────────────────────────────────────────────
    def _build_shortcuts(self):
        def bind(key, func):
            for k in [key.lower(), key.upper()]:
                self.root.bind_all(f'<Control-{k}>', lambda e, f=func: f())
        bind('o', self.open_file)
        bind('r', self.reload_data)
        bind('q', self.quit_app)
        bind('p', self.open_path_dialog)
        bind('l', self.open_rule_dialog)
        bind('v', self.open_visualize_dialog)
        bind('h', self.generate_html_report)
        self.root.bind_all('<Control-1>', lambda e: self.run_summary())
        self.root.bind_all('<Control-2>', lambda e: self.run_rank())
        self.root.bind_all('<Control-3>', lambda e: self.run_https())
        self.root.bind_all('<Control-4>', lambda e: self.run_suspect())
        self.root.bind_all('<Control-5>', lambda e: self.run_star())
        self.root.bind_all('<F1>',        lambda e: self.show_help())

    # ══════════════════════════════════════════════════════════════════════════
    #  时钟 & 轮询
    # ══════════════════════════════════════════════════════════════════════════
    def _tick_clock(self):
        self._stat_clock.config(
            text=datetime.now().strftime('%H:%M:%S'))
        if self.running:
            self.root.after(1000, self._tick_clock)

    def _poll_output(self):
        try:
            while True:
                line = self.output_queue.get_nowait()
                self._append_output(line)
        except queue.Empty:
            pass
        if self.running:
            self.root.after(80, self._poll_output)

    # ══════════════════════════════════════════════════════════════════════════
    #  输出工具
    # ══════════════════════════════════════════════════════════════════════════
    def _append_output(self, text, tag=None):
        self.output_text.config(state='normal')

        # 自动着色
        if tag:
            self.output_text.insert('end', text, tag)
        elif text.startswith('>'):
            self.output_text.insert('end', text, 'cmd')
        elif '====' in text or '──' in text:
            self.output_text.insert('end', text, 'title')
        elif '警告' in text or 'WARNING' in text:
            self.output_text.insert('end', text, 'warn')
        elif '错误' in text or '失败' in text or 'ERROR' in text:
            self.output_text.insert('end', text, 'error')
        elif '成功' in text or 'SUCCESS' in text or '加载' in text:
            self.output_text.insert('end', text, 'success')
        elif text.strip().startswith('╔') or text.strip().startswith('║') or text.strip().startswith('╚'):
            self.output_text.insert('end', text, 'banner')
        else:
            self.output_text.insert('end', text)

        self.output_text.see('end')
        self.output_text.config(state='disabled')

    def _append(self, text, tag=None):
        """公共快捷调用"""
        self._append_output(text, tag)

    def set_status(self, msg, level='info'):
        colors = {'info': RI['text_dim'], 'ok': RI['green'],
                  'warn': RI['amber'],   'err': RI['red']}
        self._status_msg.config(text=msg, fg=colors.get(level, RI['text_dim']))

    def clear_output(self):
        self.output_text.config(state='normal')
        self.output_text.delete('1.0', 'end')
        self.output_text.config(state='disabled')

    def _copy_text(self):
        try:
            self.root.clipboard_clear()
            self.root.clipboard_append(
                self.output_text.get(tk.SEL_FIRST, tk.SEL_LAST))
        except tk.TclError:
            pass

    def _select_all(self):
        self.output_text.tag_add(tk.SEL, '1.0', 'end')

    # ══════════════════════════════════════════════════════════════════════════
    #  子进程管理
    # ══════════════════════════════════════════════════════════════════════════
    def _start_process(self):
        exe = 'network_analyzer.exe' if os.name == 'nt' else './network_analyzer'
        if not os.path.exists(exe):
            self._append('// COMPILING C++ BACKEND...\n', 'warn')
            flags  = '-O2 -std=c++17'
            extra  = '-static' if os.name == 'nt' else ''
            out    = 'network_analyzer.exe' if os.name == 'nt' else 'network_analyzer'
            result = subprocess.run(
                f'g++ {flags} {extra} -o {out} network_analyzer.cpp',
                shell=True, capture_output=True, text=True)
            if result.returncode != 0:
                self._append(f'// COMPILE ERROR:\n{result.stderr}\n', 'error')
                return
            self._append('// COMPILE: OK\n', 'success')

        try:
            self.process = subprocess.Popen(
                [exe], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                stderr=subprocess.PIPE, text=True, bufsize=1,
                encoding='utf-8', errors='replace'
            )
            threading.Thread(target=self._read_stdout, daemon=True).start()
            self._set_online(True)
        except Exception as e:
            self._append(f'// PROCESS START FAILED: {e}\n', 'error')

    def _read_stdout(self):
        while self.process and self.process.poll() is None:
            try:
                line = self.process.stdout.readline()
                if line:
                    self.output_queue.put(line)
            except Exception:
                break
        self._set_online(False)

    def _stop_process(self):
        if self.process:
            try:
                self.process.terminate()
                self.process.wait(timeout=2)
            except Exception:
                self.process.kill()
            self.process = None
        self._set_online(False)

    def _set_online(self, online: bool):
        """更新连接状态 UI"""
        def _update():
            if online:
                self._conn_dot.config(fg=RI['green'])
                self._conn_label.config(text='ONLINE', fg=RI['green'])
                self._sys_rows['STATUS'].config(text='ONLINE', fg=RI['green'])
            else:
                self._conn_dot.config(fg=RI['red'])
                self._conn_label.config(text='OFFLINE', fg=RI['red'])
                self._sys_rows['STATUS'].config(text='OFFLINE', fg=RI['red'])
        self.root.after(0, _update)

    def send_command(self, cmd: str):
        if not self.process or self.process.poll() is not None:
            self._start_process()
            time.sleep(0.4)
        if self.process:
            try:
                self.process.stdin.write(cmd + '\n')
                self.process.stdin.flush()
                self._append(f'> {cmd}\n', 'cmd')
                # 记录历史
                self.cmd_history.insert('end', cmd)
                if self.cmd_history.size() > 50:
                    self.cmd_history.delete(0)
            except Exception as e:
                self._append(f'// CMD ERROR: {e}\n', 'error')

    def _send_raw_cmd(self):
        cmd = self.cmd_var.get().strip()
        if cmd:
            self.send_command(cmd)
            self.cmd_var.set('')

    def _recall_cmd(self, event):
        sel = self.cmd_history.curselection()
        if sel:
            self.cmd_var.set(self.cmd_history.get(sel[0]))

    # ══════════════════════════════════════════════════════════════════════════
    #  文件操作
    # ══════════════════════════════════════════════════════════════════════════
    def open_file(self):
        path = filedialog.askopenfilename(
            title='[ RHODES ISLAND ] — SELECT DATA FILE',
            filetypes=[('CSV', '*.csv'), ('All', '*.*')]
        )
        if path:
            self.data_file.set(path)
            self.reload_data()

    def reload_data(self):
        path = self.data_file.get().strip()
        if not os.path.exists(path):
            self._ri_error(f'FILE NOT FOUND:\n{path}')
            return
        self.clear_output()
        self._append_output(self.ASCII_HEADER, 'banner')
        self._append(f'// LOADING: {path}\n', 'warn')
        self._stop_process()
        self._start_process()
        self.send_command(f'load {path}')
        self.send_command('build')
        self.graph_built = True
        self.set_status(f'LOADED: {path}', 'ok')
        # 异步更新节点列表
        self.root.after(1500, self._refresh_node_list)

    def build_graph(self):
        if not self.graph_built:
            self.send_command('build')
            self.graph_built = True

    def _auto_load(self):
        if os.path.exists(self.data_file.get()):
            self.reload_data()
        else:
            self._append_output(self.ASCII_HEADER, 'banner')
            self._append('// SYSTEM READY — AWAITING DATA FILE...\n', 'dim')

    # ══════════════════════════════════════════════════════════════════════════
    #  分析指令
    # ══════════════════════════════════════════════════════════════════════════
    def run_summary(self):
        self._ensure_loaded(); self.send_command('summary')

    def run_rank(self):
        self._ensure_loaded(); self.send_command('rank')

    def run_https(self):
        self._ensure_loaded(); self.send_command('https')

    def run_star(self):
        self._ensure_loaded()
        self._ri_dialog('STAR TOPOLOGY SCAN', [
            ('MIN LEAF NODES:', 'int', 20, (1, 100))
        ], lambda v: self.send_command(f'star {v[0]}'))

    def run_suspect(self):
        self._ensure_loaded()
        self._ri_dialog('SUSPECT NODE SCAN', [
            ('THRESHOLD (0.0–1.0):', 'float', 0.8, (0.1, 1.0)),
            ('TOP N RESULTS:',       'int',   20,  (1,   100)),
        ], lambda v: self.send_command(f'suspect {v[0]} {v[1]}'))

    def run_path(self):
        src = self.path_src.get().strip()
        dst = self.path_dst.get().strip()
        if not src or not dst:
            self._ri_warn('Please enter SOURCE and DESTINATION IP.')
            return
        self.send_command(f'path {src} {dst}')

    def open_path_dialog(self):
        self._ri_dialog('PATH FINDER', [
            ('SOURCE IP:',      'str', '', None),
            ('DESTINATION IP:', 'str', '', None),
        ], lambda v: self.send_command(f'path {v[0]} {v[1]}'))

    def open_rule_dialog(self):
        win = self._ri_window('SECURITY RULE CHECK', 420, 300)
        entries = {}
        for label, default in [
            ('TARGET IP:',    ''),
            ('RANGE START:',  ''),
            ('RANGE END:',    ''),
        ]:
            tk.Label(win, text=label, bg=RI['panel'], fg=RI['text_dim'],
                     font=('Courier New', 10)).pack(anchor='w', padx=20, pady=(10,2))
            var = tk.StringVar(value=default)
            ri_entry(win, textvariable=var, width=28).pack(padx=20)
            entries[label] = var

        tk.Label(win, text='MODE:', bg=RI['panel'], fg=RI['text_dim'],
                 font=('Courier New', 10)).pack(anchor='w', padx=20, pady=(10,2))
        mode = tk.StringVar(value='1')
        tk.Radiobutton(win, text='禁止与范围内通信 (mode=1)', variable=mode, value='1',
                       bg=RI['panel'], fg=RI['cyan'], selectcolor=RI['panel'],
                       activebackground=RI['panel'],
                       font=('Courier New', 9)).pack(anchor='w', padx=20)
        tk.Radiobutton(win, text='禁止与范围外通信 (mode=2)', variable=mode, value='2',
                       bg=RI['panel'], fg=RI['cyan'], selectcolor=RI['panel'],
                       activebackground=RI['panel'],
                       font=('Courier New', 9)).pack(anchor='w', padx=20)

        def ok():
            t = list(entries.values())[0].get()
            s = list(entries.values())[1].get()
            e = list(entries.values())[2].get()
            win.destroy()
            self.send_command(f'rule {t} {s} {e} {mode.get()}')
        ri_btn(win, '◉  EXECUTE CHECK', ok, 'Cyan.TButton').pack(pady=16)

    def open_visualize_dialog(self):
        if not VISUALIZE_AVAILABLE:
            self._ri_error('visualize.py 模块未找到，请确保其在同目录下。')
            return
        self._ri_dialog('SUBGRAPH VISUALIZER', [
            ('CENTER IP:',        'str', '', None),
            ('DEPTH (1–5):',      'int', 2, (1, 5)),
        ], lambda v: self._do_visualize(v[0], int(v[1])))

    # ══════════════════════════════════════════════════════════════════════════
    #  节点操作
    # ══════════════════════════════════════════════════════════════════════════
    def list_nodes(self):
        self._ensure_loaded(); self.send_command('nodes')

    def show_node_edges(self):
        ip = self.node_var.get().strip()
        if ip: self.send_command(f'edges {ip}')

    def visualize_node(self):
        ip = self.node_var.get().strip()
        if ip: self._do_visualize(ip)

    def show_node_degree(self):
        ip = self.node_var.get().strip()
        if ip: self.send_command(f'degree {ip}')

    def show_component(self):
        ip = self.node_var.get().strip()
        if ip: self.send_command(f'component {ip}')

    def _refresh_node_list(self):
        """通过 nodes 命令后解析输出来填充 Combobox —— 简单地直接发命令"""
        if not self.graph_built:
            return
        # 改用直接内置逻辑：发 nodes 命令，输出会被解析
        # （如需真正填充需要拦截输出，这里先占位）
        pass

    # ══════════════════════════════════════════════════════════════════════════
    #  可视化
    # ══════════════════════════════════════════════════════════════════════════
    def _do_visualize(self, center_ip: str, depth: int = 2):
        """
        可视化指定 IP 的子图。

        修复原版竞态 Bug：
          原版直接从主交互进程的 stdout 读取 JSON，但同时有后台线程也在
          持续读取同一个 stdout，导致 JSON 被截断或丢失。

        修复方案：
          为每次可视化请求独立启动一个短生命周期的 C++ 子进程，
          用 communicate() 安全地收集完整输出，完全隔离于主进程。
          主进程不受任何影响，GUI 依然响应。
        """
        if not center_ip:
            self._ri_warn('请输入中心 IP 地址。')
            return

        data_file = self.data_file.get().strip()
        if not os.path.exists(data_file):
            self._ri_warn(f'数据文件不存在，请先加载数据。\n{data_file}')
            return

        if not VISUALIZE_AVAILABLE:
            self._ri_error('visualize.py 未找到，请确保其与 gui_interface.py 在同一目录。')
            return

        self._append(f'// SUBGRAPH QUERY: {center_ip}  depth={depth}\n', 'warn')

        def _worker():
            try:
                # ── 1. 确定可执行路径 ──────────────────────────────────────
                exe = 'network_analyzer.exe' if os.name == 'nt' else './network_analyzer'
                if not os.path.exists(exe):
                    self.output_queue.put('// VISUAL ERROR: C++ binary not found\n')
                    return

                # ── 2. 独立子进程，发送三条命令后退出 ─────────────────────
                #    load → build → subgraph <ip> <depth> → exit
                #    使用 communicate() 一次性获取完整 stdout，无竞态风险
                cmds = (
                    f'load {data_file}\n'
                    f'build\n'
                    f'subgraph {center_ip} {depth}\n'
                    f'exit\n'
                )
                result = subprocess.run(
                    [exe],
                    input=cmds,
                    capture_output=True,
                    text=True,
                    encoding='utf-8',
                    errors='replace',
                    timeout=30,          # 最长等待 30 秒
                )
                raw_out = result.stdout

                # ── 3. 从完整输出中提取 JSON ───────────────────────────────
                json_str = GraphVisualizer._extract_json(raw_out)
                if not json_str:
                    self.output_queue.put(
                        f'// VISUAL: No JSON found for {center_ip} — '
                        f'IP may not exist in dataset\n'
                    )
                    return

                # ── 4. 用 networkx 构建图并生成 sigma.js HTML ──────────────
                safe_ip = center_ip.replace('.', '-').replace(':', '_')
                out_name = f'subgraph_{safe_ip}_d{depth}.html'

                viz  = GraphVisualizer(output_dir='output')
                html = viz.create_from_cpp_output(
                    json_str,
                    title       = f'罗德岛战术拓扑 — {center_ip}',
                    output_html = out_name,
                    center_ip   = center_ip,
                )

                if html:
                    webbrowser.open(f'file://{html.absolute()}')
                    self.output_queue.put(
                        f'// VISUAL OPENED: {html}\n'
                    )
                    self.output_queue.put(
                        f'// networkx graph: nodes={json_str.count(chr(34)+"id"+chr(34))}'
                        f'  file={out_name}\n'
                    )
                else:
                    self.output_queue.put('// VISUAL: HTML generation failed\n')

            except subprocess.TimeoutExpired:
                self.output_queue.put('// VISUAL ERROR: timeout (>30s)\n')
            except Exception as ex:
                self.output_queue.put(f'// VISUAL ERROR: {ex}\n')

        threading.Thread(target=_worker, daemon=True).start()

    # ══════════════════════════════════════════════════════════════════════════
    #  帮助 & 关于
    # ══════════════════════════════════════════════════════════════════════════
    # ══════════════════════════════════════════════════════════════════════════
    #  生成 HTML 可视化报告（硬编码数据集，不依赖 C++ 后端）
    # ══════════════════════════════════════════════════════════════════════════
    def generate_html_report(self):
        """
        直接从硬编码数据集生成完整 HTML 分析报告，
        包含：统计摘要、流量排名、HTTPS节点、可疑节点、星型拓扑、
        以及 Top-3 中心节点的交互式 sigma.js 网络子图。
        生成的 HTML 文件保存到当前目录并自动在浏览器打开。
        """
        if not DATASET_VIZ_AVAILABLE:
            self._ri_error(
                'DatasetVisualizer 未找到\n'
                '请确保 visualize.py 在同目录下且包含 DatasetVisualizer 类。'
            )
            return

        self._append('// HTML REPORT: 正在生成可视化报告...\n', 'warn')

        def _worker():
            try:
                from datetime import datetime
                ts = datetime.now().strftime('%Y%m%d_%H%M%S')
                out_name = f'ri_visualization_{ts}.html'

                viz  = DatasetVisualizer()
                path = viz.generate_full_html(
                    output_path=out_name,
                    open_browser=True,
                )
                self.output_queue.put(
                    f'// HTML REPORT GENERATED: {path.absolute()}\n'
                )
                self.output_queue.put(
                    f'// Nodes={viz.total_nodes}  Edges={viz.total_edges}'
                    f'  Traffic={viz.total_bytes/1024/1024:.1f}MB\n'
                )
            except Exception as ex:
                self.output_queue.put(f'// HTML REPORT ERROR: {ex}\n')

        import threading
        threading.Thread(target=_worker, daemon=True).start()

    def show_help(self):

        win = self._ri_window('OPERATOR MANUAL', 560, 520)
        txt = tk.Text(win, bg=RI['bg'], fg=RI['text'], font=('Courier New', 10),
                      wrap='word', relief='flat', bd=0, padx=16, pady=12,
                      state='disabled')
        txt.pack(fill='both', expand=True, padx=6, pady=6)

        manual = """
╔══════════════════════════════════════════════════════╗
║   RHODES ISLAND  //  OPERATOR MANUAL                 ║
╚══════════════════════════════════════════════════════╝

[ GETTING STARTED ]
  1. 点击工具栏 "▸ LOAD" 或 Ctrl+O 选择 CSV 数据文件
  2. 系统自动编译并启动 C++ 后端，加载并构建图
  3. 使用快速操作按钮或菜单执行各类分析

[ DATA FORMAT ]  CSV 文件格式（首行为表头）：
  source_ip, dest_ip, protocol, src_port,
  dst_port, data_bytes, duration_sec

[ ANALYSIS MODULES ]
  ① SUMMARY   — 数据集节点/边/协议基本统计
  ② RANK      — 节点总流量降序排名
  ③ HTTPS     — 筛选 TCP:443 相关节点排名
  ④ SUSPECT   — 发出流量占比超阈值节点检测
  ⑤ STAR      — 星型拓扑中心节点检测

[ PATH ANALYSIS ]
  输入源 IP 和目的 IP，同时输出：
  • 最小拥塞路径（Dijkstra）
  • 最少跳数路径（BFS）
  并对两条路径进行量化比较

[ SECURITY RULE ]
  Mode 1 — 禁止目标与指定 IP 范围内通信
  Mode 2 — 禁止目标与指定 IP 范围外通信
  检出所有违规会话并逐条列出

[ VISUALIZATION ]
  Ctrl+V → 输入中心 IP 和深度（1-5）
  系统自动在浏览器打开交互式战术拓扑图
  支持：节点点击、缩放、导出PNG、异常扫描

[ KEYBOARD SHORTCUTS ]
  Ctrl+O  打开文件      Ctrl+R  重新加载
  Ctrl+Q  退出          Ctrl+1  基本统计
  Ctrl+2  节点排名      Ctrl+3  HTTPS节点
  Ctrl+4  可疑节点      Ctrl+5  星型拓扑
  Ctrl+P  路径查找      Ctrl+V  可视化
  F1      帮助手册

// END OF MANUAL
"""
        txt.config(state='normal')
        txt.insert('1.0', manual)
        txt.config(state='disabled')

    def show_about(self):
        self._ri_info(
            'RHODES ISLAND — Network Tactical Command v2.0\n\n'
            'Architecture: C++17 Backend + Python Frontend\n'
            'Visualization: vis.js Tactical Display\n'
            'Framework: tkinter\n\n'
            '罗德岛网络安全中心 // 流量分析与异常检测系统\n'
            'Rhodes Island Network Security Center'
        )

    # ══════════════════════════════════════════════════════════════════════════
    #  工具对话框
    # ══════════════════════════════════════════════════════════════════════════
    def _ri_window(self, title: str, w: int, h: int) -> tk.Toplevel:
        win = tk.Toplevel(self.root)
        win.title(f'[ RI ] {title}')
        win.geometry(f'{w}x{h}')
        win.configure(bg=RI['panel'])
        win.transient(self.root)
        win.grab_set()

        hdr = tk.Frame(win, bg=RI['amber'], height=3)
        hdr.pack(fill='x')
        tk.Label(win, text=f'// {title} //',
                 bg=RI['panel'], fg=RI['amber'],
                 font=('Courier New', 11, 'bold')).pack(pady=(14, 6))
        tk.Frame(win, bg=RI['border'], height=1).pack(fill='x', padx=20)
        return win

    def _ri_dialog(self, title: str, fields: list, callback):
        """通用参数对话框：
           fields = [(label, type, default, range_or_None), ...]
        """
        w = 360
        h = 80 + len(fields) * 72 + 60
        win = self._ri_window(title, w, h)
        vars_ = []

        for label, ftype, default, rng in fields:
            tk.Label(win, text=label, bg=RI['panel'], fg=RI['text_dim'],
                     font=('Courier New', 10)).pack(anchor='w', padx=24, pady=(10, 2))
            if ftype == 'int':
                var = tk.IntVar(value=default)
                lo, hi = rng
                ttk.Spinbox(win, from_=lo, to=hi, textvariable=var,
                            width=14, style='TSpinbox').pack(padx=24, anchor='w')
            elif ftype == 'float':
                var = tk.DoubleVar(value=default)
                lo, hi = rng
                ttk.Spinbox(win, from_=lo, to=hi, increment=0.1,
                            textvariable=var, width=14,
                            style='TSpinbox').pack(padx=24, anchor='w')
            else:
                var = tk.StringVar(value=default)
                ri_entry(win, textvariable=var, width=26).pack(padx=24, anchor='w')
            vars_.append(var)

        def ok():
            win.destroy()
            callback([v.get() for v in vars_])

        ri_btn(win, '◉  CONFIRM', ok, 'Cyan.TButton').pack(pady=16)

    def _ri_info(self, msg):
        messagebox.showinfo('[ RI ]', msg)

    def _ri_warn(self, msg):
        messagebox.showwarning('[ RI ] WARNING', msg)

    def _ri_error(self, msg):
        messagebox.showerror('[ RI ] ERROR', msg)

    # ══════════════════════════════════════════════════════════════════════════
    #  内部工具
    # ══════════════════════════════════════════════════════════════════════════
    def _ensure_loaded(self):
        if not self.graph_built:
            self.reload_data()

    def quit_app(self):
        self.running = False
        self._stop_process()
        try:
            self.root.quit()
            self.root.destroy()
        except Exception:
            pass


# ══════════════════════════════════════════════════════════════════════════════
#  入口
# ══════════════════════════════════════════════════════════════════════════════
def main():
    root = tk.Tk()
    app  = NetworkAnalyzerGUI(root)
    root.protocol('WM_DELETE_WINDOW', app.quit_app)
    try:
        root.mainloop()
    except KeyboardInterrupt:
        app.quit_app()


if __name__ == '__main__':
    main()