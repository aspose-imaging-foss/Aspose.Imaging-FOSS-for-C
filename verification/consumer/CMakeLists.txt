cmake_minimum_required(VERSION 3.20)
project(InstalledConsumer LANGUAGES CXX)

# Require the unpacked installation, even on machines with another version installed.
find_package(AsposeImagingFoss 0.1 CONFIG REQUIRED PATHS "${PACKAGE_PREFIX}" NO_DEFAULT_PATH)
add_executable(verify_api main.cpp)
target_link_libraries(verify_api PRIVATE aspose::imaging)

enable_testing()
add_test(NAME installed_api COMMAND verify_api "${REFERENCE_CASES}" "${CMAKE_CURRENT_BINARY_DIR}/image.bin")
