cmake_minimum_required(VERSION 3.27)

set(RABBITSTUDIO_VERSION "3.0.0" CACHE STRING "Silly Rabbit Music Player version")
project(SillyRabbitStudio VERSION ${RABBITSTUDIO_VERSION} LANGUAGES CXX)

option(RABBITSTUDIO_BUILD_TESTS "Build unit and integration tests" ON)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTORCC ON)

include(cmake/RabbitWarnings.cmake)
# Find FFmpeg before Qt: Qt Multimedia puts its own FindFFmpeg.cmake on the module
# path, which on Windows shadows vcpkg's FindFFMPEG and yields bare library names.
find_package(FFMPEG QUIET)
find_package(Qt6 CONFIG REQUIRED COMPONENTS Widgets Network Multimedia MultimediaWidgets)

function(rabbitstudio_deploy_qt_platform_plugins target)
    if(NOT WIN32)
        return()
    endif()
    set(plugin_root "$<TARGET_FILE_DIR:Qt6::Core>/../Qt6/plugins/platforms")
    set(imageformat_root "$<TARGET_FILE_DIR:Qt6::Core>/../Qt6/plugins/imageformats")
    set(multimedia_root "$<TARGET_FILE_DIR:Qt6::Core>/../Qt6/plugins/multimedia")
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${target}>/platforms"
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${target}>/imageformats"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "$<IF:$<CONFIG:Debug>,${plugin_root}/qwindowsd.dll,${plugin_root}/qwindows.dll>"
            "$<TARGET_FILE_DIR:${target}>/platforms/$<IF:$<CONFIG:Debug>,qwindowsd.dll,qwindows.dll>"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "$<IF:$<CONFIG:Debug>,${plugin_root}/qoffscreend.dll,${plugin_root}/qoffscreen.dll>"
            "$<TARGET_FILE_DIR:${target}>/platforms/$<IF:$<CONFIG:Debug>,qoffscreend.dll,qoffscreen.dll>"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${imageformat_root}/qico.dll"
            "$<TARGET_FILE_DIR:${target}>/imageformats/qico.dll"
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${multimedia_root}"
            "$<TARGET_FILE_DIR:${target}>/multimedia"
        VERBATIM
    )
endfunction()

add_library(rabbitstudio_core STATIC
    src/core/src/ids.cpp
    src/core/src/hotkeys.cpp
)
target_include_directories(rabbitstudio_core PUBLIC src/core/include)
target_link_libraries(rabbitstudio_core PUBLIC Qt6::Core)
rabbitstudio_enable_warnings(rabbitstudio_core)

add_library(rabbitstudio_diagnostics STATIC
    src/diagnostics/src/resource_monitor.cpp
    src/diagnostics/src/benchmark.cpp
)
target_include_directories(rabbitstudio_diagnostics PUBLIC src/diagnostics/include)
target_link_libraries(rabbitstudio_diagnostics PUBLIC rabbitstudio_core)
if(WIN32)
    target_link_libraries(rabbitstudio_diagnostics PRIVATE Psapi)
endif()
rabbitstudio_enable_warnings(rabbitstudio_diagnostics)

add_executable(rabbitstudio_pipeline_benchmark benchmarks/pipeline_benchmark.cpp)
target_link_libraries(rabbitstudio_pipeline_benchmark PRIVATE rabbitstudio_diagnostics)
rabbitstudio_enable_warnings(rabbitstudio_pipeline_benchmark)

if(WIN32)
    add_executable(rabbitstudio_capture_device_smoke tools/capture_device_smoke.cpp)
    target_link_libraries(rabbitstudio_capture_device_smoke PRIVATE rabbitstudio_capture)
    rabbitstudio_enable_warnings(rabbitstudio_capture_device_smoke)
endif()

