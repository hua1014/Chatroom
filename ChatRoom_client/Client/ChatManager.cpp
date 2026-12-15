#include "ChatManager.h"

#include <chrono>
#include <cctype>
#include <cstddef>
#include <iostream>
#include <sstream>
#include <utility>

namespace
{
    constexpr int RECEIVE_POLL_TIMEOUT_MS = 200;
    constexpr int LOGIN_TIMEOUT_SECONDS = 10;
    constexpr int LIST_TIMEOUT_SECONDS = 5;
    constexpr const char* INPUT_PROMPT = "> ";

    std::string trimCopy(const std::string& value)
    {
        std::size_t begin = 0;
        while (begin < value.size() &&
               std::isspace(static_cast<unsigned char>(value[begin])))
        {
            ++begin;
        }

        std::size_t end = value.size();
        while (end > begin &&
               std::isspace(static_cast<unsigned char>(value[end - 1])))
        {
            --end;
        }
        return value.substr(begin, end - begin);
    }

    std::string toLowerAscii(std::string value)
    {
        for (char& character : value)
        {
            if (character >= 'A' && character <= 'Z')
            {
                character = static_cast<char>(character - 'A' + 'a');
            }
        }
        return value;
    }

    // 校验用户名：UTF-8 合法、1~20 个字符、不含控制字符。
    // 这里按 Unicode 字符计数，而不是按字节计数。空格是允许的。
    bool validateUsername(const std::string& name, std::string& reason)
    {
        if (name.empty())
        {
            reason = "用户名不能为空。";
            return false;
        }

        std::size_t characterCount = 0;
        for (std::size_t i = 0; i < name.size();)
        {
            const unsigned char lead = static_cast<unsigned char>(name[i]);
            std::size_t length = 0;
            unsigned int codePoint = 0;

            if (lead < 0x80)
            {
                length = 1;
                codePoint = lead;
            }
            else if ((lead & 0xE0) == 0xC0)
            {
                length = 2;
                codePoint = lead & 0x1F;
            }
            else if ((lead & 0xF0) == 0xE0)
            {
                length = 3;
                codePoint = lead & 0x0F;
            }
            else if ((lead & 0xF8) == 0xF0)
            {
                length = 4;
                codePoint = lead & 0x07;
            }
            else
            {
                reason = "用户名不是有效的 UTF-8 文本。";
                return false;
            }

            if (i + length > name.size())
            {
                reason = "用户名不是有效的 UTF-8 文本。";
                return false;
            }

            for (std::size_t j = 1; j < length; ++j)
            {
                const unsigned char continuation =
                    static_cast<unsigned char>(name[i + j]);
                if ((continuation & 0xC0) != 0x80)
                {
                    reason = "用户名不是有效的 UTF-8 文本。";
                    return false;
                }
                codePoint = (codePoint << 6) | (continuation & 0x3F);
            }

            const bool overlong =
                (length == 2 && codePoint < 0x80) ||
                (length == 3 && codePoint < 0x800) ||
                (length == 4 && codePoint < 0x10000);
            const bool invalidCodePoint =
                codePoint > 0x10FFFF ||
                (codePoint >= 0xD800 && codePoint <= 0xDFFF);
            if (overlong || invalidCodePoint)
            {
                reason = "用户名不是有效的 UTF-8 文本。";
                return false;
            }

            if (codePoint < 0x20 || codePoint == 0x7F)
            {
                reason = "用户名不能包含控制字符。";
                return false;
            }

            ++characterCount;
            i += length;
        }

        if (characterCount > static_cast<std::size_t>(Protocol::MAX_USERNAME_LENGTH))
        {
            reason = "用户名最多 " + std::to_string(Protocol::MAX_USERNAME_LENGTH) + " 个字符。";
            return false;
        }

        return true;
    }

    bool getStringField(const Message::Json& object, const char* field, std::string& value)
    {
        const auto found = object.find(field);
        if (found == object.end() || !found->is_string())
        {
            return false;
        }
        value = found->get<std::string>();
        return true;
    }

