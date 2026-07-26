cmake_minimum_required(VERSION 3.20)

project(edge_monitor VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_compile_definitions(
    _POSIX_C_SOURCE=200809L
)

option(EDGE_MONITOR_BUILD_APP "Build the FreeRTOS POSIX application" ON)
option(EDGE_MONITOR_BUILD_TESTS "Build host-side unit tests" ON)

add_library(edge_monitor_core
    src/app_config.c
    src/event_logger.c
    src/heartbeat_monitor.c
    src/health_monitor.c
    src/load_manager.c
    src/metrics_report.c
    src/queue_metrics.c
    src/runtime_metrics.c
    src/sensor_simulator.c
    src/system_state.c
)

target_include_directories(edge_monitor_core
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/config"
)

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(edge_monitor_core PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -Wconversion
        -Wshadow
    )
endif()

if(EDGE_MONITOR_BUILD_APP)
    if(NOT UNIX)
        message(FATAL_ERROR
            "The application uses the FreeRTOS GCC/POSIX port. "
            "Configure it inside WSL/Linux, or set EDGE_MONITOR_BUILD_APP=OFF "
            "to build only the host-side tests.")
    endif()

    include(FetchContent)

    add_library(freertos_config INTERFACE)
    target_include_directories(freertos_config SYSTEM INTERFACE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_compile_definitions(freertos_config INTERFACE
        projCOVERAGE_TEST=0
    )

    set(FREERTOS_HEAP "4" CACHE STRING "" FORCE)
    set(FREERTOS_PORT "GCC_POSIX" CACHE STRING "" FORCE)

    FetchContent_Declare(
        freertos_kernel
        GIT_REPOSITORY https://github.com/FreeRTOS/FreeRTOS-Kernel.git
        GIT_TAG V11.3.0
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(freertos_kernel)

    add_executable(edge_monitor
        src/app_runtime.c
        src/event_queue.c
        src/logging_task.c
        src/main.c
        src/metrics_task.c
        src/monitoring_runtime.c
        src/processing_task.c
        src/sensor_task.c
        src/watchdog_task.c
    )

    target_link_libraries(edge_monitor PRIVATE
        edge_monitor_core
        freertos_kernel
    )

    if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(edge_monitor PRIVATE
            -Wall
            -Wextra
            -Wpedantic
            -Wconversion
            -Wshadow
        )
    endif()
endif()

include(CTest)
if(BUILD_TESTING AND EDGE_MONITOR_BUILD_TESTS)
    add_subdirectory(tests)
endif()