add_library(rabbitstudio_project STATIC
    src/project/src/project_store.cpp
    src/project/src/schema_migrations.cpp
)
target_include_directories(rabbitstudio_project PUBLIC src/project/include)
target_link_libraries(rabbitstudio_project PUBLIC rabbitstudio_core Qt6::Core)
rabbitstudio_enable_warnings(rabbitstudio_project)

add_library(rabbitstudio_runtime STATIC
    src/runtime/src/frame_pool.cpp
    src/runtime/src/source_scheduler.cpp
)
target_include_directories(rabbitstudio_runtime PUBLIC src/runtime/include)
target_link_libraries(rabbitstudio_runtime PUBLIC rabbitstudio_core)
rabbitstudio_enable_warnings(rabbitstudio_runtime)

add_library(rabbitstudio_capture STATIC
    src/capture/src/synthetic_source.cpp
    src/capture/windows/windows_graphics_capture.cpp
)
target_include_directories(rabbitstudio_capture PUBLIC src/capture/include)
target_link_libraries(rabbitstudio_capture PUBLIC rabbitstudio_core rabbitstudio_runtime)
if(WIN32)
    target_link_libraries(rabbitstudio_capture PRIVATE d3d11 dxgi windowsapp)
endif()
rabbitstudio_enable_warnings(rabbitstudio_capture)

add_library(rabbitstudio_graphics STATIC
    src/graphics/src/compositor.cpp
    src/graphics/src/mock_gpu_device.cpp
    src/graphics/src/preview_scheduler.cpp
    src/graphics/src/filter_chain.cpp
)
target_include_directories(rabbitstudio_graphics PUBLIC src/graphics/include)
target_link_libraries(rabbitstudio_graphics PUBLIC rabbitstudio_core rabbitstudio_project rabbitstudio_capture)
rabbitstudio_enable_warnings(rabbitstudio_graphics)

add_library(rabbitstudio_audio STATIC
    src/audio/src/audio_graph.cpp
    src/audio/src/device_discovery.cpp
    src/audio/src/live_audio_mixer.cpp
    src/audio/windows/wasapi_audio_graph.cpp
    src/audio/windows/wasapi_capture.cpp
)
target_include_directories(rabbitstudio_audio PUBLIC src/audio/include)
target_link_libraries(rabbitstudio_audio PUBLIC rabbitstudio_core)
if(WIN32)
    target_link_libraries(rabbitstudio_audio PRIVATE Ole32)
endif()
rabbitstudio_enable_warnings(rabbitstudio_audio)

add_library(rabbitstudio_output STATIC
    src/output/src/output_engine.cpp
    src/output/src/mkv_muxer.cpp
    src/output/src/rtmp_output.cpp
    src/output/src/replay_buffer.cpp
    src/output/src/upload_worker.cpp
    src/output/src/live_media_packet.cpp
    src/output/src/ffmpeg_aac_encoder.cpp
    src/output/src/ffmpeg_h264_encoder.cpp
    src/output/windows/windows_display_recording.cpp
    src/output/windows/windows_live_stream_session.cpp
    src/output/windows/media_foundation_encoder.cpp
    src/output/windows/media_foundation_recorder.cpp
)
target_include_directories(rabbitstudio_output PUBLIC src/output/include)
target_link_libraries(rabbitstudio_output PUBLIC rabbitstudio_core rabbitstudio_capture rabbitstudio_audio)
if(FFMPEG_FOUND)
    target_include_directories(rabbitstudio_output PRIVATE ${FFMPEG_INCLUDE_DIRS})
    target_link_libraries(rabbitstudio_output PRIVATE ${FFMPEG_LIBRARIES})
    target_compile_definitions(rabbitstudio_output PRIVATE RABBITSTUDIO_HAS_FFMPEG=1)
else()
    message(WARNING "FFmpeg was not found; provider streaming will be unavailable")
endif()
if(WIN32)
    target_link_libraries(rabbitstudio_output PRIVATE mfplat mfreadwrite mfuuid)
endif()
rabbitstudio_enable_warnings(rabbitstudio_output)

