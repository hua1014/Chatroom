#include"ClientManager.hpp"
#include "../Common/Username.hpp"

bool ClientManager::addClient(
    const std::string& name,
    SOCKET clientSocket
) {
    // 检查用户名是否合法
    std::string reason;
    if (!Protocol::validateUsername(name, reason)) {
        return false;
    }

    // 加锁，保护共享数据
    std::lock_guard<std::mutex> lock(clientsMutex);

    // 检查用户名和 Socket 是否重复
    if (clients.count(name) > 0 ||
        socketToName.count(clientSocket) > 0) {
        return false;
    }

    // 建立双向映射
    clients[name] = clientSocket;
    socketToName[clientSocket] = name;

    return true;
}

void ClientManager::removeClient(SOCKET clientSocket) {
    std::lock_guard<std::mutex> lock(clientsMutex);

    // 根据 Socket 找到用户名
    auto it = socketToName.find(clientSocket);

    if (it == socketToName.end()) {
        return;
    }

    // 删除用户名映射
    clients.erase(it->second);

    // 删除 Socket 映射
    socketToName.erase(it);
}

bool ClientManager::findClient(
    const std::string& name,
    SOCKET& clientSocket
) {
    std::lock_guard<std::mutex> lock(clientsMutex);

    auto it = clients.find(name);

    if (it == clients.end()) {
        return false;
    }

    clientSocket = it->second;
    return true;
}

bool ClientManager::getUsername(
    SOCKET clientSocket,
    std::string& name
) {
    std::lock_guard<std::mutex> lock(clientsMutex);

    auto it = socketToName.find(clientSocket);

    if (it == socketToName.end()) {
        return false;
    }

    name = it->second;
    return true;
}

std::vector<std::string> ClientManager::getOnlineUsers() {
    std::lock_guard<std::mutex> lock(clientsMutex);

    std::vector<std::string> users;

    for (const auto& client : clients) {
        users.push_back(client.first);
    }

    return users;
}

bool ClientManager::isUsernameTaken(const std::string& name) {
    std::lock_guard<std::mutex> lock(clientsMutex);

    return clients.count(name) > 0;
}

std::vector<std::pair<std::string, SOCKET>>
ClientManager::getAllClients() {

    std::lock_guard<std::mutex> lock(clientsMutex);

    std::vector<std::pair<std::string, SOCKET>> result;

    for (const auto& client : clients) {
        result.push_back({
            client.first,
            client.second
        });
    }

    return result;
}

