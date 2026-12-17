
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
    src/router.cpp
    src/api_request.cpp
    src/api_response.cpp
    src/api_handler.cpp
    src/item_store.cpp
    src/worker_pool.cpp
)

target_include_directories(server PRIVATE include)
target_link_libraries(server PRIVATE Threads::Threads)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(server PRIVATE -Wall -Wextra -Wpedantic)
endif()

enable_testing()

# Тесты Config
add_executable(test_config
    tests/test_config.cpp
    src/config.cpp
)

target_include_directories(test_config PRIVATE include)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(test_config PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_test(NAME test_config COMMAND test_config)

# Тесты HTTP-парсера
add_executable(test_http_parser
    tests/test_http_parser.cpp
    src/http_parser.cpp
)

target_include_directories(test_http_parser PRIVATE include)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(test_http_parser PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_test(NAME test_http_parser COMMAND test_http_parser)

# Тесты HTTP Response
add_executable(test_http_response
    tests/test_http_response.cpp
    src/http_response.cpp
)

target_include_directories(test_http_response PRIVATE include)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(test_http_response PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_test(NAME test_http_response COMMAND test_http_response)

# Тесты Network
add_executable(test_network
    tests/test_network.cpp
    src/network.cpp
)

target_include_directories(test_network PRIVATE include)
target_link_libraries(test_network PRIVATE Threads::Threads)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(test_network PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_test(NAME NetworkTests COMMAND test_network)

# Тесты Router
add_executable(test_router
    tests/test_router.cpp
    src/router.cpp
    src/http_parser.cpp
)

target_include_directories(test_router PRIVATE include)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(test_router PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_test(NAME test_router COMMAND test_router)

# Тесты API Request
add_executable(test_api_request
    tests/test_api_request.cpp
    src/api_request.cpp
)

target_include_directories(test_api_request PRIVATE include)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(test_api_request PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_test(NAME test_api_request COMMAND test_api_request)

# Тесты API Response
add_executable(test_api_response
    tests/test_api_response.cpp
    src/api_response.cpp
)

target_include_directories(test_api_response PRIVATE include)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(test_api_response PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_test(NAME test_api_response COMMAND test_api_response)

# Тесты ItemStore
add_executable(test_item_store
    tests/test_item_store.cpp
    src/item_store.cpp
)

target_include_directories(test_item_store PRIVATE include)
target_link_libraries(test_item_store PRIVATE Threads::Threads)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(test_item_store PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_test(NAME ItemStoreTests COMMAND test_item_store)

# Тесты WorkerPool
add_executable(test_worker_pool
    tests/test_worker_pool.cpp
    src/worker_pool.cpp
)

target_include_directories(test_worker_pool PRIVATE include)
target_link_libraries(test_worker_pool PRIVATE Threads::Threads)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(test_worker_pool PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_test(NAME WorkerPoolTests COMMAND test_worker_pool)


# Тесты Lock-free MPMC Queue
add_executable(test_mpmc_queue
    tests/test_mpmc_queue.cpp
)

target_include_directories(test_mpmc_queue PRIVATE include)
target_link_libraries(test_mpmc_queue PRIVATE Threads::Threads)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(test_mpmc_queue PRIVATE
        -Wall -Wextra -Wpedantic
    )
endif()

add_test(NAME test_mpmc_queue COMMAND test_mpmc_queue)

set_tests_properties(test_mpmc_queue PROPERTIES TIMEOUT 180)

set_tests_properties(WorkerPoolTests PROPERTIES TIMEOUT 60)