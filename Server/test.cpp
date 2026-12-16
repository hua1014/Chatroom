#include <iostream>
#include "ClientManager.hpp"

using namespace std;

int main() {
    ClientManager manager;

    // 模拟两个客户端
    SOCKET socket1 = 100;
    SOCKET socket2 = 200;

    // 1. 添加用户
    cout << "添加 Alice: "
         << manager.addClient("Alice", socket1) << endl;

    cout << "添加 Bob: "
         << manager.addClient("Bob", socket2) << endl;

    // 2. 尝试重复添加
    cout << "重复添加 Alice: "
         << manager.addClient("Alice", 300) << endl;

    // 3. 根据用户名查找 Socket
    SOCKET result;

    if (manager.findClient("Alice", result)) {
        cout << "Alice 的 Socket: "
             << result << endl;
    }

    // 4. 根据 Socket 查找用户名
    string name;

    if (manager.getUsername(socket2, name)) {
        cout << "Socket 200 对应用户: "
             << name << endl;
    }

    // 5. 获取在线用户
    cout << "当前在线用户：" << endl;

    vector<string> users = manager.getOnlineUsers();

    for (const auto& user : users) {
        cout << user << endl;
    }

    // 6. 删除 Bob
    manager.removeClient(socket2);

    cout << "删除 Bob 后的在线人数: "
         << manager.getOnlineUsers().size() << endl;

    return 0;
}
