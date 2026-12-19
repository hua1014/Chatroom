#pragma once

#include "ChatLimits.hpp"
#include <string>

namespace Protocol
{
    // 校验用户名：UTF-8 合法、1~20 个字符、不含控制字符。
    // 这里按 Unicode 字符计数，而不是按字节计数。空格是允许的。
    inline bool validateUsername(const std::string& name, std::string& reason)
    {
        if (name.empty())
        {
            reason = "用户名不能为空。";
            return false;
        }

        std::size_t characterCount = 0;
        for (std::size_t i = 0; i < name.size();)
        {
            const unsigned char lead = static_cast<unsigned char>(name[i]);
            std::size_t length = 0;
            unsigned int codePoint = 0;

            if (lead < 0x80)
            {
                length = 1;
                codePoint = lead;
            }
            else if ((lead & 0xE0) == 0xC0)
            {
                length = 2;
                codePoint = lead & 0x1F;
            }
            else if ((lead & 0xF0) == 0xE0)
            {
                length = 3;
                codePoint = lead & 0x0F;
            }
            else if ((lead & 0xF8) == 0xF0)
            {
                length = 4;
                codePoint = lead & 0x07;
            }
            else
            {
                reason = "用户名不是有效的 UTF-8 文本。";
                return false;
            }

            if (i + length > name.size())
            {
                reason = "用户名不是有效的 UTF-8 文本。";
                return false;
            }

            for (std::size_t j = 1; j < length; ++j)
            {
                const unsigned char continuation =
                    static_cast<unsigned char>(name[i + j]);
                if ((continuation & 0xC0) != 0x80)
                {
                    reason = "用户名不是有效的 UTF-8 文本。";
                    return false;
                }
                codePoint = (codePoint << 6) | (continuation & 0x3F);
            }

            const bool overlong =
                (length == 2 && codePoint < 0x80) ||
                (length == 3 && codePoint < 0x800) ||
                (length == 4 && codePoint < 0x10000);
            const bool invalidCodePoint =
                codePoint > 0x10FFFF ||
                (codePoint >= 0xD800 && codePoint <= 0xDFFF);
            if (overlong || invalidCodePoint)
            {
                reason = "用户名不是有效的 UTF-8 文本。";
                return false;
            }

            if (codePoint < 0x20 || codePoint == 0x7F)
            {
                reason = "用户名不能包含控制字符。";
                return false;
            }

            ++characterCount;
            i += length;
        }

        if (characterCount > static_cast<std::size_t>(Protocol::MAX_USERNAME_LENGTH))
        {
            reason = "用户名最多 " + std::to_string(Protocol::MAX_USERNAME_LENGTH) + " 个字符。";
            return false;
        }

        return true;
    }
}
