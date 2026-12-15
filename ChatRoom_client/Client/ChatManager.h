#pragma once

// 客户端业务逻辑：登录、命令解析、消息展示和接收线程。
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "Client.h"
#include "../Common/Message.h"

class ChatManager
{
public:
    ChatManager();
    ~ChatManager();

    ChatManager(const ChatManager&) = delete;
    ChatManager& operator=(const ChatManager&) = delete;

    // 连接服务器、登录并进入聊天命令循环。返回是否成功登录。
    bool run(const std::string& host = Protocol::DEFAULT_HOST,
             int port = Protocol::SERVER_PORT);

    // 下面的函数就是客户端对外统一的业务接口。
    bool login();
    bool sendPrivateMessage(const std::string& to, const std::string& content);
    bool sendBroadcast(const std::string& content);
    bool requestUserList();
    bool sendQuit();

    // 处理一条服务器消息（由接收线程调用）。
    void processMessage(const std::string& message);

    // 在命令行显示一条聊天消息。
    void displayMessage(const std::string& from, const std::string& content);

private:
    enum class LoginWaitResult
    {
        Received,
        Timeout,
        Disconnected
    };

    void receiverLoop();
    void commandLoop();
    void printHelp();
    void printPrompt(const std::string& text);
    void printLine(const std::string& text);
    void printIncoming(const std::string& text);
    void stop();

    bool sendJson(const Message::Json& message, const std::string& description);
    LoginWaitResult waitForLoginResult(bool& success, std::string& content);
    void markDisconnected();

    Client client_;
    std::thread receiverThread_;

    std::atomic<bool> running_{false};
    std::atomic<bool> loggedIn_{false};
    std::atomic<bool> connectionLost_{false};

    std::string username_;

    // 主线程和接收线程都会输出，必须串行化。
    std::mutex outputMutex_;

    // 登录结果同步：主线程等待，接收线程填写并通知。
    std::mutex loginMutex_;
    std::condition_variable loginCv_;
    bool loginResultReceived_ = false;
    bool loginSuccess_ = false;
    std::string loginResultContent_;

    // 在线用户列表同步：主线程等待，接收线程填写并通知。
    std::mutex listMutex_;
    std::condition_variable listCv_;
    bool listResultReceived_ = false;
    std::vector<std::string> listResultUsers_;
};
