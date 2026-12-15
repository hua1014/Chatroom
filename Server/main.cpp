#include<iostream>
#include<winsock2.h>
#include<ws2tcpip.h>
using namespace std;
const int SERVER_PORT = 8888;
int main(){
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        cerr << "WSAStartup 初始化失败: " << WSAGetLastError() << endl;
        return 1;
    }
    cout << "WSAStartup 初始化成功." << endl;


    SOCKET serverSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (serverSocket == INVALID_SOCKET) {
        cerr << "Socket 创建失败: " << WSAGetLastError() << endl;
        WSACleanup();
        return 1;
    }
    cout <<" Socket 创建成功."<<endl;


    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(SERVER_PORT);
    serverAddr.sin_addr.s_addr = INADDR_ANY;


    if(bind(serverSocket,(sockaddr*)&serverAddr,sizeof(serverAddr)) == SOCKET_ERROR){
        cout << "端口绑定失败！错误代码: " << WSAGetLastError() << endl;
        closesocket(serverSocket);
        WSACleanup();
        return 1;
    }
    cout << "端口绑定成功." << endl;


    if(listen(serverSocket, 5) == SOCKET_ERROR){
        cout << "监听失败！"<< endl;
        closesocket(serverSocket);
        WSACleanup();
        return 1;
    }
    cout << "服务器启动成功"<<endl;
    cout << "正在监听端口：" << SERVER_PORT << endl;                                                                                                                                                                                                                                                                                     
    cout << "输入回车键关闭服务器。" << endl;
    
    
    while(true){
        sockaddr_in clientAddr{};
        int clientAddrLen = sizeof(clientAddr);

        SOCKET clientSocket = accept(serverSocket, (sockaddr*)&clientAddr, &clientAddrLen);
        if (clientSocket == INVALID_SOCKET) {
            cerr << "接受客户端连接失败: " << WSAGetLastError() << endl;
            break;
        }

        char ip[INET_ADDRSTRLEN]{};
        inet_ntop(AF_INET, &clientAddr.sin_addr, ip, sizeof(ip));
        cout << "客户端已连接，IP地址: " << ip << ", 端口: " << ntohs(clientAddr.sin_port) << endl;
    }

    
    closesocket(serverSocket);
    WSACleanup();
    cout << "服务器已关闭" << endl;
    return 0;
}