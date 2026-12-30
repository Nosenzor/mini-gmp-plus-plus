# Installs the built library into a scratch prefix, then builds and runs
# tests/c_consumer against that prefix.  Fails if a program written in C
# cannot link the installed package.
#
# cmake -DBUILD_DIR=... -DWORK_DIR=... -DCONFIG=... -DGENERATOR=...
#       [-DGENERATOR_PLATFORM=...] [-DMAKE_PROGRAM=...] -DC_COMPILER=...
#       [-DC_FLAGS=...] [-DLINKER_FLAGS=...] -P installed_c_consumer.cmake

function(run)
    execute_process(COMMAND ${ARGN} RESULT_VARIABLE result)
    if(NOT result EQUAL 0)
        string(REPLACE ";" " " command "${ARGN}")
        message(FATAL_ERROR "failed (${result}): ${command}")
    endif()
endfunction()

# Start afresh: a stale prefix or cache could hide a broken package.
file(REMOVE_RECURSE "${WORK_DIR}")

set(install_config)
set(build_config)
if(CONFIG)
    set(install_config --config "${CONFIG}")
    set(build_config --config "${CONFIG}")
endif()

set(configure_args
    -S "${CMAKE_CURRENT_LIST_DIR}/c_consumer"
    -B "${WORK_DIR}/build"
    -G "${GENERATOR}"
    "-DCMAKE_PREFIX_PATH=${WORK_DIR}/prefix"
    "-DCMAKE_BUILD_TYPE=${CONFIG}"
    "-DCMAKE_C_COMPILER=${C_COMPILER}"
    "-DCMAKE_C_FLAGS=${C_FLAGS}"
    "-DCMAKE_EXE_LINKER_FLAGS=${LINKER_FLAGS}"
)
if(GENERATOR_PLATFORM)
    list(APPEND configure_args -A "${GENERATOR_PLATFORM}")
endif()
if(MAKE_PROGRAM)
    list(APPEND configure_args "-DCMAKE_MAKE_PROGRAM=${MAKE_PROGRAM}")
endif()

run(${CMAKE_COMMAND} --install "${BUILD_DIR}" --prefix "${WORK_DIR}/prefix" ${install_config})
run(${CMAKE_COMMAND} ${configure_args})
run(${CMAKE_COMMAND} --build "${WORK_DIR}/build" ${build_config})
