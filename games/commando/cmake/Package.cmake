cmake_minimum_required(VERSION 3.21)
if(NOT IS_ABSOLUTE "${output}" OR NOT name)
    message(FATAL_ERROR "Run the portable or portable-signed build target.")
endif()
if(NOT config STREQUAL "Release")
    message(FATAL_ERROR "Portable packages require a Release build.")
endif()
if(NOT pe_tool)
    message(FATAL_ERROR "Configure from a VS developer shell with dumpbin or objdump available.")
endif()
if(package STREQUAL "portable-signed")
    include("${CMAKE_CURRENT_LIST_DIR}/Sign.cmake")
elseif(package STREQUAL "portable")
    string(APPEND name "-unsigned")
else()
    message(FATAL_ERROR "Unknown package type.")
endif()

set(work "${output}/.${package}")
set(stage "${work}/Commando")
file(REMOVE_RECURSE "${work}")
file(MAKE_DIRECTORY "${stage}")
file(COPY "${exe}" "${assets}" DESTINATION "${stage}")
get_filename_component(bin "${exe}" DIRECTORY)
get_filename_component(tool "${pe_tool}" NAME_WE)
string(TOLOWER "${tool}" tool)
set(CMAKE_GET_RUNTIME_DEPENDENCIES_PLATFORM windows+pe)
set(CMAKE_GET_RUNTIME_DEPENDENCIES_TOOL "${tool}")
set(CMAKE_GET_RUNTIME_DEPENDENCIES_COMMAND "${pe_tool}")
# Resolve the complete import tree, including dependencies of vcpkg DLLs.
# Windows supplies system DLLs and the Vulkan loader through the GPU driver.
if(notes)
    set(check_crt POST_INCLUDE_REGEXES [=[[/\\](msvcp|vcruntime|concrt)14[^/\\]*[.]dll$]=])
    file(COPY "${notes}" DESTINATION "${stage}")
endif()
file(GET_RUNTIME_DEPENDENCIES
    EXECUTABLES "${exe}"
    DIRECTORIES "${bin}" ${dirs}
    PRE_EXCLUDE_REGEXES "^(api|ext)-ms-" "^vulkan-1[.]dll$"
    ${check_crt}
    # CMake can return mixed separators, e.g. C:\Windows\system32/user32.dll.
    POST_EXCLUDE_REGEXES [=[[/\\][Ss][Yy][Ss][Tt][Ee][Mm]32[/\\]]=]
                         [=[[/\\][Ss][Yy][Ss][Ww][Oo][Ww]64[/\\]]=]
    RESOLVED_DEPENDENCIES_VAR dlls)
if(notes AND (dlls OR crt))
    message(FATAL_ERROR "Static release has unexpected runtime dependencies: ${dlls} ${crt}")
endif()
foreach(dll IN LISTS dlls)
    file(COPY "${dll}" DESTINATION "${stage}")
endforeach()
# Use redistributable CRT files from the toolchain, never System32 copies.
foreach(runtime IN LISTS crt)
    file(COPY "${runtime}" DESTINATION "${stage}")
endforeach()

set(game "${stage}/commando.exe")
# Test with the developer PATH removed so it cannot hide missing DLLs.
set(original_path "$ENV{PATH}")
set(ENV{PATH} "$ENV{SystemRoot}/System32;$ENV{SystemRoot}")
execute_process(COMMAND "${game}" --test WORKING_DIRECTORY "${stage}"
    TIMEOUT 180 COMMAND_ERROR_IS_FATAL ANY)
set(ENV{PATH} "${original_path}")
if(package STREQUAL "portable-signed")
    sign_game("${game}")
endif()
execute_process(COMMAND "${CMAKE_COMMAND}" -E tar cf "${name}.zip" --format=zip Commando
    WORKING_DIRECTORY "${work}" COMMAND_ERROR_IS_FATAL ANY)
file(SHA256 "${work}/${name}.zip" sha)
file(WRITE "${work}/${name}.zip.sha256" "${sha}  ${name}.zip\n")
foreach(ext zip zip.sha256)
    file(RENAME "${work}/${name}.${ext}" "${output}/${name}.${ext}")
endforeach()
file(REMOVE_RECURSE "${work}")
message(STATUS "Created ${output}/${name}.zip and SHA-256 checksum")
