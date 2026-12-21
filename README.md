# ChatRoom

基于 Winsock2 的 Windows 命令行聊天室。客户端和服务端通过 TCP 收发以换行符分隔的 JSON 消息。

## 构建和运行

在仓库根目录使用 PowerShell，确保 MinGW-w64 的 g++、CMake 3.16+ 和 Ninja 已加入 PATH。

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_COMPILER=g++
cmake --build build
.\build\ChatRoomServer.exe
```

另开终端运行 `.\build\ChatRoomClient.exe 127.0.0.1 8888`。可以启动多个客户端，用不同昵称登录。

在 VS Code 中打开仓库根目录，选择 **ChatRoom: 同时调试 server + client** 可启动联调。仅需静态客户端时可运行 `.\build_client.bat`，它会覆盖同名的客户端可执行文件。

## 目录

| 路径 | 内容 |
| --- | --- |
| [Client/](Client/README.md) | 客户端、命令说明和消息构造函数 |
| Server/ | 服务端入口、连接处理和在线用户管理 |
| Common/ | 两端共用的长度限制和昵称校验 |
| Tests/ | Python 模拟服务器、客户端测试和 C++ 服务端联调测试 |
| Examples/ | 手动发送文本和测试登录的独立程序 |
| [third_party/](third_party/README.md) | 两端共用的 nlohmann/json 单头文件 |
| [docs/](docs/CODE_REVIEW.md) | 历史代码审查报告，路径和行号以审查时的版本为准 |
| build/ | 本地构建产物，Git 忽略此目录 |

## 测试

先构建客户端，再在仓库根目录运行以下命令。第二个脚本会用 g++ 编译临时服务端，并在本机动态端口上测试。

```powershell
python Tests/test_client.py
python Tests/test_cpp_server.py
```

如需编译手动测试示例，运行 `cmake --build build --target TextClient LoginClient`。