    // 解析 /msg 后面的参数。用户名可以写成不带空格的普通形式，
    // 也可以写成 "Alice Smith" 这种带双引号的形式。
    bool parseTargetAndContent(
        const std::string& arguments, std::string& target, std::string& content)
    {
        if (arguments.empty())
        {
            return false;
        }

        if (arguments.front() == '"')
        {
            const std::size_t closingQuote = arguments.find('"', 1);
            if (closingQuote == std::string::npos)
            {
                return false;
            }
            if (closingQuote + 1 >= arguments.size() ||
                !std::isspace(static_cast<unsigned char>(arguments[closingQuote + 1])))
            {
                return false;
            }
            target = trimCopy(arguments.substr(1, closingQuote - 1));
            content = trimCopy(arguments.substr(closingQuote + 1));
        }
        else
        {
            const std::size_t targetEnd = arguments.find_first_of(" \t");
            if (targetEnd == std::string::npos)
            {
                return false;
            }
            target = trimCopy(arguments.substr(0, targetEnd));
            content = trimCopy(arguments.substr(targetEnd + 1));
        }

        return !target.empty() && !content.empty();
    }
}

ChatManager::ChatManager() = default;

ChatManager::~ChatManager()
{
    stop();
}

bool ChatManager::run(const std::string& host, int port)
{
    loggedIn_.store(false);
    connectionLost_.store(false);
    running_.store(false);
    username_.clear();

    if (!client_.connectServer(host, port))
    {
        const std::string targetHost = host.empty() ? Protocol::DEFAULT_HOST : host;
        std::ostringstream detail;
        detail << "[系统] 无法连接服务器 " << targetHost << ':' << port
               << "（Winsock 错误码 " << client_.lastError() << "）。";
        printLine(detail.str());
        printLine("[系统] 请确认服务器已启动，且 IP 地址和端口正确。");
        return false;
    }

    running_.store(true);
    receiverThread_ = std::thread(&ChatManager::receiverLoop, this);

    const bool loginOk = login();
    if (loginOk)
    {
        if (!running_.load())
        {
            printLine("[系统] 登录后与服务器的连接已断开。");
        }
        else
        {
            commandLoop();
        }
    }

    stop();
    return loginOk;
}

bool ChatManager::login()
{
    std::string name;
    while (true)
    {
        printPrompt("请输入昵称（1-20 个字符）：");

        if (!std::getline(std::cin, name))
        {
            printLine("");
            printLine("[系统] 输入结束，未登录。");
            return false;
        }

        name = trimCopy(name);

        std::string reason;
        if (validateUsername(name, reason))
        {
            break;
        }
        printLine("[系统] " + reason);
    }

    {
        std::lock_guard<std::mutex> lock(loginMutex_);
        loginResultReceived_ = false;
        loginSuccess_ = false;
        loginResultContent_.clear();
    }

    username_ = name;

    if (!sendJson(Message::makeLogin(name), "登录请求"))
    {
        return false;
    }

    bool success = false;
    std::string content;
    const LoginWaitResult waitResult = waitForLoginResult(success, content);

    if (waitResult == LoginWaitResult::Timeout)
    {
        printLine("[系统] 等待登录结果超时。");
        return false;
    }
    if (waitResult == LoginWaitResult::Disconnected)
    {
        printLine("[系统] 登录失败：与服务器的连接已断开。");
        return false;
    }

    if (!success)
    {
        printLine("[系统] 登录失败：" + content);
        return false;
    }

    loggedIn_.store(true);
    printLine("[系统] " + content);
    printHelp();
    return true;
}

bool ChatManager::sendPrivateMessage(const std::string& to, const std::string& content)
{
    if (!loggedIn_.load())
    {
        printLine("[系统] 请先登录。");
        return false;
    }
    if (to.empty() || content.empty())
    {
        printLine("[系统] 目标用户和消息内容不能为空。");
        return false;
    }

    std::string reason;
    if (!validateUsername(to, reason))
    {
        printLine("[系统] 目标用户名无效：" + reason);
        return false;
    }

    return sendJson(Message::makeChat(to, content), "私聊消息");
}

bool ChatManager::sendBroadcast(const std::string& content)
{
    if (!loggedIn_.load())
    {
        printLine("[系统] 请先登录。");
        return false;
    }
    if (content.empty())
    {
        printLine("[系统] 群聊内容不能为空。");
        return false;
    }

    return sendJson(Message::makeBroadcast(content), "群聊消息");
}

