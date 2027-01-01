# Native Windows packaging only. No signing credentials in the build tree.
set(PORTABLE_DLL_DIRS "" CACHE STRING "Additional trusted runtime DLL directories (semicolon separated)")
find_program(PORTABLE_SIGNTOOL NAMES signtool)
find_program(PORTABLE_PE_TOOL NAMES dumpbin objdump)
if(NOT GAME_LOCAL_MANGO)
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS_SKIP TRUE)
    include(InstallRequiredSystemLibraries)
endif()

set(dll_dirs "${PORTABLE_DLL_DIRS}")
if(TARGET mango::core)
    list(APPEND dll_dirs "$<TARGET_FILE_DIR:mango::core>")
endif()
if(MSVC_CXX_ARCHITECTURE_ID)
    string(TOLOWER "${MSVC_CXX_ARCHITECTURE_ID}" arch)
elseif(CMAKE_CXX_COMPILER_ARCHITECTURE_ID)
    string(TOLOWER "${CMAKE_CXX_COMPILER_ARCHITECTURE_ID}" arch)
else()
    string(TOLOWER "${CMAKE_SYSTEM_PROCESSOR}" arch)
endif()
if(arch MATCHES "^(amd64|x86_64)$")
    set(arch x64)
endif()

foreach(package IN ITEMS portable portable-signed)
    add_custom_target(${package}
        COMMAND "${CMAKE_COMMAND}"
            "-Dconfig=$<CONFIG>"
            "-Dexe=$<TARGET_FILE:commando>"
            "-Dassets=${archive_path}"
            "-Doutput=${CMAKE_CURRENT_BINARY_DIR}/dist"
            "-Dname=commando-${PROJECT_VERSION}-windows-${arch}"
            "-Dpackage=${package}"
            "-Ddirs=${dll_dirs}"
            "-Dcrt=${CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS}"
            "-Dnotes=${release_notes}"
            "-Dpe_tool=${PORTABLE_PE_TOOL}"
            "-Dsigntool=${PORTABLE_SIGNTOOL}"
            -P "${CMAKE_CURRENT_LIST_DIR}/Package.cmake"
        DEPENDS pack
        USES_TERMINAL VERBATIM)
endforeach()
