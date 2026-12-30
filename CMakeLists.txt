cmake_minimum_required(VERSION 3.21)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)

project(RusDash VERSION 1.0.0)

file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS src/*.cpp)

add_library(${PROJECT_NAME} SHARED ${SOURCES})

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

if (WIN32)
    target_link_libraries(${PROJECT_NAME} dwmapi)
endif()

if (NOT DEFINED ENV{GEODE_SDK})
    message(FATAL_ERROR "Unable to find Geode SDK! Please define GEODE_SDK environment variable to point to Geode")
else()
    message(STATUS "Found Geode: $ENV{GEODE_SDK}")
endif()

add_subdirectory($ENV{GEODE_SDK} ${CMAKE_CURRENT_BINARY_DIR}/geode)

setup_geode_mod(${PROJECT_NAME})

if(NOT ANDROID AND NOT IOS)
    CPMAddPackage(
        NAME discord-presence
        GIT_REPOSITORY https://git.eclipse.menu/EclipseMenu/discord-presence.git
        GIT_TAG main
    )

    target_compile_definitions(discord-rpc PRIVATE
        _ITERATOR_DEBUG_LEVEL=0
    )

    target_link_libraries(${PROJECT_NAME} discord-rpc)
    target_include_directories(${PROJECT_NAME} PRIVATE "${discord-presence_SOURCE_DIR}/include")
endif()

if(CMAKE_BUILD_TYPE STREQUAL "RelWithDebInfo")
    target_compile_definitions(${PROJECT_NAME} PRIVATE BDEBUG)
elseif(CMAKE_BUILD_TYPE STREQUAL "Release")
    target_compile_definitions(${PROJECT_NAME} PRIVATE BRELEASE)
endif()

if(WIN32)
    target_link_libraries(${PROJECT_NAME} dwmapi)

    set(WV2_INC_DIR "")
    set(WV2_LIB_DIR "")

    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/webview2/include/WebView2.h")
        set(WV2_INC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/webview2/include")
    elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/webview2/build/native/include/WebView2.h")
        set(WV2_INC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/webview2/build/native/include")
    endif()

    if(CMAKE_SIZEOF_VOID_P EQUAL 8)
        set(WV2_ARCH "x64")
    else()
        set(WV2_ARCH "x86")
    endif()

    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/webview2/${WV2_ARCH}/WebView2LoaderStatic.lib")
        set(WV2_LIB_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/webview2/${WV2_ARCH}")
    elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/webview2/build/native/${WV2_ARCH}/WebView2LoaderStatic.lib")
        set(WV2_LIB_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/webview2/build/native/${WV2_ARCH}")
    endif()

    if(WV2_INC_DIR AND WV2_LIB_DIR)
        message(STATUS "RusDash: WebView2 found (${WV2_INC_DIR})")
        target_include_directories(${PROJECT_NAME} PRIVATE "${WV2_INC_DIR}")
        target_link_libraries(${PROJECT_NAME}
            "${WV2_LIB_DIR}/WebView2LoaderStatic.lib"
            version
            shlwapi
        )
        target_compile_definitions(${PROJECT_NAME} PRIVATE RD_HAS_WEBVIEW2=1)
    else()
        message(WARNING "RusDash: WebView2 SDK not found in third_party/webview2; building ToolsLayer without embedded WebView2")
    endif()
endif()

set(IXWEBSOCKET_INSTALL OFF CACHE BOOL "" FORCE)
set(USE_ZLIB OFF CACHE BOOL "" FORCE)
set(USE_TLS OFF CACHE BOOL "" FORCE)
set(USE_OPEN_SSL OFF CACHE BOOL "" FORCE)
set(USE_MBED_TLS OFF CACHE BOOL "" FORCE)

CPMAddPackage(
    NAME ixwebsocket
    GITHUB_REPOSITORY machinezone/IXWebSocket
    GIT_TAG v11.4.5
)

if(TARGET ixwebsocket)
    target_link_libraries(${PROJECT_NAME} ixwebsocket)
endif()

if(WIN32)
    target_link_libraries(${PROJECT_NAME} ws2_32)
endif()