#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <unordered_map>
#include <set>
#include <queue>
#include <algorithm>
#include <iomanip>
#include <climits>
#include <cmath>
#include <windows.h>
#include <cstring>

using namespace std;

// 原始网络流记录
struct NetworkFlow {
    string source;       //源 IP
    string destination;  //目的 IP
    int    protocol;     //协议编号
    int    srcPort;      //源端口
    int    destPort;     //目的端口
    long long dataSize;  //数据大小（B）
    double    duration;  //会话持续时间
};

// 图中两节点之间的有向边信息
struct EdgeInfo {
    long long totalData;       // 合并后总流量
    double    totalDuration;   // 合并后总持续时间
    int       sessionCount;    // 合并的会话数
    // 按协议细分的流量与时间
    map<int, long long> protoData;
    map<int, double>    protoDuration;

    EdgeInfo() : totalData(0), totalDuration(0.0), sessionCount(0) {}//初始值设置

    // 拥塞度 = 总流量 / 总时间（字节/秒），时间为 0 则视为极大
    double congestion() const {
        if (totalDuration <= 0.0) return 1e18;
        return (double)totalData / totalDuration;
    }
};

// 节点流量统计
struct NodeTraffic {
    string    ip;
    long long totalData    = 0;
    long long sentData     = 0;
    long long receivedData = 0;
    int       flowCount    = 0;
};

// 可疑节点信息
struct MaliciousNodeInfo {
    string    ip;
    long long totalData;
    long long sentData;
    long long receivedData;
    double    sentRatio;      // 百分比
    double    receivedRatio;
    int       flowCount;
};

// 并查集，用于快速找到子图
class UnionFind {
private:
    unordered_map<string, string> parent;
    unordered_map<string, int> rank;

public:
    string find(const string& x) {
        if (parent.find(x) == parent.end()) {
            parent[x] = x;
            rank[x] = 0;
            return x;
        }
        if (parent[x] != x) {
            parent[x] = find(parent[x]);
        }
        return parent[x];
    }

    void unite(const string& x, const string& y) {
        string rootX = find(x);
        string rootY = find(y);
        
        if (rootX == rootY) return;
        
        if (rank[rootX] < rank[rootY]) {
            parent[rootX] = rootY;
        } else if (rank[rootX] > rank[rootY]) {
            parent[rootY] = rootX;
        } else {
            parent[rootY] = rootX;
            rank[rootX]++;
        }
    }

    unordered_map<string, vector<string>> getComponents() {
        unordered_map<string, vector<string>> components;
        for (const auto& kv : parent) {
            string root = find(kv.first);
            components[root].push_back(kv.first);
        }
        return components;
    }

    void clear() {
        parent.clear();
        rank.clear();
    }
};

// 将 "a.b.c.d" 转换为 32 位无符号整数
unsigned int ipToUint(const string& ip) {
    unsigned int result = 0;
    int shift = 24;
    stringstream ss(ip);
    string token;
    while (getline(ss, token, '.')) {
        try {
            int val = stoi(token);
            result |= ((unsigned int)val & 0xFF) << shift;
            shift -= 8;
        } catch (...) {
            return 0;
        }
    }
    return result;
}

// 解析一行 CSV,排除特殊符号干扰
vector<string> parseLine(const string& line) {
    vector<string> result;
    string field;
    bool inQuotes = false;
    for (char c : line) {
        if (c == '"') {
            inQuotes = !inQuotes;
        } else if (c == ',' && !inQuotes) {
            result.push_back(field);
            field.clear();
        } else if (c != '\r') {
            field += c;
        }
    }
    result.push_back(field);
    return result;
}

int toInt(const string& s) {
    if (s.empty()) return 0;
    try { return stoi(s); } catch (...) { return 0; }
}

long long toLongLong(const string& s) {
    if (s.empty()) return 0;
    try { return stoll(s); } catch (...) { return 0; }
}

double toDouble(const string& s) {
    if (s.empty()) return 0.0;
    try { return stod(s); } catch (...) { return 0.0; }
}

class NetworkAnalyzer {
private:
    vector<NetworkFlow> flows;
    unordered_map<string, unordered_map<string, EdgeInfo>> adjList;
    set<string> allNodes;
    UnionFind uf;
    bool ufBuilt;

    vector<string> getNeighbors(const string& ip) const {
        vector<string> result;
        auto it = adjList.find(ip);
        if (it != adjList.end()) {
            for (const auto& kv : it->second)
                result.push_back(kv.first);
        }
        return result;
    }

    // 节点流量统计
    unordered_map<string, NodeTraffic> computeNodeStats() const {
        unordered_map<string, NodeTraffic> stats;
        for (const auto& flow : flows) {
            NodeTraffic& src  = stats[flow.source];
            src.ip = flow.source;
            src.sentData  += flow.dataSize;
            src.totalData += flow.dataSize;
            src.flowCount++;

            NodeTraffic& dst  = stats[flow.destination];
            dst.ip = flow.destination;
            dst.receivedData += flow.dataSize;
            dst.totalData    += flow.dataSize;
            dst.flowCount++;
        }
        return stats;
    }

public:
    NetworkAnalyzer() : ufBuilt(false) {}