add_library(rabbitstudio_music STATIC
    src/music/src/playlist.cpp
    src/music/src/spectrum.cpp
)
target_include_directories(rabbitstudio_music PUBLIC src/music/include)
rabbitstudio_enable_warnings(rabbitstudio_music)

add_library(rabbitstudio_ui STATIC
    src/ui/src/studio_controller.cpp
    src/ui/src/studio_window.cpp
    src/ui/src/scene_panel.cpp
    src/ui/src/source_panel.cpp
    src/ui/src/connections_panel.cpp
    src/ui/src/preview_widget.cpp
    src/ui/src/audio_mixer_panel.cpp
    src/ui/src/status_strip.cpp
    src/ui/src/profile_panel.cpp
    src/ui/src/hotkey_panel.cpp
    src/ui/src/diagnostics_panel.cpp
    src/ui/src/music_panel.cpp
    src/ui/src/web_surface.cpp
    src/ui/src/watch_panel.cpp
    src/ui/src/spectrum_widget.cpp
)
target_include_directories(rabbitstudio_ui PUBLIC src/ui/include)
if(WIN32)
    # Microsoft Edge WebView2 SDK (headers + static loader) from NuGet, for the Websites tab.
    set(RABBITSTUDIO_WEBVIEW2_VERSION "1.0.4370.26")
    set(webview2_dir "${CMAKE_BINARY_DIR}/_deps/webview2-${RABBITSTUDIO_WEBVIEW2_VERSION}")
    if(NOT EXISTS "${webview2_dir}/build/native/include/WebView2.h")
        file(DOWNLOAD
            "https://www.nuget.org/api/v2/package/Microsoft.Web.WebView2/${RABBITSTUDIO_WEBVIEW2_VERSION}"
            "${CMAKE_BINARY_DIR}/_deps/webview2.nupkg"
            EXPECTED_HASH SHA512=eb2faf9a00433ffd5879266242df494528f7c397df7622ffbaefd2c08437852832bea727446ba784ebf01861b958eac3a75e741ba30ff098d11bc02d5b9159e7
            TLS_VERIFY ON)
        file(ARCHIVE_EXTRACT INPUT "${CMAKE_BINARY_DIR}/_deps/webview2.nupkg" DESTINATION "${webview2_dir}")
    endif()
    if(CMAKE_SIZEOF_VOID_P EQUAL 8)
        set(webview2_arch x64)
    else()
        set(webview2_arch x86)
    endif()
    target_sources(rabbitstudio_ui PRIVATE src/ui/src/web_surface_win.cpp)
    target_include_directories(rabbitstudio_ui PRIVATE "${webview2_dir}/build/native/include")
    target_link_libraries(rabbitstudio_ui PRIVATE
        "${webview2_dir}/build/native/${webview2_arch}/WebView2LoaderStatic.lib" version ole32 oleaut32 shlwapi advapi32 user32)
endif()
target_link_libraries(rabbitstudio_ui PUBLIC rabbitstudio_core rabbitstudio_project rabbitstudio_output rabbitstudio_audio rabbitstudio_music Qt6::Widgets Qt6::Network Qt6::Multimedia Qt6::MultimediaWidgets)
target_compile_definitions(rabbitstudio_ui PRIVATE
    "RABBITSTUDIO_APP_VERSION=\"${PROJECT_VERSION}\"")
rabbitstudio_enable_warnings(rabbitstudio_ui)

add_library(rabbitstudio_platforms STATIC
    src/platforms/src/provider_registry.cpp
    src/platforms/src/medal_bridge.cpp
)
target_include_directories(rabbitstudio_platforms PUBLIC src/platforms/include)
target_link_libraries(rabbitstudio_platforms PUBLIC rabbitstudio_core Qt6::Core)
rabbitstudio_enable_warnings(rabbitstudio_platforms)
target_link_libraries(rabbitstudio_ui PRIVATE rabbitstudio_platforms)

