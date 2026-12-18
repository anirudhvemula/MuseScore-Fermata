# SPDX-License-Identifier: GPL-3.0-only
add_library(fermata_core STATIC
    audioanalysis.cpp
    fourierstudio.cpp
    instrumentlab.cpp
    sonicpigenerator.cpp
    visualizationbuffer.cpp
)
target_compile_features(fermata_core PUBLIC cxx_std_17)
target_include_directories(fermata_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
set_target_properties(fermata_core PROPERTIES POSITION_INDEPENDENT_CODE ON)

if (MUSE_ENABLE_UNIT_TESTS AND TARGET muse::global AND NOT OS_IS_WASM)
    add_subdirectory(tests)
endif()

# Exercise the desktop adapter only in the native MuseScore test build.
if (TARGET muse_audio_tests AND NOT OS_IS_WASM)
    set(MODULE_TEST fermata_audio_tests)
    set(MODULE_TEST_SRC fermataaudiomodule.cpp tests/desktop_audio_tests.cpp)
    set(MODULE_TEST_LINK fermata_core muse::audio muse_audio_engine)
    include(SetupGTest)

    if (WIN32)
        # The mixer pulls in codec DLLs before the app has been installed.
        # Use the same dependency manifest as MuseScore's install step.
        set(_runtime_dirs "$<TARGET_FILE_DIR:Qt6::Core>")
        get_property(_deps GLOBAL PROPERTY EXTDEPS_CONSUMED)
        foreach(_dep IN LISTS _deps)
            get_property(_libs GLOBAL PROPERTY ${_dep}_INSTALL_LIBRARIES)
            foreach(_lib IN LISTS _libs)
                get_filename_component(_dir "${_lib}" DIRECTORY)
                list(APPEND _runtime_dirs "${_dir}")
            endforeach()
        endforeach()
        list(REMOVE_DUPLICATES _runtime_dirs)
        foreach(_dir IN LISTS _runtime_dirs)
            set_property(TEST fermata_audio_tests APPEND PROPERTY ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:${_dir}")
        endforeach()
    endif()
endif()
