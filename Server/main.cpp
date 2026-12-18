#include <cstddef>
#include<iostream>
#include<winsock2.h>
#include<ws2tcpip.h>
#include<windows.h>
#include<thread>
#include<vector>
#include"ClientHandler.hpp"
#include "ClientManager.hpp"
using namespace std;
const int SERVER_PORT = 8888;


   //已在他处实现

// void handleClient(SOCKET clientSocket){
//     cout << "处理客户端线程启动。" << clientSocket << endl;

//     char buffer[1024];
//     string pending;  //暂存尚未处理的数据

//     while(true){
//         int bytesReceived = recv(clientSocket, buffer, sizeof(buffer) - 1, 0);
//         if (bytesReceived == 0) {
//             cout << "客户端已断开连接。" << endl;
//             break;
//         }
//         else if (bytesReceived < 0) {
//             cerr << "接收消息失败: " << WSAGetLastError() << endl;
//             break;
//         }
//         //将本次收到的数据追加到缓存区
//         pending.append(buffer,bytesReceived);
//         if(pending.size() > 4096){
//             cerr << "消息过长，断开客户端！。" << endl;
//             break;
//         }
//         //不断寻找完整消息
//         size_t pos;

//         while((pos = pending.find('\n')) != string::npos){
//             string message = pending.substr(0,pos);

//             //去掉已经处理的信息
//             pending.erase(0,pos);

//             //处理完整消息
//             cout << "收到完整消息: " << message << endl;
//         }


//     }

//     closesocket(clientSocket);

// }


int main(){
    // 让 Windows 控制台按 UTF-8 接收输入和显示输出，保证中文不会乱码。
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        cerr << "WSAStartup 初始化失败: " << WSAGetLastError() << endl;
        return 1;
    }
    cout << "WSAStartup 初始化成功." << endl;

    // 一样公式：2. 创建服务器 Socket
    SOCKET serverSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (serverSocket == INVALID_SOCKET) {
        cerr << "Socket 创建失败: " << WSAGetLastError() << endl;
        WSACleanup();
        return 1;
    }
    cout <<" Socket 创建成功."<<endl;

    //公式+1. 设置服务器地址
    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(SERVER_PORT);
    serverAddr.sin_addr.s_addr = INADDR_ANY;

    // 公式+2：绑定端口
    if(bind(serverSocket,(sockaddr*)&serverAddr,sizeof(serverAddr)) == SOCKET_ERROR){
        cout << "端口绑定失败！错误代码: " << WSAGetLastError() << endl;
        closesocket(serverSocket);
        WSACleanup();
        return 1;
    }
    cout << "端口绑定成功." << endl;

    // 公式+3：监听端口
    if(listen(serverSocket, 5) == SOCKET_ERROR){
        cout << "监听失败！"<< endl;
        closesocket(serverSocket);
        WSACleanup();
        return 1;
    }
    cout << "服务器启动成功"<<endl;
    cout << "正在监听端口：" << SERVER_PORT << endl;
    
    ClientManager clientManager;

    while(true){
        sockaddr_in clientAddr{};
        int clientAddrLen = sizeof(clientAddr);

        // 等待连接
        SOCKET clientSocket = accept(serverSocket, (sockaddr*)&clientAddr, &clientAddrLen);
        
        // 检查是否成功接受客户端连接
        if (clientSocket == INVALID_SOCKET) {
            cerr << "接受客户端连接失败: " << WSAGetLastError() << endl;
            continue;;
        }

        //获取客户端的IP地址和端口号
        char ip[INET_ADDRSTRLEN]{};
        inet_ntop(AF_INET, &clientAddr.sin_addr, ip, sizeof(ip));
        cout << "客户端已连接，IP地址: " << ip << ", 端口: " << ntohs(clientAddr.sin_port) << endl;

                
        // 为每个客户端创建一个新线程

        //acceppt 循环中
        thread clientThread(handleClient, clientSocket,&clientManager);

        // 分离线程，使其在后台运行 
        clientThread.detach();

    }

    //最终公式：清理资源
    closesocket(serverSocket);
    WSACleanup();
    cout << "服务器已关闭" << endl;
    return 0;
}
