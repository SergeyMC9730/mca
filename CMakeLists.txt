
#          Sergei Baigerov 2025.
# Distributed under the Boost Software License, Version 1.0.
#    (See accompanying file LICENSE.txt or copy at
#          https://www.boost.org/LICENSE_1_0.txt)

cmake_minimum_required(VERSION 3.26)
project(mco_chat_archive LANGUAGES C CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS On)
set(FIGHTABLE_COMPILER ${CMAKE_CXX_COMPILER_ID})
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)

set(BUILD_SHARED_LIBS OFF)
set(ENABLE_CJSON_UNINSTALL OFF)
set(ENABLE_CJSON_TEST OFF)
set(ENABLE_TARGET_EXPORT OFF)
add_subdirectory(ext/cJSON)

add_library(fshared STATIC
    src/shared/src/string.c
    src/shared/src/fs_file.c
    src/shared/src/fs_directory.c
    src/shared/src/fs_native.c
    src/shared/src/auchar.c
    src/shared/src/char.c
    src/shared/src/cstr.c
    src/shared/src/int.c
    src/shared/src/pchar.c
    src/shared/src/uchar.c
)
target_include_directories(fshared PRIVATE
    src/shared/inc
)

if (FIGHTABLE_COMPILER STREQUAL "Clang" AND WIN32)
    set(ENABLE_CUSTOM_COMPILER_FLAGS OFF)
endif()

if(UNIX)
    message(STATUS "Compiling for Unix-like operating systems")

    set(FIGHTABLE_TARGET Unix)

    add_executable(mca-translator
        src/translator/src/atoi.c
        src/translator/src/filter.c
        src/translator/src/main.c
        src/translator/src/parse.c
        src/translator/src/timestamp.c
        src/translator/src/irssi_specific.c
        src/translator/src/period_gen.c
        src/translator/src/znc_specific.c
        src/translator/src/znc-b_specific.c
    )
    add_compile_definitions(TARGET_UNIX)
    target_include_directories(mca-translator PRIVATE
        src/translator/inc
        src/shared/inc
        ext/cJSON
    )
    target_link_libraries(mca-translator fshared cjson)

    add_executable(mca-search
        src/search/src/main.c
    )
    target_include_directories(mca-search PRIVATE
        src/search/inc
        src/shared/inc
        ext/cJSON
    )
    target_link_libraries(mca-search fshared cjson)

    add_executable(mca-web
        src/web/src/main.c
        src/web/src/api.c
        src/web/src/connection.c
        src/web/src/get_logs.c
        src/web/src/get_record.c
        src/web/src/get_user_logs.c
        src/web/src/send_data.c
        src/web/src/get_web_info.c
        src/web/src/render_chat.c
        src/web/src/post_reader.c
        src/web/src/connection_end.c
        src/web/src/post_embedgen.c
        src/web/src/post_api.c
        src/web/src/uuid.c
        src/web/src/get_search_status.c
        src/web/src/post_global_search.c
        src/web/src/get_embed.c
        src/web/src/message.c
        src/web/src/get_logs_context.c
    )
    target_include_directories(mca-web PRIVATE
        src/web/inc
        src/shared/inc
        ext/cJSON
    )
    target_link_libraries(mca-web fshared cjson microhttpd)
else()
    message(STATUS "Compiling for unknown platform")
    set(FIGHTABLE_TARGET Unknown platform)
    add_compile_definitions(TARGET_UNKNOWN_PLATFORM)

    message(FATAL_ERROR "MCA does not support targets beyond Unix")
endif()

include (TestBigEndian)
TEST_BIG_ENDIAN(IS_BIG_ENDIAN)
if (IS_BIG_ENDIAN)
    message(STATUS "Target CPU is big-endian")
    add_compile_definitions(TARGET_BIG_ENDIAN)
else ()
    message(STATUS "Target CPU is little-endian")
endif ()

set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} ${FIGHTABLE_COPTS}")
set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} ${FIGHTABLE_COPTS}")
# set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS_DEBUG} ${FIGHTABLE_COPTS}")

message(STATUS "")
message(STATUS "")

message(STATUS "        MCA Compile Settings")

message(STATUS "  Platform: ${FIGHTABLE_TARGET}")
message(STATUS "  Compiler: ${FIGHTABLE_COMPILER}")
message(STATUS "  Build type: ${CMAKE_BUILD_TYPE}")

message(STATUS "")
message(STATUS "")
