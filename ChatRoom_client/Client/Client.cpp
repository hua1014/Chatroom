#include "Client.h"

#include <algorithm>
#include <cstddef>
#include <chrono>
#include <utility>

namespace
{
    constexpr int RECV_CHUNK_SIZE = 4096;
    constexpr int SEND_CHUNK_SIZE = 64 * 1024;
}

Client::Client() = default;

Client::~Client()
{
    disconnectServer();
}

bool Client::connectServer(const std::string& host, int port)
{
    if (connected_.load())
    {
        return true;
    }

    // 清理上一次连接留下的状态。
    if (socket_ != INVALID_SOCKET)
    {
        closesocket(socket_);
        socket_ = INVALID_SOCKET;
    }
    if (wsaStarted_)
    {
        WSACleanup();
        wsaStarted_ = false;
    }
    receiveBuffer_.clear();

    if (port < 1 || port > 65535)
    {
        lastError_.store(WSAEINVAL);
        return false;
    }

    WSADATA wsaData{};
    const int startupResult = WSAStartup(MAKEWORD(2, 2), &wsaData);
    if (startupResult != 0)
    {
        lastError_.store(startupResult);
        return false;
    }
    wsaStarted_ = true;

    const std::string targetHost = host.empty() ? Protocol::DEFAULT_HOST : host;

    SOCKET newSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (newSocket == INVALID_SOCKET)
    {
        lastError_.store(WSAGetLastError());
        WSACleanup();
        wsaStarted_ = false;
        return false;
    }

    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(static_cast<u_short>(port));

    if (inet_pton(AF_INET, targetHost.c_str(), &serverAddr.sin_addr) != 1)
    {
        lastError_.store(WSAEINVAL);
        closesocket(newSocket);
        WSACleanup();
        wsaStarted_ = false;
        return false;
    }

    if (connect(newSocket, reinterpret_cast<sockaddr*>(&serverAddr), sizeof(serverAddr)) == SOCKET_ERROR)
    {
        lastError_.store(WSAGetLastError());
        closesocket(newSocket);
        WSACleanup();
        wsaStarted_ = false;
        return false;
    }

    socket_ = newSocket;
    connected_.store(true);
    return true;
}

bool Client::sendMessage(const std::string& message)
{
    // JSON 文本本身不能含有裸换行，否则会破坏“一行一条消息”的边界。
    if (message.find('\n') != std::string::npos ||
        message.find('\r') != std::string::npos)
    {
        lastError_.store(WSAEINVAL);
        return false;
    }

    if (message.size() > static_cast<std::size_t>(Protocol::MAX_MESSAGE_SIZE))
    {
        lastError_.store(WSAEMSGSIZE);
        return false;
    }

    std::lock_guard<std::mutex> lock(sendMutex_);
    if (!isConnected())
    {
        lastError_.store(WSAENOTCONN);
        return false;
    }

    std::string line;
    line.reserve(message.size() + 1);
    line.append(message);
    line.push_back(Protocol::MESSAGE_DELIMITER);

    if (!sendAll(line.data(), line.size()))
    {
        connected_.store(false);
        return false;
    }
    return true;
}

