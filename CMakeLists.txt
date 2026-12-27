# PONYHOF — the plugin (VST3, AU on the Mac) and the standalone app, with JUCE 8.
#   cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release
# JUCE comes from GitHub (or -DPNY_JUCE_DIR=/path/to/JUCE).
cmake_minimum_required(VERSION 3.22)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    endif()
endif()
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# the version: the release's own number (VERSION), also the one the DAW shows in the plugin's info
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" PLUGIN_VERSION LIMIT_COUNT 1)
string(STRIP "${PLUGIN_VERSION}" PLUGIN_VERSION)
project(PONYHOF VERSION ${PLUGIN_VERSION} LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(PNY_JUCE_DIR "" CACHE PATH "a JUCE checkout (empty: from GitHub)")
if(PNY_JUCE_DIR)
    add_subdirectory(${PNY_JUCE_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.15
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(juce)
endif()

set(PNY_FORMATS VST3 Standalone)
if(PNY_LOCAL_TEST)
    set(PNY_FORMATS VST3)
endif()
if(APPLE)
    list(APPEND PNY_FORMATS AU)
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    list(APPEND PNY_FORMATS LV2)
endif()

juce_add_plugin(Pny
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/res/icon.png"    # the app icon (tools/icon/make_icon.py in swtd-common)
    PRODUCT_NAME "PONYHOF"
    COMPANY_NAME "swtdr34mz"
    BUNDLE_ID "com.swtdr34mz.ponyhof"
    LV2URI "https://github.com/swtdr34mz-afk/PONYHOF"
    PLUGIN_MANUFACTURER_CODE Swtd
    PLUGIN_CODE PnyD
    FORMATS ${PNY_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    MICROPHONE_PERMISSION_ENABLED FALSE
    # the standalone's Audio/MIDI settings have a "Bluetooth MIDI" button; without this text macOS kills the app
    BLUETOOTH_PERMISSION_ENABLED TRUE
    BLUETOOTH_PERMISSION_TEXT "PONYHOF uses Bluetooth to connect Bluetooth MIDI keyboards and controllers.")

juce_add_binary_data(PnyData SOURCES
    fonts/FiraSans-SemiBold.ttf
    fonts/FiraSans-Bold.ttf
    fonts/FiraSans-ExtraBold.ttf
    fonts/AnonymousPro-Bold.ttf
    fonts/KronaOne-Regular.ttf
    res/swtdr34mz-tag.png
    res/knob-take5.png
    res/cutoff-take5.png
    res/pnyknob_s.png res/pnyknob_b.png
    res/pnychick0.png res/pnychick1.png res/pnychick2.png res/pnychick3.png res/pnychick4.png res/pnychick5.png
    res/parts/jack.png res/parts/key_y_0.png res/parts/key_y_1.png res/parts/pad_0_0.png res/parts/pad_0_1.png res/parts/pad_0_2.png res/parts/pad_0_3.png res/parts/pad_0_4.png res/parts/pad_0_5.png res/parts/pad_1_0.png res/parts/pad_1_1.png res/parts/pad_1_2.png res/parts/pad_1_3.png res/parts/pad_1_4.png res/parts/pad_1_5.png res/parts/rk_h2_black_0.png res/parts/rk_h2_black_1.png res/parts/rk_h2_green_0.png res/parts/rk_h2_green_1.png res/parts/rk_h2_orange_0.png res/parts/rk_h2_orange_1.png res/parts/rk_h2_turq_0.png res/parts/rk_h2_turq_1.png res/parts/rk_h2_white_0.png res/parts/rk_h2_white_1.png res/parts/rk_h3_green_0.png res/parts/rk_h3_green_1.png res/parts/rk_h3_green_2.png res/parts/rk_pw_black_0.png res/parts/rk_s2_black_0.png res/parts/rk_s2_black_1.png res/parts/rk_v2_orange_0.png res/parts/rk_v2_orange_1.png res/parts/rk_v2_turq_0.png res/parts/rk_v2_turq_1.png res/parts/rk_v3_white_0.png res/parts/rk_v3_white_1.png res/parts/rk_v3_white_2.png res/parts/rkey_0_0.png res/parts/rkey_0_1.png res/parts/rkey_0_2.png res/parts/rkey_0_3.png res/parts/rkey_0_4.png res/parts/rkey_0_5.png res/parts/rkey_1_0.png res/parts/rkey_1_1.png res/parts/rkey_1_2.png res/parts/rkey_1_3.png res/parts/rkey_1_4.png res/parts/rkey_1_5.png
    )

target_sources(Pny PRIVATE
    swtd-remote/SwtdRemote.cpp src/PluginProcessor.cpp
    src/PluginEditor.cpp
    src/StudioView.cpp src/PonyParts.cpp
    src/ui/Look.cpp src/ui/Render.cpp src/ui/P6Parts.cpp
    dsp/Engine.cpp
    dsp/Params.cpp
    dsp/Presets.cpp)

target_include_directories(Pny PRIVATE dsp src swtd-remote)

target_compile_definitions(Pny PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Pny PRIVATE
    PnyData
    juce::juce_audio_utils
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)

# CLAP (Bitwig, Reaper, FL Studio, Studio One ...) from the free-audio JUCE extension: the same plugin, one more format
include(FetchContent)
FetchContent_Declare(clap_juce_extensions
    GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
    GIT_TAG 1a1f724153f7fe9960804b045d8d708f3eb29ac3)   # (main, 9.12.2026: the tags are older than JUCE 8)
FetchContent_MakeAvailable(clap_juce_extensions)
clap_juce_extensions_plugin(TARGET Pny
    CLAP_ID "com.swtdr34mz.ponyhof"
    CLAP_FEATURES instrument synthesizer stereo)

# a picture of the editor, without a window (tools/snapshot.cpp): -DPNY_SNAPSHOT=ON
option(PNY_SNAPSHOT "build PnyShot, the editor's picture" OFF)
if(PNY_SNAPSHOT)
    juce_add_console_app(PnyShot PRODUCT_NAME "PnyShot")
    target_sources(PnyShot PRIVATE tools/snapshot.cpp swtd-remote/SwtdRemote.cpp src/PluginProcessor.cpp src/PluginEditor.cpp src/StudioView.cpp src/PonyParts.cpp src/ui/Look.cpp src/ui/Render.cpp src/ui/P6Parts.cpp
        dsp/Engine.cpp dsp/Params.cpp dsp/Presets.cpp)
    target_include_directories(PnyShot PRIVATE dsp src swtd-remote)
    target_compile_definitions(PnyShot PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1
        JucePlugin_Build_Standalone=0)
    target_link_libraries(PnyShot PRIVATE PnyData juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()

# StandardTest (-DSWTD_STANDARD=ON): the plugin standard measured on the real plugin; and the plugin's card for D4WN (swtd-card.json)
include(common/tools/standard.cmake)
