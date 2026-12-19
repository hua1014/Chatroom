#include "ClientHandler.hpp"
#include <iostream>
#include <mutex>
#include <algorithm>
using namespace std;

mutex sendMutex;
// 确保所有数据都发送出去
bool sendAll(SOCKET clientSocket, const string& data) {
    int totalSent = 0;
    int dataSize = static_cast<int>(data.size());

    while (totalSent < dataSize) {
        int sent = send(
            clientSocket,
            data.c_str() + totalSent,
            dataSize - totalSent,
            0
        );

        if (sent == SOCKET_ERROR || sent == 0) {
            return false;
        }

        totalSent += sent;
    }

    return true;
}


// 发送前检查完整 JSON，换行分隔符不计入长度。
static bool sendLine(SOCKET clientSocket, const string& line) {
    lock_guard<mutex> lock(sendMutex);
    return sendAll(clientSocket, line);
}

bool sendJson(SOCKET clientSocket, const Json& message) {
    string data = message.dump();
    if (data.size() > Protocol::MAX_MESSAGE_SIZE) {
        data = Json{{"type", "error"}, {"content", "服务器响应超过协议长度上限"}}.dump();
    }
    return sendLine(clientSocket, data + "\n");
}

// 转发时增加了 from 字段，必须在发送给任何接收者之前重新检查长度。
static bool prepareForward(SOCKET sender, const string& name, const string& content, string& line) {
    line = Json{{"type", "message"}, {"from", name}, {"content", content}}.dump();
    if (line.size() > Protocol::MAX_MESSAGE_SIZE) {
        sendJson(sender, {{"type", "error"}, {"content", "转发消息过长，请缩短内容"}});
        return false;
    }
    line.push_back('\n');
    return true;
}


// 处理登录请求
void processLogin(
    SOCKET clientSocket,
    ClientManager* manager,
    const Json& message,
    bool& loggedIn
) {
    // 检查 name 字段是否存在，且类型是否为字符串
    if (!message.contains("name") ||
        !message["name"].is_string()) {

        Json response = {
            {"type", "login_result"},
            {"success", false},
            {"content", "缺少合法的用户名"}
        };

        sendJson(clientSocket, response);
        return;
    }

    string name = message["name"];

    // 尝试添加用户
    if (manager->addClient(name, clientSocket)) {
        loggedIn = true;

        cout << name << " 登录成功" << endl;

        Json response = {
            {"type", "login_result"},
            {"success", true},
            {"content", "登录成功"}
        };

        sendJson(clientSocket, response);
    } else {
        Json response = {
            {"type", "login_result"},
            {"success", false},
            {"content", "用户名已存在或不合法"}
        };

        sendJson(clientSocket, response);
    }
}



void handleClient(
    SOCKET clientSocket,
    ClientManager* manager,
    ServerContext* context
) {
    char buffer[1024];
    string pending;

    bool loggedIn = false;
    bool shouldClose = false;

    cout << "一个客户端已连接" << endl;

    // 定期检查关服信号，避免空闲连接一直阻塞在 recv()。
    while (!shouldClose && context->running.load()) {
        fd_set readSet;
        FD_ZERO(&readSet);
        FD_SET(clientSocket, &readSet);

        timeval timeout{};
        timeout.tv_usec = 250000;  // 250 ms
        int ready = select(0, &readSet, nullptr, nullptr, &timeout);
        if (!context->running.load()) {
            break;
        }
        if (ready == SOCKET_ERROR) {
            int error = WSAGetLastError();
            cerr << "客户端 select 失败：" << error << endl;
            break;
        }
        if (ready == 0) {
            continue;
        }

        int ret = recv(
            clientSocket,
            buffer,
            sizeof(buffer),
            0
        );

        if (ret > 0) {
            pending.append(buffer, ret);

            size_t pos;

            
            while ((pos = pending.find('\n')) != string::npos) {
                    // 检查完整消息长度
                if (pos > Protocol::MAX_MESSAGE_SIZE) {
                    cout << "消息超过最大长度！" << endl;
                    shouldClose = true;
                    break;
                }

                    // 提取所有完整消息
                string message = pending.substr(0, pos);
                pending.erase(0, pos + 1);

                if (message.empty()) {
                    continue;
                }

                try {
                    Json jsonMessage = Json::parse(message);

                    processMessage(
                        clientSocket,
                        manager,
                        jsonMessage,
                        loggedIn,
                        shouldClose
                    );

                }
                catch (const exception& e) {
                    cerr << "JSON 解析失败: "
                         << e.what() << endl;

                    Json response = {
                        {"type", "error"},
                        {"content", "JSON 格式错误"}
                    };

                    sendJson(clientSocket, response);
                }
                if (shouldClose) {
                    break;
                }
            }

            // 暂存区过大，防止客户端发送超长消息
            if (pending.size() > Protocol::MAX_MESSAGE_SIZE) {
                cout << "客户端消息过长" << endl;
                shouldClose = true;
                break;
            }
        }
        else if (ret == 0) {
            cout << "客户端正常断开" << endl;
            break;
        }
        else {
            cout << "客户端接收发生错误" << endl;
            break;
        }
    }

// 1. 删除在线用户
    if (loggedIn) {
        string name;

        if (manager->getUsername(clientSocket, name)) {
            cout << name << " 已下线" << endl;
        }

        manager->removeClient(clientSocket);
    }

// 2. 从活动 Socket 列表中删除
{
    std::lock_guard<std::mutex> lock(context->socketMutex);

    auto& sockets = context->activeSockets;

    sockets.erase(
        std::remove(
            sockets.begin(),
            sockets.end(),
            clientSocket
        ),
        sockets.end()
    );
}

// 3. 由当前客户端线程关闭自己的 Socket
closesocket(clientSocket);

cout << "客户端线程结束" << endl;
}


