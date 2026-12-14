#pragma once
#include<winsock2.h>
#include<vector>
#include<mutex>
#include<string>
class Server{
private:
    SOCKET serverSocket;
    std::vector<SOCKET> clientSockets;
    std::mutex mtx;
    void handleClient(SOCKET clientSocket);
    
};



