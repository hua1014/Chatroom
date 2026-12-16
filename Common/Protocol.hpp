#pragma once

#include <cstddef>

namespace Protocol {

    // 服务器配置
    constexpr int SERVER_PORT = 8888;
    constexpr int MAX_CLIENTS = 10;

    // 消息限制
    constexpr std::size_t MAX_MESSAGE_SIZE = 4096;

    // 消息类型：客户端 -> 服务器
    constexpr char LOGIN[] = "login";
    constexpr char CHAT[] = "chat";
    constexpr char BROADCAST[] = "broadcast";
    constexpr char LIST[] = "list";
    constexpr char QUIT[] = "quit";

    // 消息类型：服务器 -> 客户端
    constexpr char LOGIN_RESULT[] = "login_result";
    constexpr char MESSAGE[] = "message";
    constexpr char LIST_RESULT[] = "list_result";
    // 不能命名为 ERROR：Windows 头文件会把 ERROR 定义成宏。
    constexpr char ERROR_MESSAGE[] = "error";

}
