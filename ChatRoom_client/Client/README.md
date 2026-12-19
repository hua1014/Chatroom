# ChatRoom 客户端（成员 B）

基于 Winsock2 的 Windows 命令行即时通讯客户端，按小组约定的
**TCP + JSON + `\n` 分帧** 协议实现。支持模拟服务器自测和 C++ 服务端本机联调。

## 一、已完成的功能

- 登录：发送 `login`，等待并处理 `login_result`。
- 私聊：发送 `chat`（只携带 `to` 和 `content`，不伪造 `from`）。
- 群聊：发送 `broadcast`。
- 在线列表：发送 `list`，解析 `list_result`。
- 退出：发送 `quit` 后关闭连接。
- 接收线程：主线程负责输入，接收线程持续接收服务器消息，二者不互相阻塞。
- 消息分帧：处理 TCP 粘包/拆包，按 `\n` 切分完整消息，兼容 `\r\n`。
- 错误处理：处理 `error`；检测服务器断开、发送失败和超时。
- 中文支持：全链路 UTF-8；Windows 控制台设置为 UTF-8；JSON 以原始 UTF-8 发送中文。
- 协议限制：单条 JSON 不超过 4096 字节（不含 `\n`）；用户名 1～20 个 Unicode 字符。
- 线程安全：发送串行化；共享输出加锁；登录/list 结果用条件变量同步。
- 完整发送：`send()` 只发送部分数据时循环发送剩余部分。
- 参数支持：可指定服务器 IPv4 地址和端口，默认 `127.0.0.1:8888`。

## 二、文件说明

| 文件 | 作用 |
|------|------|
| `Client/main.cpp` | 程序入口、参数解析、控制台 UTF-8 设置 |
| `Client/Client.h` / `Client.cpp` | Winsock 网络层：连接、收发、按行分帧 |
| `Client/ChatManager.h` / `ChatManager.cpp` | 业务层：登录、命令解析、消息处理、接收线程 |
| `Common/Protocol.h` | 端口、长度限制、消息类型、字段名常量 |
| `Common/Message.h` | JSON 消息构造与解析辅助函数 |
| `third_party/nlohmann/json.hpp` | nlohmann/json 3.11.3 单头文件（MIT） |
| `Tests/mock_server.py` | **仅用于客户端自测** 的 Python 模拟服务器 |
| `Tests/test_client.py` | 自动启动多个客户端并进行端到端测试 |
| `build_client.bat` | MinGW-w64 一键编译脚本 |

> 编译客户端时需保留仓库根目录的 `Common/ChatLimits.hpp` 和 `Common/Username.hpp`。
> 两端共用消息长度上限和昵称校验。服务端按转发后的 JSON 字节数检查长度，
> 超过 4096 字节时只向发送者报告错误。

## 三、编译

环境：Windows + MinGW-w64 g++（支持 C++17），依赖系统自带的 `ws2_32`。
JSON 库已经放在 `third_party/` 中，不需要联网下载。

在项目根目录（`ChatRoom/`）执行：

```bat
build_client.bat
```

或手动执行：

```bat
g++ -std=c++17 -O2 -Wall -Wextra -pedantic ^
    -finput-charset=UTF-8 -fexec-charset=UTF-8 ^
    -static -Ithird_party ^
    Client\main.cpp Client\Client.cpp Client\ChatManager.cpp ^
    -o build\ChatRoomClient.exe -lws2_32
```

`-static` 会把 MinGW 运行库一起链接进去，方便在没有安装 MinGW 运行库的电脑上演示。
如果本机 `g++` 不在 PATH 中，请先把 MinGW 的 `bin` 目录加入 PATH。

## 四、运行

先启动服务器（成员 A 的 Server，测试时可用 `Tests/mock_server.py`），再启动客户端：

```bat
build\ChatRoomClient.exe
build\ChatRoomClient.exe 127.0.0.1 8888
build\ChatRoomClient.exe 192.168.1.10
```