bool ChatManager::requestUserList()
{
    if (!loggedIn_.load())
    {
        printLine("[系统] 请先登录。");
        return false;
    }

    {
        std::lock_guard<std::mutex> lock(listMutex_);
        listResultReceived_ = false;
        listResultUsers_.clear();
    }

    if (!sendJson(Message::makeList(), "在线用户请求"))
    {
        return false;
    }

    std::vector<std::string> users;
    {
        std::unique_lock<std::mutex> lock(listMutex_);
        const bool finished = listCv_.wait_for(
            lock,
            std::chrono::seconds(LIST_TIMEOUT_SECONDS),
            [this] { return listResultReceived_ || !running_.load(); });

        if (!finished)
        {
            lock.unlock();
            printLine("[系统] 查询在线用户超时。");
            return false;
        }
        if (!listResultReceived_)
        {
            lock.unlock();
            printLine("[系统] 与服务器的连接已断开，无法获取在线用户。");
            return false;
        }
        users = listResultUsers_;
    }

    std::ostringstream listText;
    listText << "[在线用户] (" << users.size() << ")";
    if (users.empty())
    {
        listText << "：无";
    }
    else
    {
        listText << "：";
        for (std::size_t i = 0; i < users.size(); ++i)
        {
            if (i != 0)
            {
                listText << ", ";
            }
            listText << users[i];
        }
    }

    printLine(listText.str());
    return true;
}

bool ChatManager::sendQuit()
{
    const bool sent = sendJson(Message::makeQuit(), "退出请求");
    running_.store(false);
    loginCv_.notify_all();
    listCv_.notify_all();
    return sent;
}

void ChatManager::processMessage(const std::string& message)
{
    Message::Json json;
    if (!Message::parse(message, json))
    {
        printIncoming("[系统] 无法解析服务器发来的消息。");
        return;
    }

    std::string type;
    if (!getStringField(json, Protocol::Field::TYPE, type))
    {
        printIncoming("[系统] 服务器消息缺少 type 字段。");
        return;
    }

    if (type == Protocol::LOGIN_RESULT)
    {
        bool success = false;
        const auto found = json.find(Protocol::Field::SUCCESS);
        if (found != json.end() && found->is_boolean())
        {
            success = found->get<bool>();
        }

        std::string content;
        if (!getStringField(json, Protocol::Field::CONTENT, content))
        {
            content = success ? "登录成功" : "登录失败";
        }

        {
            std::lock_guard<std::mutex> lock(loginMutex_);
            loginSuccess_ = success;
            loginResultContent_ = content;
            loginResultReceived_ = true;
        }
        loginCv_.notify_all();
        return;
    }

    if (type == Protocol::MESSAGE)
    {
        std::string from;
        std::string content;
        if (!getStringField(json, Protocol::Field::FROM, from) ||
            !getStringField(json, Protocol::Field::CONTENT, content))
        {
            printIncoming("[系统] 服务器发来的聊天消息缺少 from 或 content 字段。");
            return;
        }
        displayMessage(from, content);
        return;
    }

    if (type == Protocol::LIST_RESULT)
    {
        std::vector<std::string> users;
        bool valid = false;

        const auto found = json.find(Protocol::Field::USERS);
        if (found != json.end() && found->is_array())
        {
            valid = true;
            for (const auto& item : *found)
            {
                if (!item.is_string())
                {
                    valid = false;
                    break;
                }
                users.push_back(item.get<std::string>());
            }
        }

        if (!valid)
        {
            printIncoming("[系统] 服务器返回的在线用户列表格式错误。");
            return;
        }

        {
            std::lock_guard<std::mutex> lock(listMutex_);
            listResultUsers_ = std::move(users);
            listResultReceived_ = true;
        }
        listCv_.notify_all();
        return;
    }

    if (type == Protocol::ERROR_MESSAGE)
    {
        std::string content;
        if (!getStringField(json, Protocol::Field::CONTENT, content))
        {
            content = "服务器返回了未知错误。";
        }
        printIncoming("[错误] " + content);
        return;
    }

    printIncoming("[系统] 收到未知类型的服务器消息：" + type);
}

void ChatManager::displayMessage(const std::string& from, const std::string& content)
{
    printIncoming("[聊天] " + from + "：" + content);
}

void ChatManager::receiverLoop()
{
    std::string message;
    while (running_.load())
    {
        const Client::ReceiveResult result =
            client_.receiveMessage(message, RECEIVE_POLL_TIMEOUT_MS);

        if (result == Client::ReceiveResult::Timeout)
        {
            continue;
        }
        if (result == Client::ReceiveResult::Message)
        {
            processMessage(message);
            continue;
        }

        // 服务器关闭连接或网络出错。只有本次是“意外断开”时才通知主线程。
        if (running_.exchange(false))
        {
            connectionLost_.store(true);
            loginCv_.notify_all();
            listCv_.notify_all();

            if (loggedIn_.load())
            {
                printIncoming("[系统] 与服务器的连接已断开，请按回车退出。");
            }
        }
        break;
    }
}

