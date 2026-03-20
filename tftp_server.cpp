#include <winsock2.h>
#include <iostream>
#include <fstream>
#include <string>
#include <chrono>
#include <thread>
#include <vector>
#include <algorithm>
#include <mutex>

#pragma comment(lib, "ws2_32.lib")

class Logger {                                                  //这个类用于记录访问的日志
public:
    static void log(const std::string& message) {               //用于记录访问情况 
        std::lock_guard<std::mutex> lock(logMutex_);
        std::cout << "[INFO] " << message << std::endl;
        logFile_ << "[INFO] " << message << std::endl;
        logFile_.flush();
    }

    static void logError(const std::string& error) {            //用于记录访问过程中出现的错误情况
        std::lock_guard<std::mutex> lock(logMutex_);
        std::cerr << "[ERROR] " << error << std::endl;
        logFile_ << "[ERROR] " << error << std::endl;
        logFile_.flush();
    }

    static void logOperation(const std::string& operation, const std::string& filename, const std::string& status) {      //用于反馈错误信息
        std::string msg = operation + " " + filename + " - " + status;
        log(msg);
    }

private:
    static std::ofstream logFile_;
    static std::mutex logMutex_;
};

std::ofstream Logger::logFile_("tftp_server.log");
std::mutex Logger::logMutex_;

class ThroughputTracker {                                       //这个类用于整体数据统计
public:
    void start() {
        startTime_ = std::chrono::steady_clock::now();          //通过chrono库设置计时器，这里是起始时间
        totalBytes_ = 0;
    }

    void addBytes(size_t bytes) {
        totalBytes_ += bytes;                                   //这个函数用于统计总共出现的字节数
    }

    void stop() {
        endTime_ = std::chrono::steady_clock::now();            //通过chrono库设置计时器，这里是终止时间
    }

    double getThroughputMBps() const {                                                                                  //这个函数用于测量传输速率
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(endTime_ - startTime_).count();           //通过chrono库计算整体传输的用时
        
        // 修复：确保持续时间至少为1毫秒
        if (duration < 1) {
            duration = 1;
        }
        
        double bytesPerSecond = (totalBytes_ * 1000.0) / duration;
        return bytesPerSecond / (1024.0 * 1024.0);                                                 //计算带宽并返回，计算方法是总的数据量除以传输时间
    }

    size_t getTotalBytes() const {
        return totalBytes_;                                                                                             //这一函数用于获取整体的字节数
    }

    // 添加方法获取传输时间（毫秒）
    long long getDurationMs() const {
        return std::chrono::duration_cast<std::chrono::milliseconds>(endTime_ - startTime_).count();
    }

private:
    std::chrono::steady_clock::time_point startTime_, endTime_;                                                         //通过将起始时间和终止时间私密，防止外部程序随意修改时间
    size_t totalBytes_ = 0;                                                                                             //通过将总字节数私密，防止外部程序随意修改数据
};

class FileManager {
public:
    static bool readFile(const std::string& filename, std::string& data, const std::string& mode) {                     //用于读取文件
        std::ios::openmode openMode = std::ios::binary;                                                                 //从文件中读取数据，默认为2进制模式
        if (mode == "netascii") {
            openMode = std::ios::in;
        }

        std::ifstream file(filename, openMode);                                                                         //输入文件流
        if (!file) {
            return false;                                                                                               //文件不存在则返回错误
        }

        if (mode == "netascii") {                                                                                       //采用文本模式打开文件
            std::string line;
            while (std::getline(file, line)) {
                data += line + "\r\n";                                                                                  //每行末尾添加"\\r\\n"来表示每一行的结束
            }
            if (!data.empty() && data.length() >= 2) {                                                                  //移除最后的字符
                data = data.substr(0, data.length() - 2);
            }
        } else {
            data.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());                        //如果不多于则继续迭代
        }

