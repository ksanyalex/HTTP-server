cmake_minimum_required(VERSION 3.16)
project(HTTPServer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)

add_executable(server
    src/main.cpp
    src/config.cpp
    src/server.cpp
    src/http_parser.cpp
    src/http_response.cpp
    src/network.cpp
)

target_include_directories(server PRIVATE include)
target_link_libraries(server PRIVATE Threads::Threads)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(server PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Тесты конфигурации (Участник 2, Неделя 1)
enable_testing()

add_executable(test_config tests/test_config.cpp src/config.cpp)
target_include_directories(test_config PRIVATE include)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(test_config PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_test(NAME test_config COMMAND test_config)

# Тесты HTTP-парсера (Участник 1, Неделя 2)
add_executable(test_http_parser
    tests/test_http_parser.cpp
    src/http_parser.cpp
)

target_include_directories(test_http_parser PRIVATE include)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(test_http_parser PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_test(NAME test_http_parser COMMAND test_http_parser)

# HTTP Response tests (Week 2)
add_executable(test_http_response
    tests/test_http_response.cpp
    src/http_response.cpp
)

target_include_directories(test_http_response PRIVATE include)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(test_http_response PRIVATE
        -Wall -Wextra -Wpedantic
    )
endif()

add_test(NAME test_http_response COMMAND test_http_response)

# Тесты сети (Участник 2, Неделя 2)
add_executable(test_network tests/test_network.cpp src/network.cpp)
target_include_directories(test_network PRIVATE include)
target_link_libraries(test_network PRIVATE Threads::Threads)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(test_network PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME NetworkTests COMMAND test_network)

# WorkerPool tests (Week 4, Participant 2)
add_executable(test_worker_pool tests/test_worker_pool.cpp src/worker_pool.cpp)
target_include_directories(test_worker_pool PRIVATE include)
target_link_libraries(test_worker_pool PRIVATE Threads::Threads)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(test_worker_pool PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME WorkerPoolTests COMMAND test_worker_pool)

# ItemStore tests (Week 3, Participant 2)
add_executable(test_item_store tests/test_item_store.cpp src/item_store.cpp)
target_include_directories(test_item_store PRIVATE include)
target_link_libraries(test_item_store PRIVATE Threads::Threads)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(test_item_store PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME ItemStoreTests COMMAND test_item_store)
