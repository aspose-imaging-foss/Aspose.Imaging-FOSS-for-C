cmake_minimum_required(VERSION 3.20)
project(AsposeImagingFoss VERSION 0.1.0 LANGUAGES CXX)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

find_package(Threads REQUIRED)

add_library(aspose_imaging STATIC src/image_format.cpp src/image_info.cpp src/documents.cpp src/dicom.cpp src/heif.cpp src/input.cpp src/async_input.cpp)
add_library(aspose::imaging ALIAS aspose_imaging)
target_link_libraries(aspose_imaging PRIVATE Threads::Threads)
target_compile_features(aspose_imaging PUBLIC cxx_std_20)
target_include_directories(aspose_imaging PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
    "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")
set_target_properties(aspose_imaging PROPERTIES CXX_EXTENSIONS OFF EXPORT_NAME imaging)

set(package_dir "${CMAKE_INSTALL_LIBDIR}/cmake/AsposeImagingFoss")
configure_package_config_file(cmake/AsposeImagingFossConfig.cmake.in
    "${CMAKE_CURRENT_BINARY_DIR}/AsposeImagingFossConfig.cmake"
    INSTALL_DESTINATION "${package_dir}")
write_basic_package_version_file("${CMAKE_CURRENT_BINARY_DIR}/AsposeImagingFossConfigVersion.cmake"
    COMPATIBILITY SameMinorVersion)

install(TARGETS aspose_imaging EXPORT AsposeImagingFossTargets
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}")
install(DIRECTORY include/ DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
install(FILES LICENSE DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/AsposeImagingFoss")
install(EXPORT AsposeImagingFossTargets NAMESPACE aspose:: DESTINATION "${package_dir}")
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/AsposeImagingFossConfig.cmake"
              "${CMAKE_CURRENT_BINARY_DIR}/AsposeImagingFossConfigVersion.cmake"
    DESTINATION "${package_dir}")

if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
    set(CPACK_GENERATOR ZIP)
    set(CPACK_PACKAGE_VENDOR "Aspose")
    include(CPack)
    include(CTest)
    if(BUILD_TESTING)
        add_executable(detection_tests tests/detection.cpp)
        target_link_libraries(detection_tests PRIVATE aspose::imaging)
        add_test(NAME detection COMMAND detection_tests)
        add_executable(metadata_tests tests/metadata.cpp)
        target_link_libraries(metadata_tests PRIVATE aspose::imaging)
        add_test(NAME metadata COMMAND metadata_tests)
        add_executable(document_tests tests/documents.cpp)
        target_link_libraries(document_tests PRIVATE aspose::imaging)
        add_test(NAME documents COMMAND document_tests)
        add_executable(dicom_tests tests/dicom.cpp)
        target_link_libraries(dicom_tests PRIVATE aspose::imaging)
        add_test(NAME dicom COMMAND dicom_tests)
        add_executable(heif_tests tests/heif.cpp)
        target_link_libraries(heif_tests PRIVATE aspose::imaging)
        add_test(NAME heif COMMAND heif_tests)
        add_executable(input_tests tests/input.cpp)
        target_link_libraries(input_tests PRIVATE aspose::imaging)
        add_test(NAME input COMMAND input_tests)
        add_executable(async_input_tests tests/async_input.cpp)
        target_link_libraries(async_input_tests PRIVATE aspose::imaging)
        add_test(NAME async_input COMMAND async_input_tests)
    endif()
endif()