    bool loadFromFile(const string& filename) {
        ifstream file(filename);
        if (!file.is_open()) {
            cerr << "错误：无法打开文件 " << filename << endl;
            return false;
        }

        string line;
        bool firstLine = true;
        int lineNum = 0;

        while (getline(file, line)) {
            lineNum++;
            if (line.empty() || line == "\r") continue;

            vector<string> fields = parseLine(line);

            if (firstLine) {
                firstLine = false;
                continue; // 跳过表头
            }
            if ((int)fields.size() < 7) {
                cerr << "警告：第 " << lineNum << " 行字段数不足，已跳过\n";
                continue;
            }

            NetworkFlow flow;
            flow.source      = fields[0];
            flow.destination = fields[1];
            flow.protocol    = toInt(fields[2]);
            flow.srcPort     = toInt(fields[3]);
            flow.destPort    = toInt(fields[4]);
            flow.dataSize    = toLongLong(fields[5]);
            flow.duration    = toDouble(fields[6]);

            flows.push_back(flow);
        }
        file.close();
        cout << "成功加载 " << flows.size() << " 条网络流记录\n";
        return true;
    }

    void buildGraph() {
        adjList.clear();
        allNodes.clear();
        uf.clear();
        ufBuilt = false;

        for (const auto& flow : flows) {
            allNodes.insert(flow.source);
            allNodes.insert(flow.destination);

            EdgeInfo& edge = adjList[flow.source][flow.destination];
            edge.totalData     += flow.dataSize;
            edge.totalDuration += flow.duration;
            edge.sessionCount++;
            edge.protoData[flow.protocol]    += flow.dataSize;
            edge.protoDuration[flow.protocol]+= flow.duration;
        }

        cout << "图构建完成：节点数 = " << allNodes.size()
             << "，有向边数 = ";
        int edgeCnt = 0;
        for (const auto& kv : adjList) edgeCnt += (int)kv.second.size();
        cout << edgeCnt << "\n";
    }

    void buildUnionFind() {
        if (ufBuilt) return;
        
        for (const auto& kv1 : adjList) {
            const string& u = kv1.first;
            for (const auto& kv2 : kv1.second) {
                const string& v = kv2.first;
                uf.unite(u, v);
            }
        }
        ufBuilt = true;
        cout << "并查集构建完成\n";
    }

    // 获取指定节点所在的子图
    unordered_map<string, vector<pair<string, EdgeInfo>>> getSubgraph(const string& centerIP, int depth = 2) {
        unordered_map<string, vector<pair<string, EdgeInfo>>> subgraph;
        
        if (allNodes.find(centerIP) == allNodes.end()) {
            return subgraph;
        }

        // BFS 获取指定深度的节点
        unordered_map<string, int> dist;
        queue<string> q;
        
        dist[centerIP] = 0;
        q.push(centerIP);
        
        while (!q.empty()) {
            string u = q.front();
            q.pop();
            
            int currentDist = dist[u];
            if (currentDist >= depth) continue;
            
            auto it = adjList.find(u);
            if (it == adjList.end()) continue;
            
            for (const auto& kv : it->second) {
                const string& v = kv.first;
                const EdgeInfo& edge = kv.second;
                
                // 添加到子图
                subgraph[u].push_back({v, edge});
                
                if (dist.find(v) == dist.end()) {
                    dist[v] = currentDist + 1;
                    q.push(v);
                }
            }
        }
        
        // 添加反向边，确保子图完整
        for (const auto& kv1 : adjList) {
            const string& u = kv1.first;
            if (dist.find(u) == dist.end()) continue;
            
            for (const auto& kv2 : kv1.second) {
                const string& v = kv2.first;
                const EdgeInfo& edge = kv2.second;
                
                if (dist.find(v) != dist.end() && subgraph[u].empty()) {
                    subgraph[u].push_back({v, edge});
                }
            }
        }
        
        return subgraph;
    }

