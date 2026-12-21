cmake_minimum_required(VERSION 3.16)
project(ChatRoom LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_executable(ChatRoomClient
    Client/main.cpp
    Client/Client.cpp
    Client/ChatManager.cpp
)

add_executable(ChatRoomServer
    Server/main.cpp
    Server/ClientHandler.cpp
    Server/ClientManager.cpp
)

add_executable(TextClient EXCLUDE_FROM_ALL Examples/text_client.cpp)
add_executable(LoginClient EXCLUDE_FROM_ALL Examples/login_client.cpp)

foreach(target ChatRoomClient ChatRoomServer TextClient LoginClient)
    target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/third_party")
    target_compile_options(${target} PRIVATE
        -Wall -Wextra -finput-charset=UTF-8 -fexec-charset=UTF-8
    )
    if(WIN32)
        target_link_libraries(${target} PRIVATE ws2_32)
    endif()
endforeach()

find_package(Threads REQUIRED)
target_link_libraries(ChatRoomServer PRIVATE Threads::Threads)