Client::ReceiveResult Client::receiveMessage(std::string& message, int timeoutMs)
{
    if (extractLine(message))
    {
        return ReceiveResult::Message;
    }
    if (!isConnected())
    {
        return ReceiveResult::Closed;
    }
    if (receiveBuffer_.size() > static_cast<std::size_t>(Protocol::MAX_MESSAGE_SIZE + 1))
    {
        lastError_.store(WSAEMSGSIZE);
        connected_.store(false);
        return ReceiveResult::Closed;
    }

    // 整次调用共用一个截止时间，持续收到半包也能按时检查退出标志。
    using namespace std::chrono;
    const auto deadline = steady_clock::now() + milliseconds(std::max(0, timeoutMs));
    while (connected_.load())
    {
        fd_set readSet;
        FD_ZERO(&readSet);
        FD_SET(socket_, &readSet);

        const auto remaining = duration_cast<microseconds>(deadline - steady_clock::now()).count();
        const auto waitUs = remaining > 0 ? remaining : 0;
        timeval timeout{};
        timeout.tv_sec = static_cast<long>(waitUs / 1000000);
        timeout.tv_usec = static_cast<long>(waitUs % 1000000);

        const int ready = select(0, &readSet, nullptr, nullptr, &timeout);
        if (ready == SOCKET_ERROR)
        {
            lastError_.store(WSAGetLastError());
            connected_.store(false);
            return ReceiveResult::Closed;
        }
        if (ready == 0)
        {
            return ReceiveResult::Timeout;
        }

        char buffer[RECV_CHUNK_SIZE];
        const int received = recv(socket_, buffer, RECV_CHUNK_SIZE, 0);
        if (received == 0)
        {
            // 对端正常关闭连接。
            connected_.store(false);
            return ReceiveResult::Closed;
        }
        if (received == SOCKET_ERROR)
        {
            lastError_.store(WSAGetLastError());
            connected_.store(false);
            return ReceiveResult::Closed;
        }

        receiveBuffer_.append(buffer, static_cast<std::size_t>(received));

        if (extractLine(message))
        {
            return ReceiveResult::Message;
        }
        if (!connected_.load())
        {
            return ReceiveResult::Closed;
        }
        if (receiveBuffer_.size() > static_cast<std::size_t>(Protocol::MAX_MESSAGE_SIZE + 1))
        {
            // 超过最大长度仍没有换行符，说明对方没有遵守协议。
            lastError_.store(WSAEMSGSIZE);
            connected_.store(false);
            return ReceiveResult::Closed;
        }
        if (steady_clock::now() >= deadline)
        {
            return ReceiveResult::Timeout;
        }
    }

    return ReceiveResult::Closed;
}

void Client::disconnectServer()
{
    connected_.store(false);

    if (socket_ != INVALID_SOCKET)
    {
        shutdown(socket_, SD_BOTH);
        closesocket(socket_);
        socket_ = INVALID_SOCKET;
    }
    if (wsaStarted_)
    {
        WSACleanup();
        wsaStarted_ = false;
    }
    receiveBuffer_.clear();
}

bool Client::isConnected() const
{
    return connected_.load() && socket_ != INVALID_SOCKET;
}

int Client::lastError() const
{
    return lastError_.load();
}

bool Client::sendAll(const char* data, std::size_t length)
{
    std::size_t totalSent = 0;
    while (totalSent < length)
    {
        const std::size_t remaining = length - totalSent;
        const int chunk = static_cast<int>(std::min<std::size_t>(remaining, SEND_CHUNK_SIZE));

        const int sent = send(socket_, data + totalSent, chunk, 0);
        if (sent == SOCKET_ERROR)
        {
            const int error = WSAGetLastError();
            if (error == WSAEINTR)
            {
                continue;
            }
            lastError_.store(error);
            return false;
        }
        if (sent == 0)
        {
            lastError_.store(WSAECONNRESET);
            return false;
        }
        totalSent += static_cast<std::size_t>(sent);
    }
    return true;
}

bool Client::extractLine(std::string& message)
{
    const std::size_t newlinePosition = receiveBuffer_.find(Protocol::MESSAGE_DELIMITER);
    if (newlinePosition == std::string::npos)
    {
        return false;
    }

    message.assign(receiveBuffer_, 0, newlinePosition);
    receiveBuffer_.erase(0, newlinePosition + 1);

    if (!message.empty() && message.back() == '\r')
    {
        message.pop_back();
    }

    if (message.size() > static_cast<std::size_t>(Protocol::MAX_MESSAGE_SIZE))
    {
        lastError_.store(WSAEMSGSIZE);
        connected_.store(false);
        message.clear();
        return false;
    }

    return true;
}