// 处理私聊
void processPrivateChat(
    SOCKET clientSocket,
    ClientManager* manager,
    const Json& message
) {
    // 检查目标用户名
    if (!message.contains("to") ||
        !message["to"].is_string()) {

        Json response = {
            {"type", "error"},
            {"content", "缺少合法的接收者"}
        };

        sendJson(clientSocket, response);
        return;
    }

    // 检查消息内容
    if (!message.contains("content") ||
        !message["content"].is_string()) {

        Json response = {
            {"type", "error"},
            {"content", "缺少合法的消息内容"}
        };

        sendJson(clientSocket, response);
        return;
    }

    string targetName = message["to"];
    string content = message["content"];

    if (targetName.empty() || content.empty() ||
        content.size() > Protocol::MAX_MESSAGE_SIZE) {

        Json response = {
            {"type", "error"},
            {"content", "接收者或消息内容不合法"}
        };

        sendJson(clientSocket, response);
        return;
    }

    // 根据当前 Socket 获取发送者身份
    string senderName;

    if (!manager->getUsername(clientSocket, senderName)) {
        return;
    }

    // 查找接收者
    SOCKET targetSocket;

    if (!manager->findClient(targetName, targetSocket)) {
        Json response = {
            {"type", "error"},
            {"content", "该用户不在线"}
        };

        sendJson(clientSocket, response);
        return;
    }

    // 构造服务器转发的消息
    string line;
    if (!prepareForward(clientSocket, senderName, content, line)) {
        return;
    }

    // 转发给接收者
    if (!sendLine(targetSocket, line)) {
        Json response = {
            {"type", "error"},
            {"content", "消息发送失败"}
        };

        sendJson(clientSocket, response);
        return;
    }

    cout << senderName << " -> "
         << targetName << ": "
         << content << endl;
}





// 群聊广播
void broadcastMessage(
    SOCKET clientSocket,
    ClientManager* manager,
    const Json& message
) {
    // 1. 检查消息内容
    if (!message.contains("content") ||
        !message["content"].is_string()) {

        Json response = {
            {"type", "error"},
            {"content", "缺少合法的消息内容"}
        };

        sendJson(clientSocket, response);
        return;
    }

    string content = message["content"];

    if (content.empty() ||
        content.size() > Protocol::MAX_MESSAGE_SIZE) {

        Json response = {
            {"type", "error"},
            {"content", "消息内容不合法"}
        };

        sendJson(clientSocket, response);
        return;
    }

    // 2. 根据 Socket 获取发送者身份
    string senderName;

    if (!manager->getUsername(clientSocket, senderName)) {
        return;
    }

    // 3. 构造转发消息
    string line;
    if (!prepareForward(clientSocket, senderName, content, line)) {
        return;
    }

    // 4. 获取所有在线用户
    auto clients = manager->getAllClients();

    // 5. 遍历并发送
    for (const auto& client : clients) {
        SOCKET targetSocket = client.second;

        if (!sendLine(targetSocket, line)) {
            cerr << "向用户 "
                 << client.first
                 << " 发送群聊消息失败" << endl;
        }
    }

    cout << "[群聊] "
         << senderName << ": "
         << content << endl;
}

// 处理在线用户列表请求
void processUserList(
    SOCKET clientSocket,
    ClientManager* manager
) {
    // 获取在线用户
    std::vector<std::string> users =
        manager->getOnlineUsers();

    // 构造响应消息
    Json response = {
        {"type", Protocol::LIST_RESULT},
        {"users", users}
    };

    // 返回给请求者
    if (!sendJson(clientSocket, response)) {
        cerr << "在线用户列表发送失败！" << endl;
    }
}
// 处理客户端发来的完整 JSON 消息
void processMessage(
    SOCKET clientSocket,
    ClientManager* manager,
    const Json& message,
    bool& loggedIn,
    bool& shouldClose
) {
    // 处理客户端主动退出
    if (message.is_object() &&
        message.contains("type") &&
        message["type"].is_string() &&
        message["type"] == Protocol::QUIT) {

        cout << "客户端请求退出" << endl;
        shouldClose = true;
        return;
    }
    // 必须是 JSON 对象
    if (!message.is_object() ||
        !message.contains("type") ||
        !message["type"].is_string()) {

        Json response = {
            {"type", "error"},
            {"content", "消息格式错误"}
        };

        sendJson(clientSocket, response);
        return;
    }

    string type = message["type"];


    // 尚未登录，只允许登录
    if (!loggedIn) {
        if (type == Protocol::LOGIN) {
            processLogin(
                clientSocket,
                manager,
                message,
                loggedIn
            );
        } 
        else {
            Json response = {
                {"type", "error"},
                {"content", "请先登录"}
            };

            sendJson(clientSocket, response);
        }

        return;
    }


    if (type == Protocol::LOGIN) {
        //拒绝重复登陆
        Json response = {
            {"type", "error"},
            {"content", "请勿重复登录"}
        };

        sendJson(clientSocket, response);
    }
    else if (type == Protocol::CHAT) {
        //私聊
    processPrivateChat(
        clientSocket,
        manager,
        message);
    } 
    else if (type == Protocol::BROADCAST) {
        //广播
    broadcastMessage(
        clientSocket,
        manager,
        message);
    }
    else if (type == Protocol::LIST) {
        //在线用户列表
    processUserList(
        clientSocket,
        manager
    );
}
    else {
        //敬请期待
        Json response = {
            {"type", "error"},
            {"content", "该功能暂未实现，敬请期待"}
        };

        sendJson(clientSocket, response);
    }
}
