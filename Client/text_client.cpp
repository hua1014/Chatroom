#include <iostream>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <string>

using namespace std;

int main() {
    // 让 Windows 控制台按 UTF-8 接收输入和显示输出，保证中文不会乱码。
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    // 1. 初始化 Winsock
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        cout << "WSAStartup failed!" << endl;
        return 1;
    }

    // 2. 创建 Socket
    SOCKET clientSocket = socket(
        AF_INET,
        SOCK_STREAM,
        IPPROTO_TCP
    );

    if (clientSocket == INVALID_SOCKET) {
        cout << "Socket creation failed!" << endl;
        WSACleanup();
        return 1;
    }

    // 3. 设置服务器地址
    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(8888);

    inet_pton(
        AF_INET,
        "127.0.0.1",
        &serverAddr.sin_addr
    );

    // 4. 连接服务器
    if (connect(
        clientSocket,
        (sockaddr*)&serverAddr,
        sizeof(serverAddr)
    ) == SOCKET_ERROR) {
        cout << "Connect failed: "
             << WSAGetLastError() << endl;

        closesocket(clientSocket);
        WSACleanup();
        return 1;
    }

    cout << "Connected to server!" << endl;
    cout << "输入消息，输入 quit 退出。" << endl;

    // 5. 循环发送消息
    string message;

    while (getline(cin, message)) {
        if (message == "quit") {
            break;
        }

        message += '\n';

        // 处理 send 可能只发送部分数据的情况
        int totalSent = 0;
        while (totalSent < (int)message.size()) {
            int ret = send(
                clientSocket,
                message.c_str() + totalSent,
                (int)message.size() - totalSent,
                0
            );

            if (ret == SOCKET_ERROR || ret == 0) {
                cout << "Send failed!" << endl;
                break;
            }

            totalSent += ret;
        }

        if (totalSent < (int)message.size()) {
            break;
        }
    }

    // 6. 关闭连接
    closesocket(clientSocket);
    WSACleanup();

    cout << "Disconnected!" << endl;
    return 0;
}