    // 导出子图为JSON格式（用于可视化）
    string exportSubgraphToJSON(const string& centerIP, int depth = 2) {
        auto subgraph = getSubgraph(centerIP, depth);
        
        if (subgraph.empty()) {
            return "{}";
        }
        
        stringstream json;
        json << "{\n";
        json << "  \"nodes\": [\n";
        
        // 收集所有节点
        set<string> nodes;
        nodes.insert(centerIP);
        for (const auto& kv : subgraph) {
            nodes.insert(kv.first);
            for (const auto& edge : kv.second) {
                nodes.insert(edge.first);
            }
        }
        
        // 输出节点
        bool firstNode = true;
        for (const string& node : nodes) {
            if (!firstNode) json << ",\n";
            firstNode = false;
            
            json << "    {";
            json << "\"id\": \"" << node << "\", ";
            json << "\"label\": \"" << node << "\", ";
            json << "\"isCenter\": " << (node == centerIP ? "true" : "false");
            json << "}";
        }
        json << "\n  ],\n";
        
        // 输出边
        json << "  \"edges\": [\n";
        bool firstEdge = true;
        set<pair<string, string>> edgeSet;
        
        for (const auto& kv : subgraph) {
            const string& src = kv.first;
            for (const auto& edge : kv.second) {
                const string& dst = edge.first;
                const EdgeInfo& info = edge.second;
                
                // 避免重复边
                pair<string, string> edgeKey = {src, dst};
                if (edgeSet.count(edgeKey)) continue;
                edgeSet.insert(edgeKey);
                
                if (!firstEdge) json << ",\n";
                firstEdge = false;
                
                json << "    {";
                json << "\"source\": \"" << src << "\", ";
                json << "\"target\": \"" << dst << "\", ";
                json << "\"weight\": " << info.totalData << ", ";
                json << "\"dataSize\": " << info.totalData << ", ";
                json << "\"duration\": " << info.totalDuration << ", ";
                json << "\"sessions\": " << info.sessionCount;
                json << "}";
            }
        }
        json << "\n  ]\n";
        json << "}\n";
        
        return json.str();
    }

    void printNodeTrafficRanking(int topN = 20) {
        auto statsMap = computeNodeStats();
        vector<NodeTraffic> nodes;
        for (auto& kv : statsMap) nodes.push_back(kv.second);

        sort(nodes.begin(), nodes.end(),
             [](const NodeTraffic& a, const NodeTraffic& b){
                 return a.totalData > b.totalData;
             });

        cout << "\n┌──────────────────────────────────────────────────────────────┐\n║  ▸ NODE TRAFFIC RANKING  //  节点流量排名（降序）              ║\n└──────────────────────────────────────────────────────────────┘" << "\n";
        cout << "共 " << nodes.size() << " 个节点\n";
        cout << setw(4)  << "排名"
             << setw(18) << "IP地址"
             << setw(14) << "总流量(B)"
             << setw(12) << "发送量(B)"
             << setw(12) << "接收量(B)"
             << setw(8)  << "流数量" << "\n";
        cout << string(68, '-') << "\n";

        int limit = min(topN, (int)nodes.size());
        for (int i = 0; i < limit; i++) {
            const auto& n = nodes[i];
            cout << setw(4)  << (i + 1)
                 << setw(18) << n.ip
                 << setw(14) << n.totalData
                 << setw(12) << n.sentData
                 << setw(12) << n.receivedData
                 << setw(8)  << n.flowCount << "\n";
        }
    }

    //筛选http相关报文
    void printHTTPSNodesRanking(int topN = 20) {
        unordered_map<string, NodeTraffic> statsMap;

        for (const auto& flow : flows) {
            bool isHTTPS = (flow.protocol == 6 && flow.destPort == 443);
            if (!isHTTPS) continue;

            NodeTraffic& src = statsMap[flow.source];
            src.ip = flow.source;
            src.sentData  += flow.dataSize;
            src.totalData += flow.dataSize;
            src.flowCount++;

            NodeTraffic& dst = statsMap[flow.destination];
            dst.ip = flow.destination;
            dst.receivedData += flow.dataSize;
            dst.totalData    += flow.dataSize;
            dst.flowCount++;
        }

        vector<NodeTraffic> nodes;
        for (auto& kv : statsMap) nodes.push_back(kv.second);
        sort(nodes.begin(), nodes.end(),
             [](const NodeTraffic& a, const NodeTraffic& b){
                 return a.totalData > b.totalData;
             });

        long long total = 0;
        for (const auto& n : nodes) total += n.totalData;

        cout << "\n┌──────────────────────────────────────────────────────────────┐\n║  ▸ HTTPS NODE RANKING  //  HTTPS 相关节点流量排名              ║\n└──────────────────────────────────────────────────────────────┘" << "\n";
        cout << "参与 HTTPS 连接的节点数：" << nodes.size() << "\n";
        cout << setw(4)  << "排名"
             << setw(18) << "IP地址"
             << setw(14) << "总流量(B)"
             << setw(8)  << "占比"
             << setw(12) << "发送量(B)"
             << setw(12) << "接收量(B)"
             << setw(8)  << "流数量" << "\n";
        cout << string(76, '-') << "\n";

        int limit = min(topN, (int)nodes.size());
        for (int i = 0; i < limit; i++) {
            const auto& n = nodes[i];
            double pct = (total > 0) ? n.totalData * 100.0 / total : 0.0;
            cout << setw(4)  << (i + 1)
                 << setw(18) << n.ip
                 << setw(14) << n.totalData
                 << setw(7)  << fixed << setprecision(2) << pct << "%"
                 << setw(12) << n.sentData
                 << setw(12) << n.receivedData
                 << setw(8)  << n.flowCount << "\n";
        }
    }

