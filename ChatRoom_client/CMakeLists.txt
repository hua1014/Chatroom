cmake_minimum_required(VERSION 3.16)
project(ChatRoomClient LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_executable(ChatRoomClient
    Client/main.cpp
    Client/Client.cpp
    Client/ChatManager.cpp
)

target_include_directories(ChatRoomClient PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party"
)

target_compile_options(ChatRoomClient PRIVATE
    -Wall
    -Wextra
    -finput-charset=UTF-8
    -fexec-charset=UTF-8
)

if(WIN32)
    target_link_libraries(ChatRoomClient PRIVATE ws2_32)
endif()
