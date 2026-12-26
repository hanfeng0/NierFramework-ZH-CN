# NierFramework runtime: built as dinput8.dll (proxy loader).
file(GLOB_RECURSE NIERFW_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/*.hpp
)

add_library(nierframework SHARED
    ${NIERFW_SOURCES}
    loader/dinput8.def
    ${CMAKE_SOURCE_DIR}/include/nierframework/API.h
)

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} FILES ${NIERFW_SOURCES})

set_target_properties(nierframework PROPERTIES OUTPUT_NAME dinput8)

target_include_directories(nierframework PRIVATE
    ${CMAKE_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_compile_definitions(nierframework PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)

target_link_libraries(nierframework PRIVATE
    spdlog::spdlog
    kananlib
    safetyhook::safetyhook
    imgui
    lua
    sol2
)

if(MSVC)
    # /EHa so try/catch(...) and SEH interoperate when reading game memory.
    target_compile_options(nierframework PRIVATE /EHa /W4 /permissive- /bigobj /external:anglebrackets /external:W0)
endif()

# --- YoRHa Protocol package: the same DLL under another name + mod.toml, laid out like the game folder ---
# Configure again when the version changes, so mod.toml follows it.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS core/Version.hpp)
file(STRINGS core/Version.hpp _version_line REGEX "NIERFW_VERSION_STRING")
string(REGEX MATCH "[0-9]+\\.[0-9]+\\.[0-9]+" NIERFW_VERSION "${_version_line}")
set(NIERFW_YORHA_MOD "${CMAKE_BINARY_DIR}/yorha/$<CONFIG>/nams/mods/nierframework")
configure_file(${CMAKE_SOURCE_DIR}/data/yorha/mod.toml ${CMAKE_BINARY_DIR}/yorha/mod.toml @ONLY)
add_custom_target(nierfw-yorha ALL
    COMMAND ${CMAKE_COMMAND} -E make_directory "${NIERFW_YORHA_MOD}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:nierframework> "${NIERFW_YORHA_MOD}/nierframework.dll"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_BINARY_DIR}/yorha/mod.toml" "${NIERFW_YORHA_MOD}/mod.toml"
    VERBATIM
)
add_dependencies(nierfw-yorha nierframework)

# --- Deploy: copy the DLL and the nierframework/ data folder into the game dir ---
if(NIERFW_DEPLOY)
    # Runs on every build (not only when the DLL relinks) so edited scripts/plugins are deployed too.
    get_property(_mod_plugins GLOBAL PROPERTY NIERFW_MOD_PLUGINS)
    set(_plugin_files "$<TARGET_FILE:example_plugin>")
    foreach(_t IN LISTS _mod_plugins)
        string(APPEND _plugin_files "$<SEMICOLON>$<TARGET_FILE:${_t}>")
    endforeach()
    add_custom_target(nierfw-deploy ALL
        COMMAND ${CMAKE_COMMAND}
            -DDLL=$<TARGET_FILE:nierframework>
            -DSRC=${CMAKE_SOURCE_DIR}/data/nierframework
            "-DDST=${NIERFW_GAME_DIR}"
            -DMODS=${CMAKE_SOURCE_DIR}/mods
            "-DPLUGINS=${_plugin_files}"
            -DYORHA=$<$<BOOL:${NIERFW_DEPLOY_YORHA}>:${NIERFW_YORHA_MOD}>
            -P ${CMAKE_SOURCE_DIR}/cmake/Deploy.cmake
        COMMENT "Deploying NierFramework to ${NIERFW_GAME_DIR}"
        VERBATIM
    )
    add_dependencies(nierfw-deploy nierframework nierfw-yorha example_plugin ${_mod_plugins})
endif()