    void printSuspiciousNodesRanking(double threshold = 0.8, int topN = 20) {
        auto statsMap = computeNodeStats();
        vector<MaliciousNodeInfo> suspects;

        for (const auto& kv : statsMap) {
            const NodeTraffic& n = kv.second;
            if (n.totalData <= 0) continue;
            double ratio = (double)n.sentData / n.totalData;
            if (ratio > threshold) {
                MaliciousNodeInfo info;
                info.ip            = n.ip;
                info.totalData     = n.totalData;
                info.sentData      = n.sentData;
                info.receivedData  = n.receivedData;
                info.sentRatio     = ratio * 100.0;
                info.receivedRatio = 100.0 - info.sentRatio;
                info.flowCount     = n.flowCount;
                suspects.push_back(info);
            }
        }

        sort(suspects.begin(), suspects.end(),
             [](const MaliciousNodeInfo& a, const MaliciousNodeInfo& b){
                 return a.totalData > b.totalData;
             });

        cout << "\n┌──────────────────────────────────────────────────────────────┐\n║  ▸ SUSPECT NODE SCAN  //  可疑节点检测                         ║\n║  THRESHOLD: 发出流量占比 > "
             << fixed << setprecision(0) << threshold * 100 << "% \n└──────────────────────────────────────────────────────────────┘" << "\n";
        cout << "发现 " << suspects.size() << " 个可疑节点\n";

        if (suspects.empty()) return;

        cout << setw(4)  << "排名"
             << setw(18) << "IP地址"
             << setw(14) << "总流量(B)"
             << setw(10) << "发出占比"
             << setw(12) << "发送量(B)"
             << setw(12) << "接收量(B)"
             << setw(8)  << "流数量" << "\n";
        cout << string(78, '-') << "\n";

        int limit = min(topN, (int)suspects.size());
        for (int i = 0; i < limit; i++) {
            const auto& s = suspects[i];
            cout << setw(4)  << (i + 1)
                 << setw(18) << s.ip
                 << setw(14) << s.totalData
                 << setw(9)  << fixed << setprecision(2) << s.sentRatio << "%"
                 << setw(12) << s.sentData
                 << setw(12) << s.receivedData
                 << setw(8)  << s.flowCount << "\n";
        }

        // 找出发出占比最高节点
        auto it = max_element(suspects.begin(), suspects.end(),
            [](const MaliciousNodeInfo& a, const MaliciousNodeInfo& b){
                return a.sentRatio < b.sentRatio;
            });
        cout << "\n发出流量占比最高节点：" << it->ip
             << "（" << fixed << setprecision(2) << it->sentRatio << "%）\n";
    }
    
    // Dijkstra算法，寻找两节点间拥塞程度最小的路径，并同时给出跳数
    double dijkstraMinCongestion(const string& src, const string& dst,
                                  vector<string>& path) {
        if (adjList.find(src) == adjList.end() && src != dst) {
            return -1.0;
        }

        // dist[ip] = 到 src 的最小累积拥塞度
        unordered_map<string, double> dist;
        unordered_map<string, string> prev;
        for (const auto& node : allNodes) dist[node] = 1e18;
        dist[src] = 0.0;

        // 优先队列：(距离, ip)
        priority_queue<pair<double,string>,
                       vector<pair<double,string>>,
                       greater<>> pq;
        pq.push({0.0, src});

        while (!pq.empty()) {
            auto [d, u] = pq.top(); pq.pop();
            if (d > dist[u] + 1e-9) continue;
            if (u == dst) break;

            auto it = adjList.find(u);
            if (it == adjList.end()) continue;
            for (const auto& kv : it->second) {
                const string&   v    = kv.first;
                const EdgeInfo& edge = kv.second;
                double w = edge.congestion();
                if (dist[u] + w < dist[v]) {
                    dist[v] = dist[u] + w;
                    prev[v] = u;
                    pq.push({dist[v], v});
                }
            }
        }

        if (dist[dst] >= 1e17) return -1.0;

        // 还原路径
        path.clear();
        for (string cur = dst; cur != src; cur = prev[cur]) {
            path.push_back(cur);
            if (prev.find(cur) == prev.end()) { path.clear(); return -1.0; }
        }
        path.push_back(src);
        reverse(path.begin(), path.end());
        return dist[dst];
    }

    // 广度优先搜索，寻找两节点间条数最短的路径，并同时给出拥塞程度
    int bfsMinHops(const string& src, const string& dst,
                   vector<string>& path) {
        if (src == dst) { path = {src}; return 0; }

        unordered_map<string, string> prev;
        set<string> visited;
        queue<string> q;
        q.push(src);
        visited.insert(src);

        while (!q.empty()) {
            string u = q.front(); q.pop();
            auto it = adjList.find(u);
            if (it == adjList.end()) continue;
            for (const auto& kv : it->second) {
                const string& v = kv.first;
                if (!visited.count(v)) {
                    visited.insert(v);
                    prev[v] = u;
                    if (v == dst) {
                        // 还原路径
                        path.clear();
                        for (string cur = dst; cur != src; cur = prev[cur])
                            path.push_back(cur);
                        path.push_back(src);
                        reverse(path.begin(), path.end());
                        return (int)path.size() - 1;
                    }
                    q.push(v);
                }
            }
        }
        return -1; // 不可达
    }

