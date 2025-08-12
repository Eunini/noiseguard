cmake_minimum_required(VERSION 3.10)
project(noiseguard VERSION 1.0.0)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Find required packages
find_package(PkgConfig REQUIRED)

# Check for PortAudio
pkg_check_modules(PORTAUDIO REQUIRED portaudio-2.0)

# Check for SQLite3
find_package(SQLite3 REQUIRED)

# Check for cJSON
find_package(PkgConfig REQUIRED)
pkg_check_modules(CJSON REQUIRED libcjson)

# Check for libmicrohttpd
pkg_check_modules(MHD REQUIRED libmicrohttpd)

# Check for pthread
find_package(Threads REQUIRED)

# Include directories
include_directories(${PORTAUDIO_INCLUDE_DIRS})
include_directories(${CJSON_INCLUDE_DIRS})
include_directories(${MHD_INCLUDE_DIRS})

# Source files
set(SOURCES
    src/main.c
    src/audio_capture.c
    src/database.c
    src/config.c
    src/rest_api.c
    src/websocket.c
    src/utils.c
)

# Create executable
add_executable(${PROJECT_NAME} ${SOURCES})

# Link libraries
target_link_libraries(${PROJECT_NAME} 
    ${PORTAUDIO_LIBRARIES}
    ${SQLite3_LIBRARIES}
    ${CJSON_LIBRARIES}
    ${MHD_LIBRARIES}
    Threads::Threads
    m
)

# Compiler flags
target_compile_options(${PROJECT_NAME} PRIVATE 
    ${PORTAUDIO_CFLAGS_OTHER}
    ${CJSON_CFLAGS_OTHER}
    ${MHD_CFLAGS_OTHER}
    -Wall -Wextra -O2
)

# Install target
install(TARGETS ${PROJECT_NAME} DESTINATION bin)
install(FILES config/noiseguard.json DESTINATION /etc/noiseguard/)
