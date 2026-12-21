#include <iostream>
#include <string>
#include <winsock2.h>
#include <windows.h>
#include "../Server/Message.hpp"

#ifdef _MSC_VER
#pragma comment(lib, "ws2_32")
#endif

using namespace std;

int main() {
    // Windows 控制台默认是 GBK(936)，而源码和程序输出使用 UTF-8。
    // 在程序启动时切换控制台输入/输出代码页，保证中文正常显示。
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    WSADATA wsaData;
    WSAStartup(MAKEWORD(2, 2), &wsaData);

    SOCKET clientSocket = socket(
        AF_INET,
        SOCK_STREAM,
        IPPROTO_TCP
    );

    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(8888);
    serverAddr.sin_addr.s_addr = inet_addr("127.0.0.1");

    if (connect(
        clientSocket,
        (sockaddr*)&serverAddr,
        sizeof(serverAddr)
    ) == SOCKET_ERROR) {
        cout << "连接服务器失败" << endl;
        closesocket(clientSocket);
        WSACleanup();
        return 1;
    }

    cout << "连接服务器成功" << endl;

    string name;
    cout << "请输入用户名：";
    cin >> name;

    Json message = {
        {"type", "login"},
        {"name", name}
    };

    string data = message.dump() + "\n";

    send(
        clientSocket,
        data.c_str(),
        static_cast<int>(data.size()),
        0
    );

    char buffer[1024]{};

    int ret = recv(
        clientSocket,
        buffer,
        sizeof(buffer) - 1,
        0
    );

    if (ret > 0) {
        buffer[ret] = '\0';

        try {
            Json response = Json::parse(buffer);

            cout << "服务器返回：" << response.dump(4) << endl;
        }
        catch (...) {
            cout << "服务器返回的数据无法解析" << endl;
        }
    }

    cout << "按回车退出..." << endl;
    cin.ignore();
    cin.get();

    closesocket(clientSocket);
    WSACleanup();

    return 0;
}