void ChatManager::commandLoop()
{
    while (running_.load())
    {
        printPrompt(INPUT_PROMPT);

        std::string line;
        if (!std::getline(std::cin, line))
        {
            printLine("");
            if (running_.load())
            {
                printLine("[系统] 输入结束，正在退出。");
                sendQuit();
            }
            break;
        }

        if (!running_.load())
        {
            break;
        }

        line = trimCopy(line);
        if (line.empty())
        {
            continue;
        }

        std::string command;
        std::string arguments;
        const std::size_t separator = line.find_first_of(" \t");
        if (separator == std::string::npos)
        {
            command = line;
        }
        else
        {
            command = line.substr(0, separator);
            arguments = trimCopy(line.substr(separator + 1));
        }
        command = toLowerAscii(command);

        if (command == "/help" || command == "help")
        {
            printHelp();
            continue;
        }

        if (command == "/list" || command == "list")
        {
            requestUserList();
            continue;
        }

        if (command == "/quit" || command == "/exit" ||
            command == "quit" || command == "exit")
        {
            sendQuit();
            break;
        }

        if (command == "/msg" || command == "/private" ||
            command == "msg" || command == "private")
        {
            std::string target;
            std::string content;
            if (!parseTargetAndContent(arguments, target, content))
            {
                printLine("[系统] 用法：/msg <用户> <内容>");
                printLine("[系统] 用户名含空格时写成：/msg \"Alice Smith\" 你好");
                continue;
            }

            sendPrivateMessage(target, content);
            continue;
        }

        if (command == "/all" || command == "/broadcast" ||
            command == "all" || command == "broadcast")
        {
            if (arguments.empty())
            {
                printLine("[系统] 用法：/all <内容>");
                continue;
            }
            sendBroadcast(arguments);
            continue;
        }

        printLine("[系统] 未知命令。输入 /help 查看帮助。");
    }
}

void ChatManager::printHelp()
{
    printLine("[系统] 可用命令：");
    printLine("  /msg <用户> <内容>   发送私聊");
    printLine("  用户名含空格时写成：/msg \"Alice Smith\" 你好");
    printLine("  /all <内容>          发送群聊");
    printLine("  /list                查看在线用户");
    printLine("  /quit                退出");
    printLine("  /help                显示本帮助");
}

void ChatManager::printPrompt(const std::string& text)
{
    std::lock_guard<std::mutex> lock(outputMutex_);
    std::cout << text << std::flush;
}

void ChatManager::printLine(const std::string& text)
{
    std::lock_guard<std::mutex> lock(outputMutex_);
    std::cout << text << '\n' << std::flush;
}

void ChatManager::printIncoming(const std::string& text)
{
    std::lock_guard<std::mutex> lock(outputMutex_);
    std::cout << '\n' << text << '\n';
    if (running_.load() && loggedIn_.load())
    {
        std::cout << INPUT_PROMPT;
    }
    std::cout << std::flush;
}

void ChatManager::stop()
{
    running_.store(false);
    loginCv_.notify_all();
    listCv_.notify_all();

    if (receiverThread_.joinable())
    {
        receiverThread_.join();
    }
    client_.disconnectServer();
}

bool ChatManager::sendJson(const Message::Json& message, const std::string& description)
{
    const std::string text = Message::serialize(message);
    if (text.size() > static_cast<std::size_t>(Protocol::MAX_MESSAGE_SIZE))
    {
        std::ostringstream detail;
        detail << "[系统] " << description << "超过协议上限（"
               << Protocol::MAX_MESSAGE_SIZE << " 字节），未发送。";
        printLine(detail.str());
        return false;
    }

    if (!client_.sendMessage(text))
    {
        markDisconnected();
        printLine("[系统] " + description + "发送失败，与服务器的连接已断开。");
        return false;
    }
    return true;
}

ChatManager::LoginWaitResult ChatManager::waitForLoginResult(
    bool& success, std::string& content)
{
    std::unique_lock<std::mutex> lock(loginMutex_);
    const bool finished = loginCv_.wait_for(
        lock,
        std::chrono::seconds(LOGIN_TIMEOUT_SECONDS),
        [this] { return loginResultReceived_ || !running_.load(); });

    if (!finished)
    {
        return LoginWaitResult::Timeout;
    }
    if (loginResultReceived_)
    {
        success = loginSuccess_;
        content = loginResultContent_;
        return LoginWaitResult::Received;
    }
    return LoginWaitResult::Disconnected;
}

void ChatManager::markDisconnected()
{
    if (running_.exchange(false))
    {
        connectionLost_.store(true);
        loginCv_.notify_all();
        listCv_.notify_all();
    }
}
