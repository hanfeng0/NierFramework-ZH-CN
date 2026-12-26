# Post-build deploy, run with: cmake -DDLL=<dll> -DSRC=<data/nierframework> -DDST=<game dir> [-DMODS=<mods dir>] -P Deploy.cmake
# - dinput8.dll and autorun/ scripts are always refreshed
# - MODS: local, untracked folder of mods under development, one folder per mod laid out like the game
#   folder (<mod>/nierframework/autorun/*.lua); their nierframework/ contents are copied too
# - config.ini is only copied if the game folder doesn't have one yet (keeps user edits)

# - YORHA (optional): folder of the YoRHa Protocol mod, copied to nams/mods/nierframework/ instead of dinput8.dll
if(YORHA)
    file(MAKE_DIRECTORY "${DST}/nams/mods/nierframework")
    foreach(_f nierframework.dll mod.toml)
        file(COPY_FILE "${YORHA}/${_f}" "${DST}/nams/mods/nierframework/${_f}" ONLY_IF_DIFFERENT)
    endforeach()
else()
    # YoRHa Protocol may have put its own dinput8.dll there: never replace a file that isn't ours.
    set(_ours TRUE)
    if(EXISTS "${DST}/dinput8.dll")
        file(STRINGS "${DST}/dinput8.dll" _mark REGEX "NierFramework" LIMIT_COUNT 1)
        if(NOT _mark)
            set(_ours FALSE)
        endif()
    endif()
    if(_ours)
        file(COPY_FILE "${DLL}" "${DST}/dinput8.dll" ONLY_IF_DIFFERENT)
    else()
        message(WARNING "${DST}/dinput8.dll belongs to another mod loader: not replaced. For YoRHa Protocol configure with -DNIERFW_DEPLOY_YORHA=ON")
    endif()
endif()

file(MAKE_DIRECTORY "${DST}/nierframework/autorun")
file(GLOB _scripts "${SRC}/autorun/*")
foreach(_f IN LISTS _scripts)
    get_filename_component(_name "${_f}" NAME)
    file(COPY_FILE "${_f}" "${DST}/nierframework/autorun/${_name}" ONLY_IF_DIFFERENT)
endforeach()

# Mods under development (mods/<mod>/nierframework/** -> <game>/nierframework/**). Files are only added or
# refreshed, never deleted; .git and other dot-folders are skipped.
if(MODS AND EXISTS "${MODS}")
    file(GLOB _mods LIST_DIRECTORIES true "${MODS}/*")
    foreach(_mod IN LISTS _mods)
        if(IS_DIRECTORY "${_mod}/nierframework")
            file(GLOB_RECURSE _files RELATIVE "${_mod}/nierframework" "${_mod}/nierframework/*")
            foreach(_rel IN LISTS _files)
                get_filename_component(_dir "${DST}/nierframework/${_rel}" DIRECTORY)
                file(MAKE_DIRECTORY "${_dir}")
                file(COPY_FILE "${_mod}/nierframework/${_rel}" "${DST}/nierframework/${_rel}" ONLY_IF_DIFFERENT)
            endforeach()
        endif()
    endforeach()
endif()

if(NOT EXISTS "${DST}/nierframework/config.ini")
    file(COPY_FILE "${SRC}/config.ini" "${DST}/nierframework/config.ini")
endif()

# Plugins (semicolon-separated list of DLLs) -> nierframework/plugins/
if(PLUGINS)
    file(MAKE_DIRECTORY "${DST}/nierframework/plugins")
    foreach(_p IN LISTS PLUGINS)
        get_filename_component(_name "${_p}" NAME)
        file(COPY_FILE "${_p}" "${DST}/nierframework/plugins/${_name}" ONLY_IF_DIFFERENT)
    endforeach()
endif()
