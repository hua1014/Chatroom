#pragma once

#include <winsock2.h>
#include "ClientManager.hpp"

void handleClient(SOCKET clientSocket, ClientManager* manager);