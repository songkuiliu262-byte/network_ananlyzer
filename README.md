# TFTP Server

基于 UDP 的 TFTP（Trivial File Transfer Protocol）服务器实现，使用 C++ 编写，严格遵循 RFC 1350 标准协议。

---

## 功能特性

- 支持标准 TFTP 协议，可与标准 TFTP 客户端通信
- 支持两种传输模式：`netascii`（文本模式）和 `octet`（二进制模式）
- 支持文件上传（WRQ）和下载（RRQ）
- 超时重传机制（最多重传 5 次）
- 乱序包检测与丢弃
- 实时吞吐量统计（MB/s 及总字节数）
- 完整的日志系统，记录操作、错误和超时事件
- 多线程支持，线程安全的日志写入

---

## 项目结构

```
tftp_server.cpp        # 全部源代码（单文件）
tftp_server.log        # 运行时自动生成的日志文件
```

### 代码模块说明

| 类名               | 功能                                         |
|--------------------|----------------------------------------------|
| `Logger`           | 日志记录，支持 INFO / ERROR 两个级别          |
| `ThroughputTracker`| 吞吐量监测，基于 `chrono` 标准库计时          |
| `FileManager`      | 文件读写，支持 netascii / octet 两种模式      |
| `UDPSocket`        | UDP 套接字封装，负责数据收发与超时控制        |
| `TFTPSession`      | 单次传输会话，处理 RRQ / WRQ 的完整流程       |
| `TFTPServer`       | 服务主入口，监听端口、分发请求                |

---

## 环境要求

- **操作系统**：Windows（依赖 WinSock2）
- **编译器**：MSVC 或 MinGW（支持 C++11 及以上）
- **依赖库**：`ws2_32.lib`（Windows Socket，已通过 `#pragma comment` 自动链接）

---

## 编译方法

### 使用 MSVC（Visual Studio 开发者命令提示符）

```bash
cl /EHsc /W3 tftp_server.cpp /link ws2_32.lib
```

### 使用 MinGW（g++）

```bash
g++ -std=c++11 -o tftp_server.exe tftp_server.cpp -lws2_32
```

---

## 运行方法

直接运行编译好的可执行文件，服务器将默认监听 **69 端口**：

```bash
tftp_server.exe
```

启动后输出示例：

```
TFTP Server Starting...
Port: 69
Log file: tftp_server.log
Press Ctrl+C to stop the server
Server is running...
Use 'tftp -i 127.0.0.1 GET/PUT filename' to test
```

> **注意**：69 端口为特权端口，Windows 下可能需要以管理员身份运行。

---

## 使用示例

以下命令使用 Windows 内置 `tftp` 客户端进行测试，需确保目标文件存在于服务器工作目录下。

### 下载文件（RRQ）

```bash
# 二进制模式下载
tftp -i 127.0.0.1 GET largefile.bin

# 文本模式下载
tftp 127.0.0.1 GET test.txt
```

### 上传文件（WRQ）

```bash
# 二进制模式上传
tftp -i 127.0.0.1 PUT upload.bin

# 文本模式上传
tftp -i 127.0.0.1 PUT upload.txt
```

> `-i` 参数指定二进制（octet）模式，不加 `-i` 则为 netascii 模式。

---

## 日志说明

服务器运行时会将日志同时输出到控制台和 `tftp_server.log` 文件。

| 级别      | 含义                         |
|-----------|------------------------------|
| `[INFO]`  | 正常操作记录（传输开始/完成/吞吐量等） |
| `[ERROR]` | 错误信息（文件未找到、非法操作等）     |

日志示例：

```
[INFO] RRQ largefile.bin - requested with mode octet
[INFO] RRQ largefile.bin - starting transfer
[INFO] Timeout waiting for ACK 45, retrying...
[INFO] RRQ largefile.bin - completed successfully
[INFO] Throughput: 1.972854 MB/s, Total: 204800 bytes
[ERROR] Error 1: File not found: notexist.txt (File not found)
[ERROR] Error 6: File already exists: upload.bin (File already exists)
```

---

## 错误码说明

| 错误码 | 含义                          |
|--------|-------------------------------|
| 0      | 未定义错误                    |
| 1      | 文件未找到                    |
| 2      | 访问权限不足                  |
| 3      | 磁盘空间不足                  |
| 4      | 非法 TFTP 操作                |
| 5      | 未知传输 ID                   |
| 6      | 文件已存在（不支持覆写）       |
| 7      | 无此用户                      |

---

## 已知限制

- 仅支持 Windows 平台（依赖 WinSock2）
- 不支持覆写已存在文件
- 无身份验证机制，所有客户端均可访问
- 吞吐量监测精度有限，极小文件（< 几 KB）可能显示速率为 0
- 日志仅有 INFO / ERROR 两个级别，缺少 WARN / DEBUG 分级

---

## 协议参考

- [RFC 1350 - The TFTP Protocol (Revision 2)](https://www.rfc-editor.org/rfc/rfc1350)