        return true;
    }

    static bool writeFile(const std::string& filename, const std::string& data, const std::string& mode) {              //向文件中写入数据
        std::ios::openmode openMode = std::ios::binary;                                                                 //默认为二进制模式
        if (mode == "netascii") {                                                                                       //切换为文本模式
            openMode = std::ios::out;
        }

        std::ofstream file(filename, openMode);                                                                         //创建文件输入流
        if (!file) {
            return false;
        }

        if (mode == "netascii") {                                                                                       //切换为文本模式
            std::string processedData = data;
            size_t pos = 0;
            while ((pos = processedData.find("\r\n", pos)) != std::string::npos) {                                      //查找并替换所有"\\r\\n"为"\\n"
                processedData.replace(pos, 2, "\n");
                pos += 1;                                                                                               //替换后跳到下一个位置据徐向后查找
            }
            file.write(processedData.c_str(), processedData.size());
        } else {
            file.write(data.data(), data.size());                                                                       //写入处理后的数据
        }

        return true;
    }

    static bool fileExists(const std::string& filename) {                                                               //用于退出文件访问
        std::ifstream file(filename);
        return file.good();
    }

    static std::string getErrorString(int errorCode) {                                                                  //用于辨别文件错误类型
        switch (errorCode) {                                                                                            //通过错误反馈编号，通过switch-case结构进行判断错误类型
            case 0: return "Not defined";
            case 1: return "File not found";
            case 2: return "Access violation";
            case 3: return "Disk full or allocation exceeded";
            case 4: return "Illegal TFTP operation";
            case 5: return "Unknown transfer ID";
            case 6: return "File already exists";
            case 7: return "No such user";
            default: return "Unknown error";                                                                            //如果没有返回以上代码中的任意一个，输出未知错误类型
        }
    }
};

class UDPSocket {                                                                                                       //这个类用于处理UDP服务下的套接字
public:
    UDPSocket() {                                                                                                       //用于创造一个监听套接字
        WSADATA wsaData;                                                                                                //判断套接字初始化是否成功
        if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {                                                                
            throw std::runtime_error("WSAStartup failed");                                                              //不成功返回初始化失败
        }
        socket_ = socket(AF_INET, SOCK_DGRAM, 0);
        if (socket_ == INVALID_SOCKET) {
            WSACleanup();
            throw std::runtime_error("Socket creation failed");
        }
        
        // 设置套接字重用地址
        int reuse = 1;
        setsockopt(socket_, SOL_SOCKET, SO_REUSEADDR, (char*)&reuse, sizeof(reuse));
    }

    ~UDPSocket() {                                                                                                      //析构函数，释放内存空间，减少内存占用
        close();
    }