- 只填 IP：端口使用默认 8888。
- 两台电脑联调时，客户端必须填服务器电脑的局域网 IPv4 地址，不能填 `127.0.0.1`。
- 当前只支持 IPv4 点分十进制地址，不支持域名/IPv6。

### 命令

| 命令 | 作用 | 示例 |
|------|------|------|
| `/msg <用户> <内容>` | 私聊 | `/msg Bob 你好` |
| `/msg "<用户>" <内容>` | 用户名含空格时 | `/msg "Alice Smith" 你好` |
| `/all <内容>` | 群聊 | `/all 大家好` |
| `/list` | 查看在线用户 | `/list` |
| `/quit` | 退出 | `/quit` |
| `/help` | 帮助 | `/help` |

登录成功后服务器返回 `login_result`。重复昵称、空昵称、超长昵称都会导致登录失败并退出程序，
重新运行客户端即可。正常退出后服务器应更新在线列表；如果直接关闭窗口，服务器也应通过
TCP 断开检测清理用户。

当服务器主动断开而用户正在等待输入时，客户端会打印
`[系统] 与服务器的连接已断开，请按回车退出。`，按一次回车后结束。

## 五、对外接口

### Client 网络层

```cpp
bool connectServer(const std::string& host = Protocol::DEFAULT_HOST,
                   int port = Protocol::SERVER_PORT);
bool sendMessage(const std::string& message);
ReceiveResult receiveMessage(std::string& message, int timeoutMs = 200);
void disconnectServer();
bool isConnected() const;
int lastError() const;
```

`ReceiveResult` 为 `Message`、`Timeout`、`Closed` 三种状态；超时用于让接收线程
能够定期检查程序是否正在退出。

### ChatManager 业务层

```cpp
bool run(const std::string& host = Protocol::DEFAULT_HOST,
         int port = Protocol::SERVER_PORT);
bool login();
bool sendPrivateMessage(const std::string& to, const std::string& content);
bool sendBroadcast(const std::string& content);
bool requestUserList();
bool sendQuit();
void processMessage(const std::string& message);
void displayMessage(const std::string& from, const std::string& content);
```

与最初讨论稿相比，发送类函数和 `login()` 返回 `bool` 以便报告失败，函数名称未变。

### 公共协议文件

`Common/Protocol.h` 和 `Common/Message.h` 提供的是服务器、客户端共用的常量和
消息构造函数。消息方向、字段和格式仍以小组确定的协议为准：

| 功能 | 客户端发送 | 服务器返回 |
|------|------------|------------|
| 登录 | `login` | `login_result` |
| 私聊 | `chat` | `message` |
| 群聊 | `broadcast` | `message` |
| 在线列表 | `list` | `list_result` |
| 退出 | `quit` | 关闭连接 |
| 错误 | — | `error` |

## 六、与成员 A、C 的对接确认点

1. **`Protocol::ERROR` 已改名为 `Protocol::ERROR_MESSAGE`**。  
   Windows 的 `<windows.h>` 会把 `ERROR` 定义成宏，头文件包含顺序不同就会编译失败。
   A 的服务器代码如果使用该常量，必须使用 `Protocol::ERROR_MESSAGE`。
2. **`Common` 必须统一。**  
   A、B、C 必须引用同一份 `Protocol.h`、`Message.h`，不能各自复制后修改。
   C 如果修改字段或类型，应同时通知 A 和 B。
3. **登录响应的格式。**  
   服务器必须对每个 `login` 返回 `login_result`，含 `success` 和 `content`；
   登录失败时本客户端会退出，不会在同一个连接上重新输入昵称。
4. **`message` 目前不区分私聊和群聊。**  
   协议中的 `message` 只有 `from`、`content`，客户端统一显示为 `[聊天] from：content`。
   如果老师或展示需要区分私聊/群聊，建议所有成员同步增加 `scope` 或 `to` 字段，
   不能由服务器或客户端单方面添加后依赖它。
