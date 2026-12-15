#!/usr/bin/env python3
"""
仅供成员 B 自测客户端使用的模拟服务器（mock server）。

它实现了当前协议：
  login / chat / broadcast / list / quit
  login_result / message / list_result / error
但它不是成员 A 的正式 C++ 服务器，不能替代 Server/ 目录下的最终交付物。

单独运行：
    python mock_server.py [端口]
"""

from __future__ import annotations

import json
import socket
import sys
import threading
from typing import Any

MAX_MESSAGE_SIZE = 4096
MAX_USERNAME_LENGTH = 20


class _Connection:
    def __init__(self, sock: socket.socket) -> None:
        self.sock = sock
        self.name: str | None = None
        self.send_lock = threading.Lock()

    def send(self, message: dict[str, Any]) -> None:
        data = json.dumps(message, ensure_ascii=False) + "\n"
        encoded = data.encode("utf-8")
        with self.send_lock:
            self.sock.sendall(encoded)


class ChatServer:
    """A small threaded mock server. Started from tests or the command line."""

    def __init__(self, port: int = 8888, verbose: bool = False) -> None:
        self.port = port
        self.verbose = verbose
        self._listener: socket.socket | None = None
        self._running = threading.Event()
        self._accept_thread: threading.Thread | None = None
        self._handler_threads: list[threading.Thread] = []
        self._lock = threading.Lock()
        self._clients: dict[str, _Connection] = {}

    def log(self, message: str) -> None:
        if self.verbose:
            print(f"[mock] {message}", flush=True)

    def start(self) -> int:
        listener = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        listener.bind(("127.0.0.1", self.port))
        listener.listen(16)
        self._listener = listener
        self.port = listener.getsockname()[1]
        self._running.set()
        self._accept_thread = threading.Thread(
            target=self._accept_loop, name="mock-accept", daemon=True
        )
        self._accept_thread.start()
        self.log(f"listening on 127.0.0.1:{self.port}")
        return self.port

    def stop(self) -> None:
        self._running.clear()
        if self._listener is not None:
            try:
                self._listener.close()
            except OSError:
                pass
            self._listener = None
        with self._lock:
            connections = list(self._clients.values())
            self._clients.clear()
        for connection in connections:
            try:
                connection.sock.shutdown(socket.SHUT_RDWR)
            except OSError:
                pass
            try:
                connection.sock.close()
            except OSError:
                pass
        if self._accept_thread is not None:
            self._accept_thread.join(timeout=2)
        for thread in self._handler_threads:
            thread.join(timeout=1)
        self._handler_threads.clear()

    def _accept_loop(self) -> None:
        while self._running.is_set():
            try:
                client_socket, address = self._listener.accept()  # type: ignore[union-attr]
            except OSError:
                break
            self.log(f"connection from {address[0]}:{address[1]}")
            handler = threading.Thread(
                target=self._handle_client,
                args=(client_socket,),
                name="mock-client",
                daemon=True,
            )
            self._handler_threads.append(handler)
            handler.start()

    def _handle_client(self, client_socket: socket.socket) -> None:
        connection = _Connection(client_socket)
        reader = client_socket.makefile("rb")
        try:
            while self._running.is_set():
                raw = reader.readline(MAX_MESSAGE_SIZE + 3)
                if not raw:
                    break

                if not raw.endswith(b"\n"):
                    self._send_error(connection, "消息必须以换行符结束，且不能超过 4096 字节。")
                    break

                line = raw[:-1]
                if line.endswith(b"\r"):
                    line = line[:-1]

                if len(line) > MAX_MESSAGE_SIZE:
                    self._send_error(connection, "消息超过 4096 字节。")
                    break

                try:
                    message = json.loads(line.decode("utf-8"))
                except (UnicodeDecodeError, json.JSONDecodeError):
                    self._send_error(connection, "消息不是合法的 UTF-8 JSON。")
                    continue

                if not isinstance(message, dict):
                    self._send_error(connection, "消息顶层必须是 JSON 对象。")
                    continue

                if not self._dispatch(connection, message):
                    break
        except OSError:
            pass
        finally:
            try:
                reader.close()
            except OSError:
                pass
            try:
                client_socket.close()
            except OSError:
                pass

            removed_name = connection.name
            if removed_name is not None:
                with self._lock:
                    if self._clients.get(removed_name) is connection:
                        del self._clients[removed_name]
                self.log(f"{removed_name} disconnected")
            else:
                self.log("unauthenticated connection closed")

    def _dispatch(self, connection: _Connection, message: dict[str, Any]) -> bool:
        message_type = message.get("type")
        if not isinstance(message_type, str):
            self._send_error(connection, "消息缺少 type 字段。")
            return True

        if message_type == "login":
            self._handle_login(connection, message)
        elif message_type == "chat":
            self._handle_chat(connection, message)
        elif message_type == "broadcast":
            self._handle_broadcast(connection, message)
        elif message_type == "list":
            self._handle_list(connection)
        elif message_type == "quit":
            return False
        else:
            self._send_error(connection, f"不支持的消息类型：{message_type}")
        return True

    def _handle_login(self, connection: _Connection, message: dict[str, Any]) -> None:
        if connection.name is not None:
            self._send_error(connection, "当前连接已经登录。")
            return

        name = message.get("name")
        if not isinstance(name, str) or not name:
            self._send(connection, {
                "type": "login_result",
                "success": False,
                "content": "用户名不能为空。",
            })
            return
        if len(name) > MAX_USERNAME_LENGTH:
            self._send(connection, {
                "type": "login_result",
                "success": False,
                "content": "用户名不能超过 20 个字符。",
            })
            return

        with self._lock:
            if name in self._clients:
                conflict = True
            else:
                self._clients[name] = connection
                connection.name = name
                conflict = False

        if conflict:
            self._send(connection, {
                "type": "login_result",
                "success": False,
                "content": "用户名已存在。",
            })
            self.log(f"duplicate login rejected: {name}")
            return

        self._send(connection, {
            "type": "login_result",
            "success": True,
            "content": "登录成功",
        })
        self.log(f"{name} logged in")

    def _handle_chat(self, connection: _Connection, message: dict[str, Any]) -> None:
        sender = self._require_login(connection)
        if sender is None:
            return

        target = message.get("to")
        content = message.get("content")
        if not isinstance(target, str) or not isinstance(content, str):
            self._send_error(connection, "私聊消息必须包含字符串类型的 to 和 content。")
            return

        with self._lock:
            target_connection = self._clients.get(target)

        if target_connection is None:
            self._send_error(connection, f"用户 {target} 不在线。")
            return

        self._send(target_connection, {
            "type": "message",
            "from": sender,
            "content": content,
        })

    def _handle_broadcast(self, connection: _Connection, message: dict[str, Any]) -> None:
        sender = self._require_login(connection)
        if sender is None:
            return

        content = message.get("content")
        if not isinstance(content, str):
            self._send_error(connection, "群聊消息必须包含字符串类型的 content。")
            return

        with self._lock:
            recipients = list(self._clients.values())

        for recipient in recipients:
            self._send(recipient, {
                "type": "message",
                "from": sender,
                "content": content,
            })

    def _handle_list(self, connection: _Connection) -> None:
        if self._require_login(connection) is None:
            return

        with self._lock:
            users = sorted(self._clients.keys())

        self._send(connection, {"type": "list_result", "users": users})

    def _require_login(self, connection: _Connection) -> str | None:
        if connection.name is None:
            self._send_error(connection, "请先登录。")
            return None
        return connection.name

    def _send_error(self, connection: _Connection, content: str) -> None:
        self._send(connection, {"type": "error", "content": content})

    @staticmethod
    def _send(connection: _Connection, message: dict[str, Any]) -> None:
        try:
            connection.send(message)
        except OSError:
            pass


def main() -> int:
    port = 8888
    if len(sys.argv) == 2:
        try:
            port = int(sys.argv[1])
        except ValueError:
            pass
    if not 1 <= port <= 65535:
        print("端口必须是 1~65535 之间的整数。")
        return 2

    server = ChatServer(port=port, verbose=True)
    server.start()
    print("模拟服务器已启动。按 Ctrl+C 退出。", flush=True)
    try:
        while True:
            threading.Event().wait(1)
    except KeyboardInterrupt:
        print("\n正在关闭模拟服务器……", flush=True)
    finally:
        server.stop()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
