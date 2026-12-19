"""先构建客户端，再执行 python Tests/test_cpp_server.py。需要 MinGW g++。"""

import json
import socket
import subprocess
import tempfile
import time
import unittest
from pathlib import Path

from test_client import ClientProcess, ROOT

SERVER = ROOT.parent / "Server"


def encode(obj):
    return json.dumps(obj, ensure_ascii=False, separators=(",", ":")).encode("utf-8")


class ChatIntegration(unittest.TestCase):
    def client(self, port):
        client = ClientProcess(port)
        self.addCleanup(client.proc.stdout.close)
        self.addCleanup(client.terminate)
        client.wait_for("请输入昵称")
        return client

    def start_server(self):
        # 仅在临时入口中改用回环地址、系统分配端口，并输出实际端口。
        temp = tempfile.TemporaryDirectory(dir=ROOT / "build")
        self.addCleanup(temp.cleanup)
        entry = Path(temp.name) / "main.cpp"
        exe = entry.with_suffix(".exe")
        source = (SERVER / "main.cpp").read_text(encoding="utf-8")
        self.assertIn("= INADDR_ANY;", source)
        source = source.replace("= INADDR_ANY;", "= htonl(INADDR_LOOPBACK);")
        source = source.replace("htons(SERVER_PORT)", "htons(0)")
        source = source.replace('cout << "正在监听端口：" << SERVER_PORT << endl;', """
    int len = sizeof(serverAddr);
    if (getsockname(serverSocket, (sockaddr*)&serverAddr, &len)) return 1;
    cout << "PORT=" << ntohs(serverAddr.sin_port) << endl;
""")
        entry.write_text(source, encoding="utf-8")
        subprocess.run(["g++", "-std=c++17", "-Wall", "-Wextra", "-pthread",
                        "-I", SERVER, entry, SERVER / "ClientHandler.cpp",
                        SERVER / "ClientManager.cpp", SERVER / "ServerContext.cpp",
                        "-lws2_32", "-o", exe], check=True)
        log = Path(temp.name) / "server.log"
        with log.open("wb") as output:
            server = subprocess.Popen([exe], stdin=subprocess.PIPE, stdout=output,
                                      stderr=subprocess.STDOUT)
        self.addCleanup(server.stdin.close)
        self.addCleanup(server.wait, timeout=5)
        self.addCleanup(server.kill)
        deadline = time.monotonic() + 5
        while time.monotonic() < deadline and server.poll() is None:
            for line in log.read_bytes().splitlines():
                if line.startswith(b"PORT="):
                    return server, int(line[5:])
            time.sleep(0.03)
        self.fail(log.read_text(encoding="utf-8", errors="replace"))

    def test_cpp_chat(self):
        server, port = self.start_server()
        name = "学" * 20
        sender = self.client(port)
        sender.send_line(name + "生")
        sender.wait_for("用户名最多 20 个字符")
        sender.send_line(name)
        sender.wait_for("登录成功")
        # 绕过客户端本地提示，独立验证服务端也会拒绝 21 个码点。
        with socket.create_connection(("127.0.0.1", port), timeout=3) as sock:
            sock.sendall(encode({"type": "login", "name": name + "生"}) + b"\n")
            with sock.makefile("rb") as reader:
                self.assertFalse(json.loads(reader.readline())["success"])

        bob = self.client(port)
        bob.send_line("Bob")
        bob.wait_for("登录成功")
        overhead = len(encode({"type": "message", "from": name, "content": ""}))
        for index, command in enumerate(("/all", "/msg Bob"), 1):
            body = str(index) * (4096 - overhead)
            sender.send_line(f"{command} {body}")
            bob.wait_for(f"[聊天] {name}：{body}")
            sender.send_line(f"{command} {body}X")
            sender.send_line(f"{command} 继续聊天{index}")
            bob.wait_for(f"[聊天] {name}：继续聊天{index}")
            sender.send_line(f"/all 确认{index}")
            sender.wait_for(f"[聊天] {name}：确认{index}")
            self.assertNotIn(body + "X", bob.text)
            self.assertEqual(sender.text.count("转发消息过长"), index)
        sender.send_line("/list")
        sender.wait_for("[在线用户] (2)")
        bob.send_line(f"/msg {name} 收到")
        sender.wait_for("[聊天] Bob：收到")
        for client in (bob, sender):
            client.send_line("/quit")
            self.assertEqual(client.wait_exit(), 0)
        server.stdin.write(b"\n")
        server.stdin.flush()
        self.assertEqual(server.wait(timeout=5), 0)

    def test_quit_during_partial_frame(self):
        # 正常服务端不会持续发送半包，用本地 Socket 精确控制分片时间。
        with socket.socket() as listener:
            listener.bind(("127.0.0.1", 0))
            listener.listen()
            listener.settimeout(3)
            client = self.client(listener.getsockname()[1])
            with listener.accept()[0] as peer:
                peer.settimeout(3)
                with peer.makefile("rb") as reader:
                    client.send_line("Alice")
                    self.assertEqual(json.loads(reader.readline())["type"], "login")
                    peer.sendall(b'{"type":"login_result","success":true}\n{')
                    client.wait_for("登录成功")
                    client.send_line("/quit")
                    self.assertEqual(json.loads(reader.readline())["type"], "quit")
                    deadline = time.monotonic() + 1
                    while client.proc.poll() is None and time.monotonic() < deadline:
                        try:
                            peer.sendall(b" ")
                        except ConnectionError:
                            break
                        time.sleep(0.04)
                    self.assertEqual(client.wait_exit(timeout=0.1), 0)


if __name__ == "__main__":
    unittest.main(verbosity=2)
