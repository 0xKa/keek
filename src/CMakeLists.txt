configure_file(keek_config.h.in keek_config.h @ONLY)

find_package(Git QUIET)
add_custom_target(keekversion
    COMMAND ${CMAKE_COMMAND}
        -DKEEK_PROJECT_VERSION=${PROJECT_VERSION}
        -DKEEK_SOURCE_DIR=${PROJECT_SOURCE_DIR}
        -DKEEK_VERSION_HEADER=${CMAKE_CURRENT_BINARY_DIR}/keek_version.h
        -DGIT_EXECUTABLE=${GIT_EXECUTABLE}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/version.cmake
    BYPRODUCTS ${CMAKE_CURRENT_BINARY_DIR}/keek_version.h
)

add_library(keekconfig INTERFACE)
target_include_directories(keekconfig INTERFACE ${CMAKE_CURRENT_BINARY_DIR})

add_subdirectory(core)
add_subdirectory(daemon)
add_subdirectory(cli)

add_dependencies(keek keekversion)
add_dependencies(keekd keekversion)
