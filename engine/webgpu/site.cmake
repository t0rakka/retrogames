# One standalone game per build tree. Pack data/ and embed the browser
# lifecycle in the game's page, keeping the site self-contained.
function(retro_site target page)
    set(game "${CMAKE_CURRENT_SOURCE_DIR}")
    set(site "${CMAKE_CURRENT_BINARY_DIR}/site")
    set_target_properties(${target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${site}")
    set(host "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/host.js")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${host}")
    file(READ "${host}" ENGINE_HOST)
    configure_file("${page}" "${site}/index.html" @ONLY)
    find_program(MANGO_COMPRESS mango-compress HINTS "${MANGO_ROOT}/build/tools" NO_CMAKE_FIND_ROOT_PATH REQUIRED)
    file(GLOB_RECURSE assets CONFIGURE_DEPENDS "${game}/data/*")
    list(FILTER assets EXCLUDE REGEX "/data/inputs/")
    set(stage "${CMAKE_CURRENT_BINARY_DIR}/pack-runtime")
    set(prepare "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../../cmake/StageRuntime.cmake")
    # Also repack when a source asset is removed.
    string(JOIN "\n" manifest ${assets})
    file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/assets.txt" CONTENT "@manifest@" @ONLY)
    add_custom_command(OUTPUT "${site}/${target}.hbs"
        COMMAND "${CMAKE_COMMAND}" "-Dgame=${game}" "-Dstage=${stage}" -P "${prepare}"
        COMMAND "${CMAKE_COMMAND}" -E chdir "${stage}" "${MANGO_COMPRESS}" --method zstd --level 6 --output "${CMAKE_CURRENT_BINARY_DIR}/${target}.tmp.hbs" data
        COMMAND "${CMAKE_COMMAND}" -E rename "${CMAKE_CURRENT_BINARY_DIR}/${target}.tmp.hbs" "${site}/${target}.hbs"
        WORKING_DIRECTORY "${game}" DEPENDS "${prepare}" ${assets} "${CMAKE_CURRENT_BINARY_DIR}/assets.txt" VERBATIM)
    add_custom_target(pack ALL DEPENDS "${site}/${target}.hbs")
    if(MANGO_WEBGPU_THREADS)
        set(server_args --threads)
    endif()
    find_program(PYTHON python3 NO_CMAKE_FIND_ROOT_PATH REQUIRED)
    add_custom_target(server
        COMMAND "${PYTHON}" "${MANGO_ROOT}/examples/webgpu/server.py" ${server_args}
        DEPENDS ${target} pack WORKING_DIRECTORY "${site}" USES_TERMINAL)
endfunction()
