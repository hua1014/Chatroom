#pragma once

#include <cstddef>

namespace Protocol
{
    constexpr std::size_t MAX_MESSAGE_SIZE = 4096;  // 单行 JSON 的字节数，不含换行符
    constexpr std::size_t MAX_USERNAME_LENGTH = 20; // UTF-8 解码后的 Unicode 码点数
}
