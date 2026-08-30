cmake_minimum_required(VERSION 3.27)

project(SillyRabbitStudio VERSION 0.1.0 LANGUAGES CXX)

option(RABBITSTUDIO_BUILD_TESTS "Build unit and integration tests" ON)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(cmake/RabbitWarnings.cmake)
find_package(Qt6 CONFIG REQUIRED COMPONENTS Widgets)

function(rabbitstudio_deploy_qt_platform_plugins target)
    set(plugin_root "$<TARGET_FILE_DIR:Qt6::Core>/../Qt6/plugins/platforms")
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${target}>/platforms"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "$<IF:$<CONFIG:Debug>,${plugin_root}/qwindowsd.dll,${plugin_root}/qwindows.dll>"
            "$<TARGET_FILE_DIR:${target}>/platforms/$<IF:$<CONFIG:Debug>,qwindowsd.dll,qwindows.dll>"
        VERBATIM
    )
endfunction()

add_library(rabbitstudio_core STATIC
    src/core/src/ids.cpp
)
target_include_directories(rabbitstudio_core PUBLIC src/core/include)
target_link_libraries(rabbitstudio_core PUBLIC Qt6::Core)
rabbitstudio_enable_warnings(rabbitstudio_core)

add_executable(rabbitstudio apps/studio/main.cpp)
target_link_libraries(rabbitstudio PRIVATE rabbitstudio_core Qt6::Widgets)
rabbitstudio_enable_warnings(rabbitstudio)
rabbitstudio_deploy_qt_platform_plugins(rabbitstudio)

if(RABBITSTUDIO_BUILD_TESTS)
    enable_testing()
    find_package(GTest CONFIG REQUIRED)

    add_executable(rabbitstudio_core_tests
        tests/core/result_test.cpp
        tests/core/ids_test.cpp
    )
    target_link_libraries(rabbitstudio_core_tests PRIVATE rabbitstudio_core GTest::gtest_main)
    target_include_directories(rabbitstudio_core_tests PRIVATE src/core/include)
    rabbitstudio_enable_warnings(rabbitstudio_core_tests)
    include(GoogleTest)
    gtest_discover_tests(rabbitstudio_core_tests)
endif()