    // 对外接口：查找两路径并对比输出
    void findAndComparePaths(const string& src, const string& dst) {
        cout << "\n┌──────────────────────────────────────────────────────────────┐\n║  ▸ PATH ANALYSIS  //  " << src << " → " << dst << "\n└──────────────────────────────────────────────────────────────┘" << "\n";

        if (!allNodes.count(src)) {
            cout << "源节点 " << src << " 不存在于图中\n"; return;
        }
        if (!allNodes.count(dst)) {
            cout << "目的节点 " << dst << " 不存在于图中\n"; return;
        }

        //最小拥塞路径
        vector<string> congPath;
        double congValue = dijkstraMinCongestion(src, dst, congPath);
        cout << "\n【最小拥塞路径】\n";
        if (congValue < 0) {
            cout << "  不可达\n";
        } else {
            cout << "  路径：";
            for (int i = 0; i < (int)congPath.size(); i++) {
                if (i) cout << " -> ";
                cout << congPath[i];
            }
            cout << "\n  跳数：" << (int)congPath.size() - 1
                 << "  总拥塞度：" << fixed << setprecision(2) << congValue << " B/s\n";
        }

        //最少跳数路径
        vector<string> hopPath;
        int hops = bfsMinHops(src, dst, hopPath);
        cout << "\n【最少跳数路径】\n";
        if (hops < 0) {
            cout << "  不可达\n";
        } else {
            cout << "  路径：";
            for (int i = 0; i < (int)hopPath.size(); i++) {
                if (i) cout << " -> ";
                cout << hopPath[i];
            }
            cout << "\n  跳数：" << hops << "\n";

            // 计算该路径的拥塞度
            double totalCong = 0;
            for (int i = 0; i + 1 < (int)hopPath.size(); i++) {
                auto it1 = adjList.find(hopPath[i]);
                if (it1 != adjList.end()) {
                    auto it2 = it1->second.find(hopPath[i+1]);
                    if (it2 != it1->second.end())
                        totalCong += it2->second.congestion();
                }
            }
            cout << "  总拥塞度：" << fixed << setprecision(2) << totalCong << " B/s\n";
        }

        // 对比
        if (congValue >= 0 && hops >= 0) {
            cout << "\n【对比】最少拥塞路径跳数="
                 << (int)congPath.size()-1 << "，最少跳数路径拥塞="
                 << fixed << setprecision(2);
            // 计算最少跳路径的拥塞
            double hcong = 0;
            for (int i = 0; i+1 < (int)hopPath.size(); i++) {
                auto it1 = adjList.find(hopPath[i]);
                if (it1 != adjList.end()) {
                    auto it2 = it1->second.find(hopPath[i+1]);
                    if (it2 != it1->second.end())
                        hcong += it2->second.congestion();
                }
            }
            cout << hcong << " B/s\n";
        }
    }

    void detectStarTopology(int minLeaves = 20) {
        cout << "\n┌──────────────────────────────────────────────────────────────┐\n║  ▸ STAR TOPOLOGY DETECTION  //  星型拓扑结构检测               ║\n└──────────────────────────────────────────────────────────────┘\n║  THRESHOLD: min leaves >= "
             << minLeaves << "）==========" << "\n";

        // 统计每个节点的所有邻居（出+入）
        unordered_map<string, set<string>> neighbors; // 无向邻接
        for (const auto& kv1 : adjList) {
            const string& u = kv1.first;
            for (const auto& kv2 : kv1.second) {
                const string& v = kv2.first;
                neighbors[u].insert(v);
                neighbors[v].insert(u);
            }
        }
        
        //寻找星形节点
        int starCount = 0;
        for (const auto& kv : neighbors) {
            const string&      center    = kv.first;
            const set<string>& connected = kv.second;

            if ((int)connected.size() < minLeaves) continue;

            // 检查所有邻居是否只与 center 相连（即度数为 1 in 无向图中只有center）
            vector<string> leaves;
            for (const string& leaf : connected) {
                if (neighbors[leaf].size() == 1 &&
                    neighbors[leaf].count(center)) {
                    leaves.push_back(leaf);
                }
            }

            if ((int)leaves.size() >= minLeaves) {
                starCount++;
                cout << "\n中心节点：" << center
                     << "（叶节点数：" << leaves.size() << "）\n";
                cout << "叶节点列表：";
                for (int i = 0; i < (int)leaves.size(); i++) {
                    if (i) cout << "，";
                    cout << leaves[i];
                }
                cout << "\n";
            }
        }

        if (starCount == 0)
            cout << "未检测到满足条件的星型结构\n";
        else
            cout << "\n共检测到 " << starCount << " 个星型结构\n";
    }