add_library(rabbitstudio_control STATIC
    src/control/src/obs_websocket_protocol.cpp
    src/control/src/obs_websocket_server.cpp
)
target_include_directories(rabbitstudio_control PUBLIC src/control/include)
target_link_libraries(rabbitstudio_control PUBLIC rabbitstudio_core)
if(WIN32)
    target_link_libraries(rabbitstudio_control PRIVATE ws2_32)
endif()
rabbitstudio_enable_warnings(rabbitstudio_control)

add_library(rabbitstudio_auth STATIC
    src/auth/src/account_vault.cpp
    src/auth/src/oauth_flow.cpp
)
target_include_directories(rabbitstudio_auth PUBLIC src/auth/include)
target_link_libraries(rabbitstudio_auth PUBLIC rabbitstudio_core rabbitstudio_platforms Qt6::Core)
if(WIN32)
    target_link_libraries(rabbitstudio_auth PRIVATE Advapi32)
endif()
rabbitstudio_enable_warnings(rabbitstudio_auth)

add_library(rabbitstudio_platform_adapters STATIC
    src/capture/linux/pipewire_portal_capture.cpp
    src/capture/linux/x11_capture.cpp
    src/capture/linux/pipewire_audio.cpp
    src/capture/linux/v4l2_camera.cpp
    src/output/linux/vaapi_encoder.cpp
    src/capture/macos/screen_capture_kit.cpp
    src/capture/macos/avfoundation_camera.cpp
    src/capture/macos/core_audio.cpp
    src/output/macos/videotoolbox_encoder.cpp
)
target_include_directories(rabbitstudio_platform_adapters PUBLIC src/capture/include src/output/include)
target_link_libraries(rabbitstudio_platform_adapters PUBLIC rabbitstudio_capture rabbitstudio_output)
rabbitstudio_enable_warnings(rabbitstudio_platform_adapters)

add_library(rabbitstudio_plugins STATIC
    src/plugins/src/plugin_host.cpp
    src/plugins/src/plugin_permissions.cpp
)
target_include_directories(rabbitstudio_plugins PUBLIC src/plugins/include)
target_link_libraries(rabbitstudio_plugins PUBLIC rabbitstudio_core)
rabbitstudio_enable_warnings(rabbitstudio_plugins)

add_library(rabbitstudio_release STATIC
    src/release/src/acceptance.cpp
    src/release/src/provider_verifier.cpp
)
target_include_directories(rabbitstudio_release PUBLIC src/release/include)
target_link_libraries(rabbitstudio_release PUBLIC rabbitstudio_core rabbitstudio_platforms rabbitstudio_output)
rabbitstudio_enable_warnings(rabbitstudio_release)

add_executable(rabbitstudio_provider_verifier tools/verify_provider_registry.cpp)
target_link_libraries(rabbitstudio_provider_verifier PRIVATE rabbitstudio_release)
rabbitstudio_enable_warnings(rabbitstudio_provider_verifier)

add_executable(rabbitstudio_release_acceptance tools/run_release_acceptance.cpp)
target_link_libraries(rabbitstudio_release_acceptance PRIVATE rabbitstudio_release)
rabbitstudio_enable_warnings(rabbitstudio_release_acceptance)

add_executable(rabbitstudio_record_primary_display tools/record_primary_display.cpp)
target_link_libraries(rabbitstudio_record_primary_display PRIVATE rabbitstudio_output rabbitstudio_control)
rabbitstudio_enable_warnings(rabbitstudio_record_primary_display)

add_executable(rabbitstudio_live_stream_smoke tools/live_stream_smoke.cpp)
target_link_libraries(rabbitstudio_live_stream_smoke PRIVATE rabbitstudio_output)
rabbitstudio_enable_warnings(rabbitstudio_live_stream_smoke)

add_executable(rabbitstudio_native_live_stream_smoke tools/native_live_stream_smoke.cpp)
target_link_libraries(rabbitstudio_native_live_stream_smoke PRIVATE rabbitstudio_output)
rabbitstudio_enable_warnings(rabbitstudio_native_live_stream_smoke)