5. **服务器负责身份和转发。**  
   客户端发送 `chat` 时不带 `from`；服务器必须根据当前 Socket 确定发送者，
   并只把私聊转发给目标用户。群聊应转发给所有已登录用户，包括发送者本人。
6. **长度限制一致。**  
   4096 字节指序列化后的 JSON 文本长度（不含结尾换行）。客户端发送前会检查；
   服务器也应检查收到的消息和转发给客户端前的消息。
7. **用户名规则一致。**  
   本客户端允许用户名包含空格（私聊时用双引号），拒绝空用户名、控制字符和超过 20 个
   Unicode 字符的用户名。建议服务器用相同规则校验，否则客户端可能出现“能登录但服务器认为不合法”的情况。
8. **退出与断线。**  
   客户端发送 `quit` 后会在约 200ms 内关闭 Socket，不等待服务器的显式回应。
   服务器收到 `quit` 或检测到 `recv() == 0` 时都必须删除用户并清理资源。
9. **MinGW 下的 `inet_pton`。**  
   本客户端的 `Client.h` 中定义了 `_WIN32_WINNT 0x0601`，否则 MinGW 的
   `ws2tcpip.h` 不会声明 `inet_pton`。如果服务器也使用 `inet_pton`，需要采用同样的做法。

## 七、自测

### 自动测试

需要 Python 3，仅用于测试，客户端本身不依赖 Python：

```bat
python Tests\test_client.py
```

测试脚本会启动一个模拟服务器，并自动启动多个客户端，覆盖：

- 三个客户端使用 Alice、Bob、Charlie 登录；
- 重复昵称登录被拒绝；
- 查看在线用户列表；
- Alice 给 Bob 发送中文私聊，Alice 和 Charlie 都收不到；
- Alice 发送中文群聊，三个用户都收到；
- Charlie 正常退出后在线列表更新；
- Bob 异常关闭后服务器清理连接、在线列表更新；
- 含空格昵称 `Alice Smith` 登录，并用 `/msg "Alice Smith" ...` 发送私聊；
- 服务器关闭后客户端报告连接断开。

当前自动化测试结果：**全部通过**。

### 手动测试步骤

1. 启动模拟服务器：`python Tests\mock_server.py 8888`。
2. 启动三个终端，分别运行 `build\ChatRoomClient.exe`。
3. 分别登录 Alice、Bob、Charlie。
4. 在 Alice 窗口输入 `/msg Bob 你好`，确认只有 Bob 收到。
5. 在 Alice 窗口输入 `/all 大家好`，确认三个窗口都收到。
6. 在任一窗口输入 `/list`，确认在线用户正确。
7. 在一个窗口输入 `/quit`，再在另一个窗口输入 `/list`，确认人数减少。
8. 直接关闭一个客户端窗口，再查询在线用户，确认服务器没有崩溃且列表更新。
9. 再启动一个客户端，用 Alice 登录，确认提示用户名已存在。

### C++ 服务端本机联调

在 `ChatRoom_client` 目录构建客户端后，确保 MinGW 的 `g++` 在 PATH 中，运行
`python Tests/test_cpp_server.py`。脚本用临时入口让 C++ 服务端仅监听
`127.0.0.1` 的动态端口，验证中文昵称、私聊与群聊的转发长度边界及正常退出。
持续半包场景由独立的本机 Socket 测试覆盖。跨设备连通性仍需在实际网络中验证。

## 八、已知限制

- 命令行界面，无 GUI。
- 只支持 IPv4 点分十进制地址，不支持域名解析。
- 不保存聊天记录，不支持文件、图片、密码登录。
- 登录失败后程序退出，重新启动客户端才能再次登录。
- 服务器断开时如果主线程正阻塞在输入读取，需按一次回车才会退出。
- 私聊和群聊在界面上统一显示为 `[聊天]`，因为当前协议没有区分字段。
