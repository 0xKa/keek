set(version "${KEEK_PROJECT_VERSION}")

if(GIT_EXECUTABLE AND EXISTS "${KEEK_SOURCE_DIR}/.git")
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" -C "${KEEK_SOURCE_DIR}" describe --tags --match "v[0-9]*" --dirty
        OUTPUT_VARIABLE described
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
        RESULT_VARIABLE result
    )
    if(result EQUAL 0)
        string(REGEX REPLACE "^v" "" version "${described}")
    endif()
endif()

file(CONFIGURE OUTPUT "${KEEK_VERSION_HEADER}" CONTENT "#pragma once\n\n#define KEEK_VERSION \"${version}\"\n")
