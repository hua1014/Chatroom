#!/usr/bin/env python3
"""
客户端端到端自测脚本。

启动 ChatServer 模拟服务器和多个 ChatRoomClient.exe，验证：
  - 三个客户端登录
  - 重复昵称被拒绝
  - 在线用户列表
  - 私聊只转发给目标用户
  - 群聊转发给所有已登录用户（包括发送者）
  - 中文 UTF-8 消息
  - 正常退出后在线列表更新
  - 客户端异常关闭后服务器清理
  - 服务器断开时客户端能报告断线

运行前先编译 build/ChatRoomClient.exe，然后执行：
    python Tests/test_client.py
"""

from __future__ import annotations

import os
import subprocess
import sys
import threading
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "Tests"))

from mock_server import ChatServer  # noqa: E402

CLIENT_EXE = ROOT / "build" / "ChatRoomClient.exe"


class ClientProcess:
    def __init__(self, port: int) -> None:
        self.proc = subprocess.Popen(
            [str(CLIENT_EXE), "127.0.0.1", str(port)],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            bufsize=0,
        )
        self._lock = threading.Lock()
        self._raw = bytearray()
        self._reader_thread = threading.Thread(target=self._read_loop, daemon=True)
        self._reader_thread.start()

    def _read_loop(self) -> None:
        assert self.proc.stdout is not None
        while True:
            try:
                chunk = os.read(self.proc.stdout.fileno(), 4096)
            except OSError:
                break
            if not chunk:
                break
            with self._lock:
                self._raw.extend(chunk)

    @property
    def text(self) -> str:
        with self._lock:
            return bytes(self._raw).decode("utf-8", errors="replace")

    def send_line(self, line: str) -> None:
        assert self.proc.stdin is not None
        self.proc.stdin.write((line + "\n").encode("utf-8"))
        self.proc.stdin.flush()

    def wait_for(self, expected: str, timeout: float = 5.0) -> None:
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            if expected in self.text:
                return
            time.sleep(0.03)
        raise AssertionError(
            f"未在 {timeout:.1f}s 内看到 {expected!r}。\n"
            f"--- 当前客户端输出 ---\n{self.text}\n----------------------"
        )

    def ensure_absent(self, unexpected: str, wait: float = 0.4) -> None:
        time.sleep(wait)
        if unexpected in self.text:
            raise AssertionError(
                f"不应看到 {unexpected!r}。\n--- 当前客户端输出 ---\n{self.text}\n----------------------"
            )

    def close_stdin(self) -> None:
        if self.proc.stdin is not None:
            try:
                self.proc.stdin.close()
            except OSError:
                pass

    def wait_exit(self, timeout: float = 5.0) -> int:
        return self.proc.wait(timeout=timeout)

    def kill(self) -> None:
        if self.proc.poll() is None:
            self.proc.kill()
            self.proc.wait(timeout=5)

    def terminate(self) -> None:
        if self.proc.poll() is None:
            self.proc.terminate()
            try:
                self.proc.wait(timeout=3)
            except subprocess.TimeoutExpired:
                self.proc.kill()
                self.proc.wait(timeout=3)
        self.close_stdin()


def step(message: str) -> None:
    print(f"[测试] {message}", flush=True)


def logged_in_client(port: int, name: str) -> ClientProcess:
    client = ClientProcess(port)
    client.wait_for("请输入昵称")
    client.send_line(name)
    client.wait_for("登录成功")
    return client


def wait_for_user_list(client: ClientProcess, expected: str, timeout: float = 6.0) -> None:
    """多次发送 /list，直到服务器的在线列表更新到预期内容。"""
    deadline = time.monotonic() + timeout
    last_error: AssertionError | None = None
    while time.monotonic() < deadline:
        client.send_line("/list")
        try:
            client.wait_for(expected, timeout=0.8)
            return
        except AssertionError as error:
            last_error = error
    if last_error is not None:
        raise last_error
    raise AssertionError(f"未在 {timeout:.1f}s 内获取到在线列表：{expected!r}")


def main() -> int:
    if not CLIENT_EXE.exists():
        print(f"找不到客户端程序：{CLIENT_EXE}")
        print("请先在项目根目录编译客户端。")
        return 2

    server = ChatServer(port=0, verbose=False)
    port = server.start()
    clients: list[ClientProcess] = []
    try:
        step("启动三个客户端并登录 Alice、Bob、Charlie")
        alice = logged_in_client(port, "Alice")
        bob = logged_in_client(port, "Bob")
        charlie = logged_in_client(port, "Charlie")
        clients.extend([alice, bob, charlie])

        step("重复昵称登录应被拒绝")
        duplicate = ClientProcess(port)
        clients.append(duplicate)
        duplicate.wait_for("请输入昵称")
        duplicate.send_line("Alice")
        duplicate.wait_for("登录失败：用户名已存在")
        if duplicate.wait_exit() != 1:
            raise AssertionError("重复昵称登录的客户端应以非 0 退出码结束。")

        step("查询在线用户（应有 3 人）")
        wait_for_user_list(alice, "[在线用户] (3)：Alice, Bob, Charlie")

        step("Alice 向 Bob 发送中文私聊")
        private_text = "你好，Bob！"
        alice.send_line(f"/msg Bob {private_text}")
        bob.wait_for(f"[聊天] Alice：{private_text}")
        alice.ensure_absent(f"[聊天] Alice：{private_text}")
        charlie.ensure_absent(f"[聊天] Alice：{private_text}")

        step("Alice 发送中文群聊")
        broadcast_text = "大家好，我是 Alice！"
        alice.send_line(f"/all {broadcast_text}")
        expected_broadcast = f"[聊天] Alice：{broadcast_text}"
        alice.wait_for(expected_broadcast)
        bob.wait_for(expected_broadcast)
        charlie.wait_for(expected_broadcast)

        step("Charlie 正常退出后，在线列表应变为 2 人")
        charlie.send_line("/quit")
        if charlie.wait_exit() != 0:
            raise AssertionError("Charlie 正常退出应以退出码 0 结束。")
        time.sleep(0.3)
        wait_for_user_list(alice, "[在线用户] (2)：Alice, Bob")

        step("Bob 异常关闭后，服务器应清理连接，在线列表变为 1 人")
        bob.kill()
        time.sleep(0.3)
        wait_for_user_list(alice, "[在线用户] (1)：Alice")

        step("带空格的昵称可以登录，并可用双引号发送私聊")
        spaced = logged_in_client(port, "Alice Smith")
        clients.append(spaced)
        wait_for_user_list(alice, "[在线用户] (2)：Alice, Alice Smith")
        spaced_message = "带空格的昵称也能收到私聊"
        alice.send_line(f'/msg "Alice Smith" {spaced_message}')
        spaced.wait_for(f"[聊天] Alice：{spaced_message}")
        spaced.send_line("/quit")
        if spaced.wait_exit() != 0:
            raise AssertionError("Alice Smith 正常退出应以退出码 0 结束。")
        time.sleep(0.3)
        wait_for_user_list(alice, "[在线用户] (1)：Alice")

        step("服务器关闭后，客户端应报告连接断开")
        server.stop()
        alice.wait_for("与服务器的连接已断开")
        alice.close_stdin()
        if alice.wait_exit() != 0:
            raise AssertionError("连接被服务器关闭后，客户端应正常结束（退出码 0）。")

        print("\n全部客户端测试通过。", flush=True)
        return 0
    finally:
        for client in clients:
            client.terminate()
        server.stop()


if __name__ == "__main__":
    raise SystemExit(main())