add_executable(rabbitstudio
    apps/studio/main.cpp
    resources/rabbitstudio_ui.qrc
)
if(WIN32)
    target_sources(rabbitstudio PRIVATE resources/windows/rabbitstudio.rc)
    set_target_properties(rabbitstudio PROPERTIES WIN32_EXECUTABLE TRUE)
endif()
target_link_libraries(rabbitstudio PRIVATE rabbitstudio_ui Qt6::Widgets)
rabbitstudio_enable_warnings(rabbitstudio)
rabbitstudio_deploy_qt_platform_plugins(rabbitstudio)

install(TARGETS rabbitstudio RUNTIME DESTINATION .)
install(DIRECTORY "$<TARGET_FILE_DIR:rabbitstudio>/"
    DESTINATION .
    FILES_MATCHING PATTERN "*.dll"
)
install(FILES resources/providers.json DESTINATION resources)
install(FILES resources/icons/rabbit-studio.png resources/icons/rabbit-studio.ico
              resources/icons/rabbit-studio-music.png resources/icons/rabbit-studio-music.ico
        DESTINATION resources/icons)

set(RABBITSTUDIO_PRODUCT_NAME "Silly Rabbit Music Player")
set(CPACK_PACKAGE_NAME "${RABBITSTUDIO_PRODUCT_NAME}")
set(CPACK_PACKAGE_VENDOR "GameForge Collective Studios")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Winamp-style music player with OBS-style recording and streaming")
set(CPACK_PACKAGE_INSTALL_DIRECTORY "${RABBITSTUDIO_PRODUCT_NAME}")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_NSIS_DISPLAY_NAME "${RABBITSTUDIO_PRODUCT_NAME}")
set(CPACK_NSIS_PACKAGE_NAME "${RABBITSTUDIO_PRODUCT_NAME}")
set(CPACK_NSIS_ENABLE_UNINSTALL_BEFORE_INSTALL ON)
set(CPACK_NSIS_MODIFY_PATH OFF)
set(CPACK_NSIS_MUI_ICON "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/rabbit-studio-music.ico")
set(CPACK_NSIS_MUI_UNIICON "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/rabbit-studio-music.ico")
set(CPACK_NSIS_INSTALLED_ICON_NAME "rabbitstudio.exe")
set(CPACK_NSIS_CREATE_ICONS_EXTRA
    "SetShellVarContext current\nCreateShortCut \\\"$DESKTOP\\\\${RABBITSTUDIO_PRODUCT_NAME}.lnk\\\" \\\"$INSTDIR\\\\rabbitstudio.exe\\\"")
set(CPACK_NSIS_DELETE_ICONS_EXTRA
    "SetShellVarContext current\nDelete \\\"$DESKTOP\\\\${RABBITSTUDIO_PRODUCT_NAME}.lnk\\\"")
include(CPack)

