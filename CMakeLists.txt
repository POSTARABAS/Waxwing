cmake_minimum_required(VERSION 3.21)
project(Waxwing VERSION 2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Multimedia Network)

# Optional: bake your own Google OAuth client ("Desktop app" type) into the build so
# "Sign in with Google" works without typing anything into Settings:
#   cmake -DWAXWING_GOOGLE_CLIENT_ID=xxxx.apps.googleusercontent.com -DWAXWING_GOOGLE_CLIENT_SECRET=xxxx ..
set(WAXWING_GOOGLE_CLIENT_ID "" CACHE STRING "Default Google OAuth client ID")
set(WAXWING_GOOGLE_CLIENT_SECRET "" CACHE STRING "Default Google OAuth client secret")

# Optional: bake your Discord Application ID into the build (otherwise paste it in Settings -> Discord):
#   cmake -DWAXWING_DISCORD_CLIENT_ID=123456789012345678 ..
set(WAXWING_DISCORD_CLIENT_ID "" CACHE STRING "Default Discord Application ID for Rich Presence")

add_executable(Waxwing WIN32 MACOSX_BUNDLE
    src/main.cpp
    src/mainwindow.h

    # interface
    src/ui/theme.h
    src/ui/motion.h
    src/ui/icons.h
    src/ui/controls.h
    src/ui/tracklist.h
    src/ui/cards.h
    src/ui/deck.h
    src/ui/sleevestrip.h
    src/ui/drawers.h
    src/ui/stage.h
    src/ui/pages.h
    src/ui/dialogs.h
    src/ui/themeeditor.h
    src/ui/settings.h

    # playback, library and online services
    src/core/library.h
    src/core/playlists.h
    src/core/playqueue.h
    src/core/online.h
    src/core/relay.h
    src/core/google.h
    src/core/charts.h
    src/core/lyrics.h
    src/core/discord.h
    src/core/migrate.h
)

qt_add_resources(Waxwing fonts
    PREFIX "/fonts"
    BASE assets/fonts
    FILES
        assets/fonts/text-400.ttf
        assets/fonts/text-500.ttf
        assets/fonts/text-600.ttf
        assets/fonts/text-700.ttf
        assets/fonts/display-700.ttf
        assets/fonts/display-800.ttf
)

target_link_libraries(Waxwing PRIVATE Qt6::Widgets Qt6::Multimedia Qt6::Network)
target_compile_options(Waxwing PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
# MinGW: everything ends up in one translation unit, which exceeds the default PE section limit
target_compile_options(Waxwing PRIVATE $<$<BOOL:${MINGW}>:-Wa,-mbig-obj>)

if(WAXWING_DISCORD_CLIENT_ID)
    target_compile_definitions(Waxwing PRIVATE "WAXWING_DISCORD_CLIENT_ID=\"${WAXWING_DISCORD_CLIENT_ID}\"")
endif()
if(WAXWING_GOOGLE_CLIENT_ID)
    target_compile_definitions(Waxwing PRIVATE "WAXWING_GOOGLE_CLIENT_ID=\"${WAXWING_GOOGLE_CLIENT_ID}\"")
endif()
if(WAXWING_GOOGLE_CLIENT_SECRET)
    target_compile_definitions(Waxwing PRIVATE "WAXWING_GOOGLE_CLIENT_SECRET=\"${WAXWING_GOOGLE_CLIENT_SECRET}\"")
endif()

# NewPipe backend (optional at run time, needs Java): keep the jar next to the executable
add_custom_command(TARGET Waxwing POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "${CMAKE_CURRENT_SOURCE_DIR}/newpipe/newpipe-bridge.jar" "$<TARGET_FILE_DIR:Waxwing>")

enable_testing()
add_executable(test_playqueue tests/test_playqueue.cpp)
target_link_libraries(test_playqueue PRIVATE Qt6::Core)
add_test(NAME playqueue COMMAND test_playqueue)
