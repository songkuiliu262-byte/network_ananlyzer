# Rhodes Island — Network Tactical Command

```
╔══════════════════════════════════════════════════════════════╗
║  ██████╗ ██╗  ██╗ ██████╗ ██████╗ ███████╗███████╗          ║
║  ██╔══██╗██║  ██║██╔═══██╗██╔══██╗██╔════╝██╔════╝          ║
║  ██████╔╝███████║██║   ██║██║  ██║█████╗  ███████╗          ║
║  ██╔══██╗██╔══██║██║   ██║██║  ██║██╔══╝  ╚════██║          ║
║  ██║  ██║██║  ██║╚██████╔╝██████╔╝███████╗███████║          ║
║  ╚═╝  ╚═╝╚═╝  ╚═╝ ╚═════╝ ╚═════╝ ╚══════╝╚══════╝ ISLAND  ║
║                                                              ║
║   >> NETWORK SECURITY CENTER  //  TACTICAL ANALYSIS v2.0 << ║
╚══════════════════════════════════════════════════════════════╝
```

罗德岛网络安全中心 — 战术流量分析系统。基于 **C++17 后端 + Python 前端**的网络流量分析工具，支持图结构分析、路径查找、安全规则检测与交互式拓扑可视化。

---

## 系统架构

```
network_analyzer.cpp   — C++17 分析后端（核心计算引擎）
GUI_interface.py       — Python tkinter 图形界面（战术指挥台）
visualize.py           — Python 可视化模块（sigma.js 交互拓扑图）
network_data.csv       — 网络流量数据集（示例）
```

三者协作关系：GUI 启动后自动编译并调用 C++ 后端处理分析请求，将结果以 JSON 格式传回，再交由可视化模块渲染为交互式 HTML 拓扑图并在浏览器打开。

---

## 功能模块

### 数据分析（C++ 后端）

| 命令 | 功能 |
|------|------|
| `summary` | 数据集基本统计（节点数、边数、协议分布） |
| `rank [topN]` | 节点总流量降序排名（默认前 20） |
| `https [topN]` | TCP:443 HTTPS 节点流量排名 |
| `suspect <thr> [topN]` | 可疑节点检测（发出流量占比超阈值） |
| `star [minLeaf]` | 星型拓扑中心节点检测 |
| `path <src> <dst>` | 双路径查找：最小拥塞（Dijkstra）+ 最少跳数（BFS） |
| `rule <ip> <s> <e> <mode>` | 安全规则违规检查（禁止/仅允许指定 IP 范围通信） |
| `edges <ip> [max]` | 节点通信详情 |
| `degree <ip>` | 节点度数查询 |
| `component <ip>` | 并查集连通分量查询 |
| `subgraph <ip> [depth]` | 导出子图 JSON（供可视化调用） |

### 图形界面（Python GUI）

- 暗色战术风格 tkinter 界面（1280×820）
- 一键加载 CSV 数据文件，自动编译启动 C++ 后端
- 所有分析功能通过按钮或快捷键触发，结果实时输出到战术终端
- 集成可视化入口，支持输入中心 IP 和 BFS 深度生成子图

### 交互式可视化（Python + sigma.js）

- 基于 **sigma.js v2 + graphology + ForceAtlas2** 的 WebGL 拓扑渲染
- 生成独立 HTML 文件，无需服务器，浏览器直接打开
- 支持节点悬停详情、缩放平移、异常节点自动扫描标红
- Python 侧同步使用 **networkx + 并查集**做图结构分析（与 C++ 逻辑对应）

---

## 数据格式

CSV 文件首行为表头，格式如下：

```
Source,Destination,Protocol,SrcPort,DstPort,DataSize,Duration
112.65.219.203,183.94.22.40,17,1113,52500,156,120.492
...
```

| 字段 | 类型 | 说明 |
|------|------|------|
| `Source` | string | 源 IP 地址 |
| `Destination` | string | 目的 IP 地址 |
| `Protocol` | int | 协议号（6=TCP，17=UDP） |
| `SrcPort` | int | 源端口 |
| `DstPort` | int | 目的端口 |
| `DataSize` | long long | 数据量（字节） |
| `Duration` | double | 会话持续时间（秒） |

---

## 环境要求

### C++ 后端
- 操作系统：**Windows**（依赖 `windows.h`）
- 编译器：支持 C++17 的 MSVC 或 MinGW

### Python 前端
- Python 3.8+
- 依赖库：

```bash
pip install networkx
```

> `tkinter` 为 Python 标准库，通常随 Python 安装自带。

---

## 编译 & 运行

### 第一步：编译 C++ 后端

**MSVC（Visual Studio 开发者命令提示符）：**
```bash
cl /EHsc /std:c++17 /O2 network_analyzer.cpp /Fe:network_analyzer.exe
```

**MinGW（g++）：**
```bash
g++ -std=c++17 -O2 -o network_analyzer.exe network_analyzer.cpp
```

### 第二步：启动图形界面

```bash
python GUI_interface.py
```

GUI 启动后会自动检测并调用编译好的 `network_analyzer.exe`，默认尝试加载 `network_data.csv`。

### 独立运行可视化模块（可选）

```bash
python visualize.py
```

会使用内置测试数据生成拓扑图并在浏览器打开。

---

## 快捷键

| 快捷键 | 功能 |
|--------|------|
| `Ctrl+O` | 打开 CSV 数据文件 |
| `Ctrl+R` | 重新加载数据 |
| `Ctrl+1` | 基本统计 (summary) |
| `Ctrl+2` | 节点流量排名 (rank) |
| `Ctrl+3` | HTTPS 节点排名 (https) |
| `Ctrl+4` | 可疑节点检测 (suspect) |
| `Ctrl+5` | 星型拓扑检测 (star) |
| `Ctrl+P` | 路径查找 (path) |
| `Ctrl+V` | 交互式可视化 |
| `Ctrl+Q` | 退出 |
| `F1` | 操作手册 |

---

## 核心算法说明

- **并查集（Union-Find）**：路径压缩 + 按秩合并，C++ 与 Python 双端均有实现，用于快速定位节点所在连通分量
- **Dijkstra**：以拥塞度（字节/秒）为权重，查找两点间最小拥塞路径
- **BFS**：查找最少跳数路径，并与 Dijkstra 结果进行量化对比
- **ForceAtlas2**：浏览器端力导向布局算法，节点初始位置由 Python 按度数分层预计算
- **安全规则检测**：将 IP 转为 32 位无符号整数进行范围比对，支持"禁止范围内通信"和"仅允许范围内通信"两种模式