    bool bind(int port) {                                                                                               //用于对端口进行监听
        sockaddr_in addr;
        addr.sin_family = AF_INET;                                                                                      //创建地址族，并标定为AF_INET
        addr.sin_port = htons(port);                                                                                    //创建端口号并记录
        addr.sin_addr.s_addr = INADDR_ANY;                                                                              //用于指定IP地址
        if (::bind(socket_, (sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {                                          //通过类型转换判断套接字是否有误
            Logger::logError("Bind failed on port " + std::to_string(port) + ", Error: " + std::to_string(WSAGetLastError()));                                            //如果有误，返回错误类型代码
            return false;
        }
        Logger::log("Successfully bound to port " + std::to_string(port));
        return true;                                                                                                    //无误返回成功表示监听套借此创建成功
    }

    int recvFrom(char* buffer, int length, sockaddr_in& fromAddr, int timeoutMs = 5000) {                               //通过已经连接的套接字接收数据
        fd_set readSet;
        FD_ZERO(&readSet);                                                                                              //用于储存清空文件描述符集合
        FD_SET(socket_, &readSet);                                                                                      //将套接字放入集合中，用于监听事件
        timeval timeout;                                                                                                //这三行用于设置超时部分，超时则触发重传机制
        timeout.tv_sec = timeoutMs / 1000;
        timeout.tv_usec = (timeoutMs % 1000) * 1000;
        int result = select(0, &readSet, NULL, NULL, &timeout);                                                         //用于判断输入的信息是否可读
        if (result == SOCKET_ERROR) {                                                                                   //套接字调用发生错误
            return SOCKET_ERROR;
        }
        if (result == 0) {
            return 0;
        }
        int fromLen = sizeof(fromAddr);                                                                                 //数据可读，准备接收数据
        return recvfrom(socket_, buffer, length, 0, (sockaddr*)&fromAddr, &fromLen);                                    //调用recvFrom准备接收数据
    }

    int sendTo(const char* buffer, int length, const sockaddr_in& toAddr) {                                             //用于确定发送的对象，通过传参的方式确定服务器目标客户端的信息
        return sendto(socket_, buffer, length, 0, (sockaddr*)&toAddr, sizeof(toAddr));
    }

    void close() {                                                                                                      //关闭服务
        if (socket_ != INVALID_SOCKET) {
            closesocket(socket_);
            socket_ = INVALID_SOCKET;
        }
        WSACleanup();
    }

private:
    SOCKET socket_ = INVALID_SOCKET;                                                                                    //将套接字私密，防止外部程序修改
};

class TFTPSession {
public:
    TFTPSession(const sockaddr_in& clientAddr, const std::string& filename, 
                const std::string& mode, bool isWrite) 
        : clientAddr_(clientAddr), filename_(filename), mode_(mode), isWrite_(isWrite) {}
    
    void handleSession() {
        if (isWrite_) {
            handleWriteSession();
        } else {
            handleReadSession();
        }
    }

private:
    void handleReadSession() {
        Logger::logOperation("RRQ", filename_, "starting transfer");
        
        std::string fileData;
        if (!FileManager::readFile(filename_, fileData, mode_)) {
            sendError(1, "File not found: " + filename_);
            Logger::logOperation("RRQ", filename_, "failed - file not found");
            return;
        }

        sendFileData(fileData);
    }

    void handleWriteSession() {
        Logger::logOperation("WRQ", filename_, "starting transfer");
        
        if (FileManager::fileExists(filename_)) {
            sendError(6, "File already exists: " + filename_);
            Logger::logOperation("WRQ", filename_, "failed - file exists");
            return;
        }

        receiveFileData();
    }

    void sendFileData(const std::string& data) {
        ThroughputTracker tracker;                                                                                      //吞吐量跟踪器，监测传输性能
        tracker.start();

        UDPSocket dataSocket;
        
        if (!sendACK(0, dataSocket)) {
            Logger::logOperation("RRQ", filename_, "failed - ACK timeout");
            return;
        }

        size_t blockSize = 512;                                                                                         //最大长度
        unsigned short blockNum = 1;                                                                                    //起始编号
        size_t totalSent = 0;                                                                                           //传输总数
        int timeoutCount = 0;                                                                                           //超时计时器
        const int maxTimeouts = 5;                                                                                      //超时最大次数

        for (size_t i = 0; i < data.size() && timeoutCount < maxTimeouts; i += blockSize) {
            std::string chunk = data.substr(i, blockSize);                                                              //从数据中提取当前块的内容
            totalSent += chunk.size();
            tracker.addBytes(chunk.size());                                                                             //更新数据总量

            if (!sendDataBlock(dataSocket, chunk, blockNum)) {                                                          //超时更新超时次数并重新发送当前分组
                timeoutCount++;
                i -= blockSize;
                continue;
            }

            if (!waitForACK(dataSocket, blockNum)) {                                                                    //等待客户端ACK确认
                timeoutCount++;
                i -= blockSize;
                Logger::log("Timeout waiting for ACK " + std::to_string(blockNum) + ", retrying...");
                Logger::log("[丢包模拟] 未收到块 " + std::to_string(blockNum) + " 的ACK，超时重传（第" + std::to_string(timeoutCount) + "次）");
            } else {                                                                                                    //成功接收则重置超时次数
                timeoutCount = 0;
                blockNum++;
            }
        }

        tracker.stop();                                                                                                 //监视结束
        
        if (timeoutCount >= maxTimeouts) {
            Logger::logOperation("RRQ", filename_, "failed - too many timeouts");                                        //超时次数过多，发送错误信息
            sendError(0, "Transfer failed due to timeouts");
        } else {
            Logger::logOperation("RRQ", filename_, "completed successfully");                                            //成功操作给予反馈
            logThroughput(tracker);
        }
    }

    void receiveFileData() {                                                                                            //这个函数用于接收文件数据
        ThroughputTracker tracker;                                                                                      //吞吐量跟踪器，监测传输性能
        tracker.start();

        UDPSocket dataSocket;                                                                                           //启用套接字
        
        if (!sendACK(0, dataSocket)) {                                                                                  //初始化ACK文件
            Logger::logOperation("WRQ", filename_, "failed - initial ACK failed");                                       //失败则返回报错信息
            return;
        }

        std::string fileData;                                                                                           //数据来源
        unsigned short blockNum = 1;                                                                                    //起始编号
        int timeoutCount = 0;                                                                                           //超时次数统计
        const int maxTimeouts = 5;                                                                                      //最大超市次数
        bool transferComplete = false;                                                                                  //是否传输成功

        while (!transferComplete && timeoutCount < maxTimeouts) {
            char packet[516];                                                                                           //创建空的包
            sockaddr_in fromAddr;                                                                                       //将地址应用为目标地址
            int len = dataSocket.recvFrom(packet, sizeof(packet), fromAddr, 5000);                                      
            
            if (len == SOCKET_ERROR || len == 0) {                                                                      //没有收到报文或套接字错误增加超时计时器
                timeoutCount++;
                if (!sendACK(blockNum - 1, dataSocket)) {   
                    Logger::log("[丢包模拟] 接收块 " + std::to_string(blockNum) + " 超时，重发ACK（第" + std::to_string(timeoutCount) + "次）");                                                              //发送ACK失败则退出循环
                    break;
                }
                continue;
            }

            if (len < 4) {                                                                                              //检查数据包是否有效（是否至少包括四个字节的头部）
                sendError(4, "Invalid packet");
                break;
            }

            unsigned short opcode = ntohs(*(unsigned short*)packet);
            unsigned short receivedBlock = ntohs(*(unsigned short*)(packet + 2));                                       //解析数据包中的操作码

            if (opcode != 3) {                                                                                          //操作码不为3则返回"期待操作包"错误
                sendError(4, "Expected DATA packet");
                break;
            }

            if (receivedBlock != blockNum) {                                                                            //检查是否与预期编号匹配
                if (!sendACK(blockNum - 1, dataSocket)) {                                                                 //不匹配重发上一个包的ACk
                    break;
                }
                continue;
            }

            int dataLen = len - 4;                                                                                      //去掉四个字节的头部
            fileData.append(packet + 4, dataLen);                                                                       //将数据追加到数据缓冲区
            tracker.addBytes(dataLen);                                                                                  //统计有效字节数

            if (!sendACK(blockNum, dataSocket)) {                                                                       //未成功发送ACk则推出循环
                break;
            }

            if (dataLen < 512) {                                                                                        //接收到的最后一个分组长度小于512字节则表示接收完毕
                transferComplete = true;
            }
            
            blockNum++;
            timeoutCount = 0;
        }

        tracker.stop();                                                                                                 //数据监测结束

        if (transferComplete) {                                                                                         //如果成功传输数据，则记录日志并反馈
            if (FileManager::writeFile(filename_, fileData, mode_)) {
                Logger::logOperation("WRQ", filename_, "completed successfully");
                logThroughput(tracker);
            } else {
                Logger::logOperation("WRQ", filename_, "failed - file write error");                                     //未成功传输数据仍要记录日志并反馈错误信息
                sendError(3, "Disk write error");
            }
        } else {
            Logger::logOperation("WRQ", filename_, "failed - transfer incomplete");
            sendError(0, "Transfer failed");
        }
    }

    bool sendDataBlock(UDPSocket& socket, const std::string& data, unsigned short blockNum) {                           //用于发送数据
        char packet[516];                                                                                               //创建缓冲区
        unsigned short* opcode = (unsigned short*)packet;                                                               //设置操作码
        *opcode = htons(3);                                                                                             
        
        unsigned short* block = (unsigned short*)(packet + 2);                                                          //设置块编号
        *block = htons(blockNum);
        
        memcpy(packet + 4, data.data(), data.size());                                                                   //将数据复制到数据包中
        
        int sent = socket.sendTo(packet, data.size() + 4, clientAddr_);                                                 //通过UDP套接字发送数据包到指定区域
        return sent != SOCKET_ERROR;
    }

    bool sendACK(unsigned short blockNum, UDPSocket& socket) {
        char ack[4];                                                                                                    //创建ACK缓冲区
        unsigned short* opcode = (unsigned short*)ack;                                                                  //设置操作码
        *opcode = htons(4);
        
        unsigned short* block = (unsigned short*)(ack + 2);                                                             //设置块编号
        *block = htons(blockNum);
        
        int sent = socket.sendTo(ack, 4, clientAddr_);                                                                  //发送至目标区域
        return sent != SOCKET_ERROR;
    }

    bool waitForACK(UDPSocket& socket, unsigned short expectedBlock) {
        char ack[4];                                                                                                    //创建ACK缓冲区
        sockaddr_in fromAddr;                                                                                           //存储发送方地址
        
        int len = socket.recvFrom(ack, sizeof(ack), fromAddr, 5000);                                                    //返回值表示实际接收长度
        if (len != 4) {                                                                                                 //长度不确定，返回失败
            return false;
        }
        
        unsigned short opcode = ntohs(*(unsigned short*)ack);                                                           //操作码为4，表示确认接收
        unsigned short blockNum = ntohs(*(unsigned short*)(ack + 2));                                                   //解析ACK中的编号
        
        return opcode == 4 && blockNum == expectedBlock;                                                                //验证ACK包
    }

    void sendError(int errorCode, const std::string& message) {
        char packet[512];                                                                                               //创建包缓冲区
        unsigned short* opcode = (unsigned short*)packet;                                                               //获取操作码
        *opcode = htons(5);                                                                                             
        
        unsigned short* error = (unsigned short*)(packet + 2);                                                          // 指向数据包第3-4字节的错误代码位置
        *error = htons(errorCode);
        
        strcpy_s(packet + 4, 508, message.c_str());                                                                     // 将错误信息字符串复制到数据包的错误信息部分
        
        UDPSocket tempSocket;                                                                                           // 创建临时套接字发送错误包
        tempSocket.sendTo(packet, message.length() + 5, clientAddr_);
        
        Logger::logError("Error " + std::to_string(errorCode) + ": " + message +                                         // 记录错误日志
                        " (" + FileManager::getErrorString(errorCode) + ")");
    }

    void logThroughput(const ThroughputTracker& tracker) {
        Logger::log("Throughput: " + std::to_string(tracker.getThroughputMBps()) + 
                   " MB/s, Total: " + std::to_string(tracker.getTotalBytes()) + " bytes");
    }

    sockaddr_in clientAddr_;
    std::string filename_;
    std::string mode_;
    bool isWrite_;
};

class TFTPServer {                                                                                                      //这个类用于提供TFTP服务
public:
    bool start(int port) {                                                                                              //这个函数用于判断是否提供了合适的端口
        if (!socket_.bind(port)) {                                                                                      //没有提供端口则返回错误
            return false;
        }
        
        running_ = true;
        Logger::log("TFTP Server started on port " + std::to_string(port));                                             //记录日志，这一行为了记录从哪个端口开始的
        Logger::log("Supported modes: netascii, octet");                                                                //记录日志，这一行记录运用的模式
        Logger::log("Ready to handle RRQ and WRQ requests...");                                                         //记录日志，等待读写
        
        handleRequests();
        return true;
    }

    void stop() {                                                                                                       //这个函数用于记录启停
        running_ = false;                                                                                               //如果端口错误，则返回错误，并将套接字关闭
        socket_.close();
    }

private:
    void handleRequests() {                                                                                             //数据缓冲区
        char buffer[516];                                                                                               //缓冲区长度516字节
        sockaddr_in clientAddr;                                                                     

        while (running_) {
            int len = socket_.recvFrom(buffer, sizeof(buffer), clientAddr);                                             //记录数据长度
            
            if (len > 0) {                                                                                              //如果数据有效则交给数据处理函数处理
                processPacket(buffer, len, clientAddr);
            } else if (len == SOCKET_ERROR) {                                                                           //出错则上报出错函数
                if (running_) {  // 只有在服务器仍在运行时才记录错误
                    Logger::logError("Receive error: " + std::to_string(WSAGetLastError()));
                }
            }
        }
    }

    void processPacket(char* buffer, int len, const sockaddr_in& clientAddr) {
    // 基本长度检查
    if (len < 2) {
        return; // 静默忽略，不记录日志
    }

    unsigned short opcode = ntohs(*(unsigned short*)buffer);
    
    // 详细记录操作码但不发送错误响应
    switch (opcode) {
        case 1: // RRQ
        case 2: { // WRQ
            std::string filename;
            std::string mode;
            
            if (parseRequest(buffer, len, filename, mode)) {
                std::transform(mode.begin(), mode.end(), mode.begin(), ::tolower);
                
                if (mode == "netascii" || mode == "octet") {
                    if (opcode == 1) {
                        Logger::logOperation("RRQ", filename, "requested with mode " + mode);
                        TFTPSession session(clientAddr, filename, mode, false);
                        session.handleSession();
                    } else {
                        Logger::logOperation("WRQ", filename, "requested with mode " + mode);
                        TFTPSession session(clientAddr, filename, mode, true);
                        session.handleSession();
                    }
                } else {
                    // 静默忽略不支持的模式，不发送错误
                    Logger::log("Ignoring unsupported mode: " + mode);
                }
            } else {
                // 静默忽略解析失败的请求，不发送错误
                Logger::log("Ignoring unparseable request packet");
            }
            break;
        }
        case 3: // DATA
        case 4: // ACK  
        case 5: // ERROR
            // 静默忽略这些数据包，它们在会话中处理
            break;
        default:
            // 静默忽略未知操作码，不发送错误
            break;
    }
}

void handleRequestPacket(char* buffer, int len, const sockaddr_in& clientAddr, unsigned short opcode) {
    // 手动解析文件名和模式
    int pos = 2; // 跳过操作码
    
    // 解析文件名
    std::string filename;
    while (pos < len && buffer[pos] != '\0') {
        filename += buffer[pos];
        pos++;
    }
    
    if (pos >= len || filename.empty()) {
        Logger::logError("Invalid filename in request");
        sendError(4, "Invalid filename", clientAddr);
        return;
    }
    
    pos++; // 跳过 null 终止符
    
    if (pos >= len) {
        Logger::logError("No mode field in request");
        sendError(4, "No mode specified", clientAddr);
        return;
    }
    
    // 解析模式
    std::string mode;
    while (pos < len && buffer[pos] != '\0') {
        mode += buffer[pos];
        pos++;
    }
    
    if (mode.empty()) {
        mode = "octet"; // 默认模式
    }
    
    std::transform(mode.begin(), mode.end(), mode.begin(), ::tolower);
    
    // 验证模式
    if (mode != "netascii" && mode != "octet") {
        Logger::logError("Unsupported mode: " + mode);
        sendError(4, "Unsupported transfer mode", clientAddr);
        return;
    }
    
    // 处理请求
    if (opcode == 1) {
        Logger::logOperation("RRQ", filename, "starting transfer");
        TFTPSession session(clientAddr, filename, mode, false);
        session.handleSession();
    } else {
        Logger::logOperation("WRQ", filename, "starting transfer");
        TFTPSession session(clientAddr, filename, mode, true);
        session.handleSession();
    }
}

    bool parseRequest(char* buffer, int len, std::string& filename, std::string& mode) {
        // 查找文件名（从第2字节开始，以null结尾）
        int pos = 2;
        while (pos < len && buffer[pos] != '\0') {
            filename += buffer[pos];
            pos++;
        }
        
        if (pos >= len) return false;
        
        // 跳过null终止符
        pos++;
        
        // 查找模式（以null结尾）
        while (pos < len && buffer[pos] != '\0') {
            mode += buffer[pos];
            pos++;
        }
        
        return !filename.empty() && !mode.empty();
    }

    void sendError(int errorCode, const std::string& message, const sockaddr_in& addr) {
        char packet[512];                                                                                               //创建包缓冲区
        unsigned short* opcode = (unsigned short*)packet;                                                               //获取操作码
        *opcode = htons(5);                                                                                             
        
        unsigned short* error = (unsigned short*)(packet + 2);                                                          // 指向数据包第3-4字节的错误代码位置
        *error = htons(errorCode);
        
        strcpy_s(packet + 4, 508, message.c_str());                                                                     // 将错误信息字符串复制到数据包的错误信息部分
        
        UDPSocket tempSocket;                                                                                           // 创建临时套接字发送错误包
        tempSocket.sendTo(packet, message.length() + 5, addr);
        
        Logger::logError("Error " + std::to_string(errorCode) + ": " + message +                                         // 记录错误日志
                        " (" + FileManager::getErrorString(errorCode) + ")");
    }

    UDPSocket socket_;
    bool running_ = false;
};

int main() {
    std::cout << "TFTP Server Starting..." << std::endl;
    std::cout << "Port: 69" << std::endl;
    std::cout << "Log file: tftp_server.log" << std::endl;
    std::cout << "Press Ctrl+C to stop the server" << std::endl;
    
    try {                                                                                                               //try-catch结构用于错误捕捉
        TFTPServer server;
        if (server.start(69)) {
            std::cout << "Server is running..." << std::endl;
            std::cout << "Use 'tftp -i 127.0.0.1 GET/PUT filename' to test" << std::endl;
            
            while (true) {
                std::this_thread::sleep_for(std::chrono::seconds(1));                                                   //多线程管理，如果正确，让此线程休眠1秒，减少内存占用
            }
        } else {
            std::cerr << "Failed to start server!" << std::endl;
            return 1;
        }
    } catch (const std::exception& e) {                                                                                //捕捉意料之外的错误信息
        std::cerr << "Exception: " << e.what() << std::endl;
        return 1;                                                                                                      //返回非0值表示异常退出
    }
    
    return 0;
}