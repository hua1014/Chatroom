#pragma once

// 公共消息构造与解析工具。
// 协议格式：每条消息是一个 JSON 对象，消息之间用 '\n' 分隔，编码为 UTF-8。
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "Protocol.h"

namespace Message
{
    using Json = nlohmann::json;

    // 序列化为单行 UTF-8 JSON。ensure_ascii=false 可保证中文以 UTF-8 原样发送。
    inline std::string serialize(const Json& message)
    {
        return message.dump(-1, ' ', false);
    }

    // 解析一行 JSON，并保证顶层必须是对象。解析失败时返回 false，不抛异常。
    inline bool parse(const std::string& text, Json& message) noexcept
    {
        try
        {
            Json parsed = Json::parse(text);
            if (!parsed.is_object())
            {
                return false;
            }
            message = std::move(parsed);
            return true;
        }
        catch (...)
        {
            return false;
        }
    }

    // ---------------- 客户端发送的消息 ----------------

    inline Json makeLogin(const std::string& name)
    {
        return Json{
            {Protocol::Field::TYPE, Protocol::LOGIN},
            {Protocol::Field::NAME, name}
        };
    }

    inline Json makeChat(const std::string& to, const std::string& content)
    {
        return Json{
            {Protocol::Field::TYPE, Protocol::CHAT},
            {Protocol::Field::TO, to},
            {Protocol::Field::CONTENT, content}
        };
    }

    inline Json makeBroadcast(const std::string& content)
    {
        return Json{
            {Protocol::Field::TYPE, Protocol::BROADCAST},
            {Protocol::Field::CONTENT, content}
        };
    }

    inline Json makeList()
    {
        return Json{{Protocol::Field::TYPE, Protocol::LIST}};
    }

    inline Json makeQuit()
    {
        return Json{{Protocol::Field::TYPE, Protocol::QUIT}};
    }

    // ---------------- 服务器返回的消息 ----------------

    inline Json makeLoginResult(bool success, const std::string& content)
    {
        return Json{
            {Protocol::Field::TYPE, Protocol::LOGIN_RESULT},
            {Protocol::Field::SUCCESS, success},
            {Protocol::Field::CONTENT, content}
        };
    }

    inline Json makeMessage(const std::string& from, const std::string& content)
    {
        return Json{
            {Protocol::Field::TYPE, Protocol::MESSAGE},
            {Protocol::Field::FROM, from},
            {Protocol::Field::CONTENT, content}
        };
    }

    inline Json makeListResult(const std::vector<std::string>& users)
    {
        return Json{
            {Protocol::Field::TYPE, Protocol::LIST_RESULT},
            {Protocol::Field::USERS, users}
        };
    }

    inline Json makeError(const std::string& content)
    {
        return Json{
            {Protocol::Field::TYPE, Protocol::ERROR_MESSAGE},
            {Protocol::Field::CONTENT, content}
        };
    }
}