    //对比检查安全规则，判断哪些通讯可达
    void checkSecurityRule(const string& targetIP,
                           const string& rangeStart,
                           const string& rangeEnd,
                           bool allowMode) {
        // allowMode = true  → 允许规则（range 内可访问，范围外违规）
        // allowMode = false → 禁止规则（range 内禁止，在范围内有会话则违规）

        unsigned int rStart = ipToUint(rangeStart);
        unsigned int rEnd   = ipToUint(rangeEnd);
        if (rStart > rEnd) swap(rStart, rEnd);

        cout << "\n┌──────────────────────────────────────────────────────────────┐\n║  ▸ SECURITY RULE CHECK  //  安全规则检查                       ║\n└──────────────────────────────────────────────────────────────┘" << "\n";
        cout << "目标IP：" << targetIP << "\n";
        cout << "范围：" << rangeStart << " ~ " << rangeEnd << "\n";
        cout << "规则类型：" << (allowMode ? "禁止访问范围外的地址" : "禁止访问范围内的地址") << "\n\n";

        int violationCount = 0;
        for (const auto& flow : flows) {
            // 找出与 targetIP 相关的会话
            bool involved = (flow.source == targetIP || flow.destination == targetIP);
            if (!involved) continue;

            const string& peer = (flow.source == targetIP) ? flow.destination : flow.source;
            unsigned int peerIP = ipToUint(peer);
            bool inRange = (peerIP >= rStart && peerIP <= rEnd);

            // 禁止模式在范围内则违规
            // 允许模式不在范围内则违规
            bool isViolation = allowMode ? !inRange : inRange;
            if (!isViolation) continue;

            violationCount++;
            cout << "违规会话 #" << violationCount << ": "
                 << flow.source << ":" << flow.srcPort
                 << " → "
                 << flow.destination << ":" << flow.destPort
                 << "  协议=" << flow.protocol
                 << "  数据=" << flow.dataSize << "B"
                 << "  时长=" << fixed << setprecision(3) << flow.duration << "s\n";
        }

        if (violationCount == 0)
            cout << "未发现违规会话\n";
        else
            cout << "\n共发现 " << violationCount << " 条违规会话\n";
    }

    void printNodeEdges(const string& ip, int maxEdges = 10) {
        cout << "\n┌──────────────────────────────────────────────────────────────┐\n║  ▸ NODE COMMS DETAIL  //  节点通信详情: " << ip << "\n└──────────────────────────────────────────────────────────────┘" << "\n";

        // 出边
        auto outIt = adjList.find(ip);
        if (outIt != adjList.end()) {
            cout << "出边（发出到其他节点）：\n";
            int cnt = 0;
            for (const auto& kv : outIt->second) {
                if (cnt++ >= maxEdges) { cout << "  ... 共 " << outIt->second.size() << " 条\n"; break; }
                const EdgeInfo& e = kv.second;
                cout << "  → " << kv.first
                     << "  总流量=" << e.totalData << "B"
                     << "  总时长=" << fixed << setprecision(2) << e.totalDuration << "s"
                     << "  拥塞=" << setprecision(2) << e.congestion() << "B/s"
                     << "  会话数=" << e.sessionCount << "\n";
            }
        }

        // 入边
        cout << "入边（从其他节点接收）：\n";
        int cnt = 0;
        for (const auto& kv1 : adjList) {
            if (kv1.first == ip) continue;
            auto it2 = kv1.second.find(ip);
            if (it2 != kv1.second.end()) {
                if (cnt++ >= maxEdges) { cout << "  ...\n"; break; }
                const EdgeInfo& e = it2->second;
                cout << "  ← " << kv1.first
                     << "  总流量=" << e.totalData << "B"
                     << "  总时长=" << fixed << setprecision(2) << e.totalDuration << "s\n";
            }
        }
    }

    void printSummary() {
        cout << "\n┌──────────────────────────────────────────────────────────────┐\n║  ▸ DATASET SUMMARY  //  数据集基本统计                         ║\n└──────────────────────────────────────────────────────────────┘" << "\n";
        cout << "原始流记录数：" << flows.size() << "\n";
        cout << "图节点数：    " << allNodes.size() << "\n";
        int edgeCnt = 0;
        for (const auto& kv : adjList) edgeCnt += (int)kv.second.size();
        cout << "图有向边数：  " << edgeCnt << "\n";

        // 协议分布
        map<int, int> protoCnt;
        long long totalBytes = 0;
        for (const auto& f : flows) {
            protoCnt[f.protocol]++;
            totalBytes += f.dataSize;
        }
        cout << "总流量：      " << totalBytes << " 字节\n";
        cout << "协议分布：\n";
        map<int,string> protoName = {{1,"ICMP"},{6,"TCP"},{17,"UDP"}};
        for (const auto& kv : protoCnt) {
            string name = protoName.count(kv.first) ? protoName[kv.first] : to_string(kv.first);
            cout << "  " << name << "(" << kv.first << "): "
                 << kv.second << " 条 ("
                 << fixed << setprecision(1)
                 << kv.second * 100.0 / flows.size() << "%)\n";
        }
    }

    // 获取节点列表（用于自动补全等）
    vector<string> getAllNodes() {
        return vector<string>(allNodes.begin(), allNodes.end());
    }

    // 获取并查集组件
    unordered_map<string, vector<string>> getComponents() {
        buildUnionFind();
        return uf.getComponents();
    }

