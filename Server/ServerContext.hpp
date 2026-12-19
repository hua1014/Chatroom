
#pragma once

#include <winsock2.h>
#include <atomic>
#include <mutex>
#include <vector>
#include <thread>

// 保存服务器运行期间的共享资源
struct ServerContext {

    // 服务器是否正在运行
    std::atomic<bool> running{true};

    // 当前活动的客户端 Socket
    std::vector<SOCKET> activeSockets;

    // 保护活动 Socket 列表
    std::mutex socketMutex;

    // 保存客户端线程
    std::vector<std::thread> clientThreads;

};
