include(FetchContent)

FetchContent_Declare(
    unity
    URL https://github.com/ThrowTheSwitch/Unity/archive/refs/tags/v2.6.1.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(unity)

add_executable(edge_monitor_tests
    test_edge_monitor.c
)

target_link_libraries(edge_monitor_tests PRIVATE
    edge_monitor_core
    unity
)

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(edge_monitor_tests PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -Wconversion
        -Wshadow
    )
endif()

add_test(NAME edge_monitor_unit_tests COMMAND edge_monitor_tests)