    // 获取指定IP所在的组件
    vector<string> getComponent(const string& ip) {
        buildUnionFind();
        string root = uf.find(ip);
        auto components = uf.getComponents();
        return components[root];
    }

    // 获取节点度数
    int getNodeDegree(const string& ip) {
        int degree = 0;
        auto it = adjList.find(ip);
        if (it != adjList.end()) {
            degree += it->second.size(); // 出度
        }
        for (const auto& kv : adjList) {
            if (kv.second.find(ip) != kv.second.end()) {
                degree++; // 入度
            }
        }
        return degree;
    }
};

//命令行结构，可以与Python进行通讯，实现可视化GUI界面
void printHelp() {
    cout << "\n";
    cout << "╔══════════════════════════════════════════════════════════════╗\n";
    cout << "║   RHODES ISLAND  //  COMMAND REFERENCE                      ║\n";
    cout << "║   罗德岛战术指挥系统 — 命令手册                               ║\n";
    cout << "╠══════════════════════════════════════════════════════════════╣\n";
    cout << "║  [ DATA MANAGEMENT ]                                         ║\n";
    cout << "║    load <file>              加载 CSV 数据文件                  ║\n";
    cout << "║    build                    构建流量有向图                     ║\n";
    cout << "╠══════════════════════════════════════════════════════════════╣\n";
    cout << "║  [ ANALYSIS MODULES ]                                        ║\n";
    cout << "║    summary                  数据集基本统计                     ║\n";
    cout << "║    rank     [topN]          节点总流量排名（默认前20）           ║\n";
    cout << "║    https    [topN]          HTTPS 节点流量排名                 ║\n";
    cout << "║    suspect  <thr> [topN]    可疑节点检测（发出占比阈值）         ║\n";
    cout << "║    star     [minLeaf]       星型拓扑结构检测                    ║\n";
    cout << "╠══════════════════════════════════════════════════════════════╣\n";
    cout << "║  [ PATH ANALYSIS ]                                           ║\n";
    cout << "║    path <src> <dst>         最小拥塞 + 最少跳数双路径查找       ║\n";
    cout << "╠══════════════════════════════════════════════════════════════╣\n";
    cout << "║  [ SECURITY ]                                                ║\n";
    cout << "║    rule <ip> <s> <e> <mode> 安全规则违规检查                   ║\n";
    cout << "╠══════════════════════════════════════════════════════════════╣\n";
    cout << "║  [ NODE INTEL ]                                              ║\n";
    cout << "║    edges    <ip> [max]      节点通信详情                       ║\n";
    cout << "║    degree   <ip>            节点度数                           ║\n";
    cout << "║    component <ip>           所在连通分量                       ║\n";
    cout << "║    nodes                    列出全部节点                       ║\n";
    cout << "╠══════════════════════════════════════════════════════════════╣\n";
    cout << "║  [ VISUALIZATION ]                                           ║\n";
    cout << "║    subgraph <ip> [depth]    导出子图 JSON（供可视化模块调用）   ║\n";
    cout << "╠══════════════════════════════════════════════════════════════╣\n";
    cout << "║    help                     显示此帮助                        ║\n";
    cout << "║    exit / quit              退出系统                          ║\n";
    cout << "╚══════════════════════════════════════════════════════════════╝\n";
    cout << "\n";
}

