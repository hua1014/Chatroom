#pragma once

// 小型即时通讯软件 ChatRoom 的公共协议常量。
// 服务器和客户端必须使用同一份文件，禁止各自复制修改。
namespace Protocol
{
    // ---------------- 网络参数 ----------------
    constexpr int SERVER_PORT = 8888;
    constexpr int MAX_CLIENTS = 10;
    constexpr int MAX_MESSAGE_SIZE = 4096;   // 单条 JSON 消息的最大字节数（不含 '\n'）
    constexpr int MAX_USERNAME_LENGTH = 20;  // 用户名字符数上限（不是字节数）

    constexpr char MESSAGE_DELIMITER = '\n';
    constexpr const char* DEFAULT_HOST = "127.0.0.1";

    // ---------------- 客户端 -> 服务器 ----------------
    constexpr const char* LOGIN = "login";          // 登录
    constexpr const char* CHAT = "chat";            // 私聊
    constexpr const char* BROADCAST = "broadcast";  // 群聊
    constexpr const char* LIST = "list";            // 请求在线用户列表
    constexpr const char* QUIT = "quit";            // 退出

    // ---------------- 服务器 -> 客户端 ----------------
    constexpr const char* MESSAGE = "message";          // 聊天消息（私聊/群聊共用）
    constexpr const char* LOGIN_RESULT = "login_result";
    constexpr const char* LIST_RESULT = "list_result";
    // 注意：不能命名为 ERROR。Windows 的 <windows.h> 会把 ERROR 定义成宏，
    // 一旦 Protocol.h 在引入 windows.h 之后被包含就会导致编译错误。
    constexpr const char* ERROR_MESSAGE = "error";

    // ---------------- JSON 字段名 ----------------
    namespace Field
    {
        constexpr const char* TYPE = "type";
        constexpr const char* NAME = "name";
        constexpr const char* FROM = "from";
        constexpr const char* TO = "to";
        constexpr const char* CONTENT = "content";
        constexpr const char* SUCCESS = "success";
        constexpr const char* USERS = "users";
    }
}
