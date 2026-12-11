cmake_minimum_required(VERSION 3.16)
project(qnx-latency-tool C)

# QNX SDP 8.0 target build:
#   source $QNX_HOST/../qnxsdp-env.sh   (or qnxsdp-env.bat on Windows)
#   cmake -B build-qnx -DCMAKE_TOOLCHAIN_FILE=cmake/qnx-toolchain.cmake \
#         -DQNX_TARGET_TRIPLET=x86_64-pc-nto-qnx8.0.0
#   cmake --build build-qnx
#
# Linux host build (simulation only, for verifying the logic):
#   cmake -B build-host && cmake --build build-host
# The host binaries are clearly marked "linux-sim" and are NOT a QNX run.

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

if(QNX)
  message(STATUS "Building for QNX SDP 8.0 (target ${QNX_TARGET_TRIPLET})")
  add_compile_definitions(__QNX__)
endif()

add_library(latency_common STATIC src/common.c)
target_include_directories(latency_common PUBLIC src)
target_link_libraries(latency_common m)

add_executable(qnx_latency_server src/server.c)
target_link_libraries(qnx_latency_server latency_common)

add_executable(qnx_latency_client src/client.c)
target_link_libraries(qnx_latency_client latency_common)

# On QNX, the server needs no extra libraries for MsgSend/MsgReceive;
# name_attach/name_open live in libc. Keep -lm for the statistics code.
install(TARGETS qnx_latency_server qnx_latency_client
        RUNTIME DESTINATION bin)
