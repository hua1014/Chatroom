#pragma once

// 客户端网络通信层：只负责 Winsock 连接、收发字节流和消息分帧，
// 不关心登录、私聊等业务含义。
// inet_pton 在 MinGW 的 ws2tcpip.h 中受 _WIN32_WINNT 控制（需要 Vista 及以上）。
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <winsock2.h>
#include <ws2tcpip.h>

#include <atomic>
#include <mutex>
#include <string>

#include "../Common/Protocol.h"

class Client
{
public:
    enum class ReceiveResult
    {
        Message,   // 收到一条以 '\n' 结尾的完整消息
        Timeout,   // 等待超时，暂时没有完整消息
        Closed     // 连接已关闭或发生网络错误
    };

    Client();
    ~Client();

    Client(const Client&) = delete;
    Client& operator=(const Client&) = delete;

    // 连接服务器。host 只支持 IPv4 点分十进制地址（如 127.0.0.1）。
    bool connectServer(const std::string& host = Protocol::DEFAULT_HOST,
                       int port = Protocol::SERVER_PORT);

    // 发送一条完整的 JSON 消息。内部自动在末尾添加 '\n'。
    bool sendMessage(const std::string& message);

    // 接收一条完整消息（去掉结尾的 '\n' 以及可选的 '\r'）。
    // timeoutMs 用于让调用线程可以定期检查退出标志。
    ReceiveResult receiveMessage(std::string& message, int timeoutMs = 200);

    // 主动断开连接并释放 Winsock。
    void disconnectServer();

    bool isConnected() const;
    int lastError() const;

private:
    bool sendAll(const char* data, std::size_t length);

    // 从接收缓冲区中取出一行。若该行超过协议上限，会关闭连接并返回 false。
    bool extractLine(std::string& message);

    SOCKET socket_ = INVALID_SOCKET;
    std::atomic<bool> connected_{false};
    std::atomic<int> lastError_{0};
    bool wsaStarted_ = false;

    std::mutex sendMutex_;          // 允许多个发送方串行发送，避免字节交错
    std::string receiveBuffer_;     // 只在接收线程中使用
};
