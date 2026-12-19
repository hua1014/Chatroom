#pragma once

#include <unordered_map>
#include<winsock2.h>
#include<string>
#include<vector>
#include<mutex>
#include <utility>

class ClientManager{
private:
    //用户名 -> Socket
    std::unordered_map<std::string, SOCKET> clients;
    //Socket -> 用户名
    std::unordered_map<SOCKET, std::string> socketToName;
    //保护数据
    std::mutex clientsMutex;
public:
    // 添加登录用户
    bool addClient(const std::string& name, SOCKET clientSocket);

    // 删除用户
    void removeClient(SOCKET clientSocket);

    // 根据用户名查找 Socket
    bool findClient(
        const std::string& name,
        SOCKET& clientSocket
    );

    // 根据 Socket 查找用户名
    bool getUsername(
        SOCKET clientSocket,
        std::string& name
    );

    // 获取所有在线用户名
    std::vector<std::string> getOnlineUsers();

    // 检查用户名是否已经存在
    bool isUsernameTaken(const std::string& name);
    // 获取所有在线用户及其 Socket
    std::vector<std::pair<std::string, SOCKET>> getAllClients();
};