int main(int argc, char* argv[]) {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    NetworkAnalyzer analyzer;
    bool graphBuilt = false;

        string defaultFile = "processed_data_balanced.csv"; // 在这里写死你的文件名
    if (analyzer.loadFromFile(defaultFile)) {
        analyzer.buildGraph();
        graphBuilt = true;
    } 
    // 如果命令行带了参数，则覆盖默认文件
    else if (argc > 1) {
    // 如果提供了命令行参数，尝试加载文件
    if (argc > 1) {
        string filename = argv[1];
        if (analyzer.loadFromFile(filename)) {
            analyzer.buildGraph();
            graphBuilt = true;
        }
    }

    // 交互模式
    string line;
    cout << "\n";
    cout << "╔══════════════════════════════════════════════════════════════╗\n";
    cout << "║  ██████╗ ██╗  ██╗ ██████╗ ██████╗ ███████╗███████╗         ║\n";
    cout << "║  ██╔══██╗██║  ██║██╔═══██╗██╔══██╗██╔════╝██╔════╝         ║\n";
    cout << "║  ██████╔╝███████║██║   ██║██║  ██║█████╗  ███████╗         ║\n";
    cout << "║  ██╔══██╗██╔══██║██║   ██║██║  ██║██╔══╝  ╚════██║         ║\n";
    cout << "║  ██║  ██║██║  ██║╚██████╔╝██████╔╝███████╗███████║         ║\n";
    cout << "║  ╚═╝  ╚═╝╚═╝  ╚═╝ ╚═════╝ ╚═════╝ ╚══════╝╚══════╝ ISLAND ║\n";
    cout << "╠══════════════════════════════════════════════════════════════╣\n";
    cout << "║  网络安全中心 // TACTICAL ANALYSIS SYSTEM ONLINE             ║\n";
    cout << "║  输入 'help' 查看命令  //  TYPE 'help' FOR COMMANDS          ║\n";
    cout << "╚══════════════════════════════════════════════════════════════╝\n";
    cout << "\n";
    
    while (true) {
        cout << "> ";
        if (!getline(cin, line)) break;
        if (line.empty()) continue;

        vector<string> args;
        stringstream ss(line);
        string token;
        while (ss >> token) {
            args.push_back(token);
        }

        if (args[0] == "exit" || args[0] == "quit") {
            break;
        } else if (args[0] == "help") {
            printHelp();
        } else if (args[0] == "load") {
            if (args.size() < 2) {
                cout << "用法: load <filename>\n";
            } else {
                if (analyzer.loadFromFile(args[1])) {
                    analyzer.buildGraph();
                    graphBuilt = true;
                }
            }
        } else if (args[0] == "build") {
            analyzer.buildGraph();
            graphBuilt = true;
        } else if (args[0] == "summary") {
            if (!graphBuilt) { cout << "请先加载数据并构建图\n"; continue; }
            analyzer.printSummary();
        } else if (args[0] == "rank") {
            if (!graphBuilt) { cout << "请先加载数据并构建图\n"; continue; }
            int topN = (args.size() > 1) ? stoi(args[1]) : 20;
            analyzer.printNodeTrafficRanking(topN);
        } else if (args[0] == "https") {
            if (!graphBuilt) { cout << "请先加载数据并构建图\n"; continue; }
            int topN = (args.size() > 1) ? stoi(args[1]) : 20;
            analyzer.printHTTPSNodesRanking(topN);
        } else if (args[0] == "suspect") {
            if (!graphBuilt) { cout << "请先加载数据并构建图\n"; continue; }
            double threshold = (args.size() > 1) ? stod(args[1]) : 0.8;
            int topN = (args.size() > 2) ? stoi(args[2]) : 20;
            analyzer.printSuspiciousNodesRanking(threshold, topN);
        } else if (args[0] == "path") {
            if (!graphBuilt) { cout << "请先加载数据并构建图\n"; continue; }
            if (args.size() < 3) {
                cout << "用法: path <src> <dst>\n";
            } else {
                analyzer.findAndComparePaths(args[1], args[2]);
            }
        } else if (args[0] == "star") {
            if (!graphBuilt) { cout << "请先加载数据并构建图\n"; continue; }
            int minLeaves = (args.size() > 1) ? stoi(args[1]) : 20;
            analyzer.detectStarTopology(minLeaves);
        } else if (args[0] == "rule") {
            if (!graphBuilt) { cout << "请先加载数据并构建图\n"; continue; }
            if (args.size() < 5) {
                cout << "用法: rule <target> <start> <end> <mode>(1=禁止范围内,2=禁止范围外)\n";
            } else {
                bool allowMode = (args[4] == "2");
                analyzer.checkSecurityRule(args[1], args[2], args[3], allowMode);
            }
        } else if (args[0] == "edges") {
            if (!graphBuilt) { cout << "请先加载数据并构建图\n"; continue; }
            if (args.size() < 2) {
                cout << "用法: edges <ip> [maxEdges]\n";
            } else {
                int maxEdges = (args.size() > 2) ? stoi(args[2]) : 10;
                analyzer.printNodeEdges(args[1], maxEdges);
            }
        } else if (args[0] == "subgraph") {
            if (!graphBuilt) { cout << "请先加载数据并构建图\n"; continue; }
            if (args.size() < 2) {
                cout << "用法: subgraph <ip> [depth]\n";
            } else {
                int depth = (args.size() > 2) ? stoi(args[2]) : 2;
                string json = analyzer.exportSubgraphToJSON(args[1], depth);
                cout << json;
            }
        } else if (args[0] == "nodes") {
            if (!graphBuilt) { cout << "请先加载数据并构建图\n"; continue; }
            auto nodes = analyzer.getAllNodes();
            cout << "节点列表（共 " << nodes.size() << " 个）:\n";
            for (const auto& node : nodes) {
                cout << "  " << node << "\n";
            }
        } else if (args[0] == "component") {
            if (!graphBuilt) { cout << "请先加载数据并构建图\n"; continue; }
            if (args.size() < 2) {
                cout << "用法: component <ip>\n";
            } else {
                auto comp = analyzer.getComponent(args[1]);
                cout << "节点 " << args[1] << " 所在组件（共 " << comp.size() << " 个节点）:\n";
                for (const auto& node : comp) {
                    cout << "  " << node << "\n";
                }
            }
        } else if (args[0] == "degree") {
            if (!graphBuilt) { cout << "请先加载数据并构建图\n"; continue; }
            if (args.size() < 2) {
                cout << "用法: degree <ip>\n";
            } else {
                int degree = analyzer.getNodeDegree(args[1]);
                cout << "节点 " << args[1] << " 的度数为: " << degree << "\n";
            }
        } else {
            cout << "未知命令: " << args[0] << "\n";
            cout << "输入 'help' 查看可用命令\n";
        }
    }

    return 0;
}