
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
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/ext/cJSON/CMakeLists.txt")
    add_subdirectory(ext/cJSON)
    set(MCA_CJSON_TARGET cjson)
    set(MCA_CJSON_INCLUDE ext/cJSON)
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(SYSTEM_CJSON REQUIRED IMPORTED_TARGET libcjson)
    set(MCA_CJSON_TARGET PkgConfig::SYSTEM_CJSON)
endif()

add_library(fshared STATIC
    src/shared/src/actor_registry.c
    src/shared/src/day_index.c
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

option(MCA_PLAYER_INDEX "Build SQLite archive-wide player index support" ON)
if(MCA_PLAYER_INDEX)
    find_package(SQLite3 3.24 REQUIRED)
    target_sources(fshared PRIVATE src/shared/src/player_index.c)
    target_compile_definitions(fshared PRIVATE MCA_WITH_PLAYER_INDEX)
    if(TARGET SQLite3::SQLite3)
        set(MCA_SQLITE_TARGET SQLite3::SQLite3)
    else()
        set(MCA_SQLITE_TARGET SQLite::SQLite3)
    endif()
    target_link_libraries(fshared PRIVATE ${MCA_SQLITE_TARGET})
    add_executable(mca-index-players src/index-players/main.c)
    target_link_libraries(mca-index-players PRIVATE ${MCA_SQLITE_TARGET})
endif()

if (FIGHTABLE_COMPILER STREQUAL "Clang" AND WIN32)
    set(ENABLE_CUSTOM_COMPILER_FLAGS OFF)
endif()

if(UNIX)
    find_package(Threads REQUIRED)
    message(STATUS "Compiling for Unix-like operating systems")

    set(FIGHTABLE_TARGET Unix)

    add_library(mcaparser STATIC
        src/translator/src/atoi.c
        src/translator/src/filter.c
        src/translator/src/parse.c
        src/translator/src/timestamp.c
        src/translator/src/irssi_specific.c
        src/translator/src/period_gen.c
        src/translator/src/znc_specific.c
        src/translator/src/znc-b_specific.c
    )
    target_include_directories(mcaparser PUBLIC src/translator/inc)

    add_executable(mca-translator
        src/translator/src/main.c
    )
    add_compile_definitions(TARGET_UNIX _FILE_OFFSET_BITS=64)
    add_executable(mca-index-day src/index-day/main.c)
    target_include_directories(mca-index-day PRIVATE src/shared/inc)
    target_link_libraries(mca-index-day fshared)
    target_include_directories(mca-translator PRIVATE
        src/translator/inc
        src/shared/inc
        ${MCA_CJSON_INCLUDE}
    )
    target_link_libraries(mca-translator mcaparser fshared ${MCA_CJSON_TARGET})

    add_executable(mca-search
        src/search/src/main.c
    )
    target_include_directories(mca-search PRIVATE src/shared/inc)
    target_link_libraries(mca-search fshared)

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
        src/web/src/get_updates.c
        src/web/src/live.c
    )
    target_include_directories(mca-web PRIVATE
        src/web/inc
        src/shared/inc
        ${MCA_CJSON_INCLUDE}
    )
    target_link_libraries(mca-web mcaparser fshared ${MCA_CJSON_TARGET} microhttpd Threads::Threads)
else()
    message(STATUS "Compiling for unknown platform")
    set(FIGHTABLE_TARGET Unknown platform)
    add_compile_definitions(TARGET_UNKNOWN_PLATFORM)

    message(FATAL_ERROR "MCA does not support targets beyond Unix")
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(mca-test-day-index tests/day_index.c)
    target_include_directories(mca-test-day-index PRIVATE src/shared/inc)
    target_link_libraries(mca-test-day-index fshared)
    add_test(NAME day-index COMMAND mca-test-day-index)
    find_program(NODEJS_EXECUTABLE NAMES nodejs node)
    if(NODEJS_EXECUTABLE)
        add_test(NAME frontend-live COMMAND ${NODEJS_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/frontend_live.js)
    endif()
    find_package(Python3 3.9 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND AND NOT CMAKE_CROSSCOMPILING)
        if(MCA_PLAYER_INDEX)
            add_test(NAME player-index COMMAND ${Python3_EXECUTABLE} -I
                ${CMAKE_CURRENT_SOURCE_DIR}/tests/player_index.py $<TARGET_FILE_DIR:mca-index-players>)
        endif()
        add_test(NAME translator-rollover COMMAND ${Python3_EXECUTABLE} -I
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/translator_rollover.py $<TARGET_FILE_DIR:mca-translator>)
        add_test(NAME translator-cli COMMAND ${Python3_EXECUTABLE} -I
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/translator_cli.py $<TARGET_FILE_DIR:mca-translator>)
        add_test(NAME archive-http COMMAND ${Python3_EXECUTABLE} -I
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/archive_http.py $<TARGET_FILE_DIR:mca-web>)
        add_test(NAME realtime COMMAND ${Python3_EXECUTABLE} -I
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/realtime.py $<TARGET_FILE_DIR:mca-web>)
    endif()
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
