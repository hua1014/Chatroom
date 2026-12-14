#include "ChatManager.h"

#include <windows.h>

#include <cstdlib>
#include <iostream>
#include <string>

namespace
{
    void printUsage(const char* program)
    {
        std::cout << "用法：" << program << " [服务器 IPv4 地址] [端口]\n"
                  << "示例：\n"
                  << "  " << program << "\n"
                  << "  " << program << " 127.0.0.1 8888\n"
                  << "  " << program << " 192.168.1.10\n"
                  << "不填服务器地址时使用 " << Protocol::DEFAULT_HOST
                  << "，不填端口时使用 " << Protocol::SERVER_PORT << "。\n";
    }

    bool parsePort(const char* text, int& port)
    {
        char* end = nullptr;
        const long value = std::strtol(text, &end, 10);
        if (end == text || *end != '\0' || value < 1 || value > 65535)
        {
            return false;
        }
        port = static_cast<int>(value);
        return true;
    }
}

int main(int argc, char* argv[])
{
    // 让 Windows 控制台按 UTF-8 接收输入和显示输出，保证中文不会乱码。
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    std::ios::sync_with_stdio(false);

    std::string host = Protocol::DEFAULT_HOST;
    int port = Protocol::SERVER_PORT;

    if (argc == 2 &&
        (std::string(argv[1]) == "--help" || std::string(argv[1]) == "-h"))
    {
        printUsage(argv[0]);
        return 0;
    }

    if (argc > 3)
    {
        printUsage(argv[0]);
        return 2;
    }

    if (argc >= 2)
    {
        host = argv[1];
        if (host.empty())
        {
            host = Protocol::DEFAULT_HOST;
        }
    }
    if (argc == 3 && !parsePort(argv[2], port))
    {
        std::cerr << "[系统] 端口必须是 1~65535 之间的整数。\n";
        printUsage(argv[0]);
        return 2;
    }

    std::cout << "ChatRoom 客户端 —— 服务器 " << host << ':' << port << '\n';

    ChatManager manager;
    return manager.run(host, port) ? 0 : 1;
}
