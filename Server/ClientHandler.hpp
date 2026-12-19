#pragma once
#include "../Common/Protocol.hpp"
#include "../Common/Message.hpp"
#include "ServerContext.hpp"
#include <winsock2.h>
#include "ClientManager.hpp"
#include<string.h>
using namespace std;
void handleClient(
    SOCKET clientSocket,
    ClientManager* manager,
    ServerContext* context
);
bool sendAll(SOCKET clientSocket, const string& data);
bool sendJson(SOCKET clientSocket, const Json& message);
void processLogin(
    SOCKET clientSocket,
    ClientManager* manager,
    const Json& message,
    bool& loggedIn
);
void processPrivateChat(
    SOCKET clientSocket,
    ClientManager* manager,
    const Json& message
) ;
void processMessage(
    SOCKET clientSocket,
    ClientManager* manager,
    const Json& message,
    bool& loggedIn,
    bool& shouldClose
) ;
void broadcastMessage(
    SOCKET clientSocket,
    ClientManager* manager,
    const Json& message
);
void processUserList(
    SOCKET clientSocket,
    ClientManager* manager
);