# SPDX-License-Identifier: MPL-2.0
cmake_minimum_required(VERSION 3.14.0)
project(hdaudio.audio LANGUAGES C VERSION 4.1)

set(CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake")

include(CPM-init)

get_verstring(VERSTRING)

if(NOT TARGET pcie)
    CPMGetPackage(pcie.library)
endif()

if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
    set(CMAKE_INSTALL_PREFIX "${PROJECT_SOURCE_DIR}/install" CACHE PATH "Install path" FORCE)
endif()

add_executable(hdaudio.audio
    src/main.c
    src/exclusion.c
    src/playback.c
    src/hda_controller.c
    src/hda_codec.c
)

target_include_directories(hdaudio.audio PRIVATE include/internal)
target_compile_definitions(hdaudio.audio PRIVATE
    VERSION_STRING="${VERSTRING}"
    LIBRARY_VERSION=${PROJECT_VERSION_MAJOR}
    LIBRARY_REVISION=${PROJECT_VERSION_MINOR}
    LIBRARY_NAME="${PROJECT_NAME}"
)
target_compile_options(hdaudio.audio PRIVATE -m68020 -Os -ffreestanding -fomit-frame-pointer
    -fno-builtin -fno-common -Wall -Wextra -Werror)
set_source_files_properties(src/exclusion.c PROPERTIES COMPILE_OPTIONS
    "-fcall-saved-d0;-fcall-saved-d1;-fcall-saved-a0;-fcall-saved-a1")
target_link_options(hdaudio.audio PRIVATE -m68020 -nostdlib -nostartfiles -s
    "-Wl,-T${CMAKE_CURRENT_SOURCE_DIR}/ldscript.lds"
    "-Wl,-Map,${CMAKE_CURRENT_BINARY_DIR}/hdaudio.audio.map")
set_property(TARGET hdaudio.audio APPEND PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/ldscript.lds")
target_link_libraries(hdaudio.audio PRIVATE pcie gcc)

check_rom(hdaudio.audio hdaudio.audio)

add_library(hdaudio_mode OBJECT audio_modes/mode.c)
target_compile_options(hdaudio_mode PRIVATE -m68020 -ffreestanding -Wall -Wextra -Werror)
add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/HDAUDIO"
    COMMAND "${CMAKE_OBJCOPY}" -O binary --only-section=.data $<TARGET_OBJECTS:hdaudio_mode>
        "${CMAKE_CURRENT_BINARY_DIR}/HDAUDIO"
    DEPENDS hdaudio_mode $<TARGET_OBJECTS:hdaudio_mode> VERBATIM)
add_custom_target(hdaudio_modes ALL DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/HDAUDIO")
add_dependencies(hdaudio.audio hdaudio_modes)

add_executable(HdaPlaybackTest EXCLUDE_FROM_ALL tests/playback_test.c src/playback.c)
target_include_directories(HdaPlaybackTest PRIVATE include/internal)
target_compile_options(HdaPlaybackTest PRIVATE -m68020 -mcrt=clib2 -Os -Wall -Wextra -Werror)
target_link_options(HdaPlaybackTest PRIVATE -m68020 -mcrt=clib2)

add_executable(HdaTone tests/hdmi_tone.c)
target_compile_options(HdaTone PRIVATE -m68020 -mcrt=clib2 -Os -Wall -Wextra -Werror)
target_link_options(HdaTone PRIVATE -m68020 -mcrt=clib2)

add_project_info(
    "PCI High Definition Audio playback for AmigaOS 3.x"
    "marlon@amigadev.com (Marlon Beijer)"
    "driver/audio"
    "m68k-amigaos"
)
add_aminet_readme_generator(hdaudio.audio "hdaudio.audio.readme")

install(PROGRAMS "${CMAKE_CURRENT_BINARY_DIR}/hdaudio.audio" DESTINATION Devs/AHI)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/HDAUDIO" DESTINATION Devs/AudioModes)
install(TARGETS HdaTone RUNTIME DESTINATION HDAudio)
install(FILES LICENSE README.md DESTINATION HDAudio)