if(RABBITSTUDIO_BUILD_TESTS)
    enable_testing()
    find_package(GTest CONFIG REQUIRED)

    add_executable(rabbitstudio_core_tests
        tests/core/result_test.cpp
        tests/core/ids_test.cpp
        tests/core/hotkeys_test.cpp
    )
    target_link_libraries(rabbitstudio_core_tests PRIVATE rabbitstudio_core GTest::gtest_main)
    target_include_directories(rabbitstudio_core_tests PRIVATE src/core/include)
    rabbitstudio_enable_warnings(rabbitstudio_core_tests)
    include(GoogleTest)
    gtest_discover_tests(rabbitstudio_core_tests)

    add_executable(rabbitstudio_diagnostics_tests
        tests/diagnostics/resource_monitor_test.cpp
        tests/diagnostics/benchmark_test.cpp
    )
    target_link_libraries(rabbitstudio_diagnostics_tests PRIVATE rabbitstudio_diagnostics GTest::gtest_main)
    target_include_directories(rabbitstudio_diagnostics_tests PRIVATE src/diagnostics/include)
    rabbitstudio_enable_warnings(rabbitstudio_diagnostics_tests)
    gtest_discover_tests(rabbitstudio_diagnostics_tests)

    add_executable(rabbitstudio_project_tests
        tests/project/model_test.cpp
        tests/project/project_store_test.cpp
        tests/project/migration_test.cpp
    )
    target_link_libraries(rabbitstudio_project_tests PRIVATE rabbitstudio_project GTest::gtest_main)
    target_include_directories(rabbitstudio_project_tests PRIVATE src/project/include)
    rabbitstudio_enable_warnings(rabbitstudio_project_tests)
    gtest_discover_tests(rabbitstudio_project_tests)

    add_executable(rabbitstudio_runtime_tests
        tests/runtime/bounded_queue_test.cpp
        tests/runtime/frame_pool_test.cpp
        tests/runtime/source_scheduler_test.cpp
    )
    target_link_libraries(rabbitstudio_runtime_tests PRIVATE rabbitstudio_runtime GTest::gtest_main)
    target_include_directories(rabbitstudio_runtime_tests PRIVATE src/runtime/include)
    rabbitstudio_enable_warnings(rabbitstudio_runtime_tests)
    gtest_discover_tests(rabbitstudio_runtime_tests)

    add_executable(rabbitstudio_capture_tests
        tests/capture/synthetic_source_test.cpp
        tests/capture/capture_contract_test.cpp
        tests/capture/windows_adapter_contract_test.cpp
    )
    target_link_libraries(rabbitstudio_capture_tests PRIVATE rabbitstudio_capture GTest::gtest_main)
    target_include_directories(rabbitstudio_capture_tests PRIVATE src/capture/include)
    rabbitstudio_enable_warnings(rabbitstudio_capture_tests)
    gtest_discover_tests(rabbitstudio_capture_tests)

    add_executable(rabbitstudio_graphics_tests
        tests/graphics/compositor_test.cpp
        tests/graphics/preview_scheduler_test.cpp
        tests/graphics/filter_chain_test.cpp
    )
    target_link_libraries(rabbitstudio_graphics_tests PRIVATE rabbitstudio_graphics GTest::gtest_main)
    target_include_directories(rabbitstudio_graphics_tests PRIVATE src/graphics/include)
    rabbitstudio_enable_warnings(rabbitstudio_graphics_tests)
    gtest_discover_tests(rabbitstudio_graphics_tests)

    add_executable(rabbitstudio_audio_tests
        tests/audio/audio_graph_test.cpp
        tests/audio/audio_timing_test.cpp
    )
    target_link_libraries(rabbitstudio_audio_tests PRIVATE rabbitstudio_audio GTest::gtest_main)
    target_include_directories(rabbitstudio_audio_tests PRIVATE src/audio/include)
    rabbitstudio_enable_warnings(rabbitstudio_audio_tests)
    gtest_discover_tests(rabbitstudio_audio_tests)

    add_executable(rabbitstudio_music_tests
        tests/music/playlist_test.cpp
        tests/music/spectrum_test.cpp
    )
    target_link_libraries(rabbitstudio_music_tests PRIVATE rabbitstudio_music GTest::gtest_main)
    rabbitstudio_enable_warnings(rabbitstudio_music_tests)
    gtest_discover_tests(rabbitstudio_music_tests)

    add_executable(rabbitstudio_output_tests
        tests/output/encoder_test.cpp
        tests/output/recording_test.cpp
        tests/output/display_recording_session_test.cpp
        tests/output/replay_buffer_test.cpp
    )
    target_link_libraries(rabbitstudio_output_tests PRIVATE rabbitstudio_output GTest::gtest_main)
    target_include_directories(rabbitstudio_output_tests PRIVATE src/output/include)
    rabbitstudio_enable_warnings(rabbitstudio_output_tests)
    gtest_discover_tests(rabbitstudio_output_tests)

    add_executable(rabbitstudio_ui_tests
        tests/ui/studio_controller_test.cpp
        tests/ui/project_ui_smoke.cpp
        tests/ui/profile_panel_test.cpp
        resources/rabbitstudio_ui.qrc
    )
    target_link_libraries(rabbitstudio_ui_tests PRIVATE rabbitstudio_ui GTest::gtest_main Qt6::Widgets)
    target_include_directories(rabbitstudio_ui_tests PRIVATE src/ui/include)
    rabbitstudio_enable_warnings(rabbitstudio_ui_tests)
    rabbitstudio_deploy_qt_platform_plugins(rabbitstudio_ui_tests)
    # Listing the tests must never start Qt's GUI, and the tests run offscreen.
    gtest_discover_tests(rabbitstudio_ui_tests
        DISCOVERY_MODE PRE_TEST
        PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

    add_executable(rabbitstudio_provider_tests
        tests/platforms/provider_registry_test.cpp
        tests/platforms/medal_bridge_test.cpp
        tests/auth/account_vault_test.cpp
        tests/auth/oauth_flow_test.cpp
        tests/output/upload_worker_test.cpp
    )
    target_link_libraries(rabbitstudio_provider_tests PRIVATE rabbitstudio_auth rabbitstudio_output GTest::gtest_main Qt6::Core)
    target_include_directories(rabbitstudio_provider_tests PRIVATE src/platforms/include src/auth/include src/output/include)
    rabbitstudio_enable_warnings(rabbitstudio_provider_tests)
    gtest_discover_tests(rabbitstudio_provider_tests)

    add_executable(rabbitstudio_control_tests
        tests/control/obs_websocket_protocol_test.cpp
    )
    target_link_libraries(rabbitstudio_control_tests PRIVATE rabbitstudio_control GTest::gtest_main)
    target_include_directories(rabbitstudio_control_tests PRIVATE src/control/include)
    rabbitstudio_enable_warnings(rabbitstudio_control_tests)
    gtest_discover_tests(rabbitstudio_control_tests)

    add_executable(rabbitstudio_platform_adapter_tests
        tests/capture/linux_adapter_contract_test.cpp
        tests/output/linux_encoder_contract_test.cpp
        tests/capture/macos_adapter_contract_test.cpp
        tests/output/macos_encoder_contract_test.cpp
    )
    target_link_libraries(rabbitstudio_platform_adapter_tests PRIVATE rabbitstudio_platform_adapters GTest::gtest_main)
    target_include_directories(rabbitstudio_platform_adapter_tests PRIVATE src/capture/include src/output/include)
    rabbitstudio_enable_warnings(rabbitstudio_platform_adapter_tests)
    gtest_discover_tests(rabbitstudio_platform_adapter_tests)

    add_executable(rabbitstudio_plugin_tests
        tests/plugins/plugin_manifest_test.cpp
        tests/plugins/plugin_permission_test.cpp
        tests/plugins/plugin_crash_test.cpp
    )
    target_link_libraries(rabbitstudio_plugin_tests PRIVATE rabbitstudio_plugins GTest::gtest_main)
    target_include_directories(rabbitstudio_plugin_tests PRIVATE src/plugins/include)
    rabbitstudio_enable_warnings(rabbitstudio_plugin_tests)
    gtest_discover_tests(rabbitstudio_plugin_tests)

    add_executable(rabbitstudio_integration_tests
        tests/integration/full_pipeline_test.cpp
        tests/integration/account_output_test.cpp
    )
    target_link_libraries(rabbitstudio_integration_tests PRIVATE rabbitstudio_release GTest::gtest_main)
    target_include_directories(rabbitstudio_integration_tests PRIVATE src/release/include)
    rabbitstudio_enable_warnings(rabbitstudio_integration_tests)
    gtest_discover_tests(rabbitstudio_integration_tests)
endif()
