#include <cstddef>
#include<iostream>
#include<winsock2.h>
#include<ws2tcpip.h>
#include<windows.h>
#include<thread>
#include<vector>
#include"ClientHandler.hpp"
#include "ClientManager.hpp"
#include "ServerContext.hpp"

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
    ServerContext context;

    // 保存所有客户端线程
// clientThreads 由主线程统一添加和回收

    cout << "服务器运行中，输入回车关闭服务器。" << endl;

// 单独的控制线程负责接收关闭指令
    thread consoleThread([&context]() {
        cin.get();

        context.running.store(false);

        cout << "收到服务器关闭请求！" << endl;
    });

// 主线程持续监听
    while (context.running.load()) {

        fd_set readSet;
        FD_ZERO(&readSet);
        FD_SET(serverSocket, &readSet);

        timeval timeout{};
        timeout.tv_sec = 0;
        timeout.tv_usec = 500000;

        int ready = select(
            0,
            &readSet,
            nullptr,
            nullptr,
            &timeout
        );

        if (ready == SOCKET_ERROR) {
            if (!context.running.load()) {
                break;
            }

            cout << "select 失败："
                 << WSAGetLastError() << endl;
            break;
        }

        if (ready == 0) {
            continue;
        }

        SOCKET clientSocket = accept(
            serverSocket,
            nullptr,
            nullptr
        );

        if (clientSocket == INVALID_SOCKET) {
            if (!context.running.load()) {
                break;
            }

            cout << "accept 失败："
                 << WSAGetLastError() << endl;
            continue;
        }

        if (!context.running.load()) {
            closesocket(clientSocket);
            break;
        }

    // 记录活动 Socket
        {
            lock_guard<mutex> lock(context.socketMutex);
            context.activeSockets.push_back(clientSocket);
        }

        cout << "新客户端连接成功！" << endl;

    // 创建并保存线程
        context.clientThreads.emplace_back(
            handleClient,
            clientSocket,
            &clientManager,
            &context
        );
}
    
    
    // 第一步：停止监听新连接
    closesocket(serverSocket);

    cout << "服务器停止接受新连接。" << endl;

// 第二步：等待控制线程结束
    if (consoleThread.joinable()) {
        consoleThread.join();
    }

// 第三步：通知所有客户端停止通信
    {
        std::lock_guard<std::mutex> lock(context.socketMutex);

        for (SOCKET s : context.activeSockets) {
            shutdown(s, SD_BOTH);
        }
    }

    cout << "已通知所有客户端线程退出。" << endl;

// 第四步：等待所有客户端线程结束
    for (auto& t : context.clientThreads) {
        if (t.joinable()) {
            t.join();
        }
    }

    cout << "所有客户端线程已结束。" << endl;

// 第五步：释放 Winsock
    WSACleanup();

    cout << "服务器已安全关闭。" << endl;
    return 0;
}
