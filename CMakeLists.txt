cmake_minimum_required(VERSION 3.22)

#
# This file is generated only once,
# and is not re-generated if converter is called multiple times.
#
# User is free to modify the file as much as necessary
#

# Setup compiler settings
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)


# Define the build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif()

# Set the project name
set(CMAKE_PROJECT_NAME stm32_weather)

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Core project settings
project(${CMAKE_PROJECT_NAME})
message("Build type: " ${CMAKE_BUILD_TYPE})

# Enable CMake support for ASM and C languages
enable_language(CXX C ASM)

# Create an executable object type
add_executable(${CMAKE_PROJECT_NAME})

# Add STM32CubeMX generated sources
add_subdirectory(cmake/stm32cubemx)

# Add Remote YRShell, i.e. it will be fetched just before the build
add_subdirectory(cmake/yrshell_remote)

# Link directories setup
target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined library search paths
)

# Add sources to executable
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user sources here
    ${CMAKE_SOURCE_DIR}/app/AppInterface.cpp
    ${CMAKE_SOURCE_DIR}/app/PacketDecoder.cpp
    ${CMAKE_SOURCE_DIR}/app/YRShellSTM.cpp
    ${CMAKE_SOURCE_DIR}/app/S2LPInterface.cpp
    ${CMAKE_SOURCE_DIR}/app/Ethernet.cpp
    ${CMAKE_SOURCE_DIR}/app/RealTimeClock.c
    ${CMAKE_SOURCE_DIR}/app/SimpleLogger.c
    ${CMAKE_SOURCE_DIR}/app/UploadDataClient.cpp
    ${CMAKE_SOURCE_DIR}/app/TcpListener.cpp
    ${CMAKE_SOURCE_DIR}/app/BackupSRAM.c
    ${CMAKE_SOURCE_DIR}/app/ConfigMgr.cpp
)

# Add include paths
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined include paths
    ${CMAKE_SOURCE_DIR}/app
)

# Add project symbols (macros)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined symbols
)

# Add symbols for yrshell library
target_compile_definitions(yrshell PUBLIC
    # Add user defined symbols
    PLATFORM_STM32_VSCODE
)
# Add path to processorGlobals.h to YRShell Library
target_include_directories(yrshell PRIVATE
    ${CMAKE_SOURCE_DIR}/app
)
# Add path to STM32 HAL library to YRShell Library
target_link_libraries(yrshell PRIVATE stm32cubemx)

# Remove wrong libob.a library dependency when using cpp files
list(REMOVE_ITEM CMAKE_C_IMPLICIT_LINK_LIBRARIES ob)

set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -u _printf_float")

# Add linked libraries
target_link_libraries(${CMAKE_PROJECT_NAME}
    stm32cubemx
    yrshell

    # Add user defined libraries
)
