#include <iostream>
#include <winsock2.h>
#include <ws2tcpip.h>

using namespace std;

int main() {
    // 1. 初始化 Winsock
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        cout << "WSAStartup failed!" << endl;
        return 1;
    }

    // 2. 创建客户端 Socket
    SOCKET clientSocket = socket(
        AF_INET,
        SOCK_STREAM,
        IPPROTO_TCP
    );

    if (clientSocket == INVALID_SOCKET) {
        cout << "socket failed!" << endl;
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

    // 5. 暂时保持连接，等待用户操作
    cin.get();

    // 6. 关闭资源
    closesocket(clientSocket);
    WSACleanup();

    return 0;
}
