# QNX SDP 8.0 toolchain file for CMake.
#
# Usage (inside the SDP environment, after sourcing qnxsdp-env.sh):
#   cmake -B build-qnx -DCMAKE_TOOLCHAIN_FILE=cmake/qnx-toolchain.cmake \
#         -DQNX_TARGET_TRIPLET=x86_64-pc-nto-qnx8.0.0
#
# Requires the environment variables set by qnxsdp-env.sh:
#   QNX_HOST   — host tools (qcc, mkifs, ...)
#   QNX_TARGET — target headers and libraries
#
# NOTE: this file has NOT been tested yet — it is completed from the
# QNX SDP 8.0 documentation and must be verified once the SDP is
# installed (see docs/SETUP.md). Do not claim a QNX CMake build
# succeeded until it actually has.
if(NOT DEFINED ENV{QNX_HOST} OR NOT DEFINED ENV{QNX_TARGET})
  message(FATAL_ERROR
    "QNX_HOST / QNX_TARGET are not set. "
    "Source the SDP environment first: source $QNX_HOST/../qnxsdp-env.sh")
endif()

set(CMAKE_SYSTEM_NAME QNX)
set(CMAKE_SYSTEM_VERSION 8.0)
set(CMAKE_SYSTEM_PROCESSOR x86_64)

if(NOT QNX_TARGET_TRIPLET)
  set(QNX_TARGET_TRIPLET x86_64-pc-nto-qnx8.0.0)
endif()

set(CMAKE_C_COMPILER   "$ENV{QNX_HOST}/usr/bin/qcc")
set(CMAKE_CXX_COMPILER "$ENV{QNX_HOST}/usr/bin/q++")
set(CMAKE_C_FLAGS_INIT   "-Vgcc_nto${CMAKE_SYSTEM_PROCESSOR}")
set(CMAKE_CXX_FLAGS_INIT "-Vgcc_nto${CMAKE_SYSTEM_PROCESSOR}")

set(CMAKE_FIND_ROOT_PATH "$ENV{QNX_TARGET}")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

add_compile_definitions(__QNX__ _QNX_SOURCE)
