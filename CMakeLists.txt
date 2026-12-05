cmake_minimum_required(VERSION 3.22)
project(PhaseLock VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 9.0.6
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

# The two codes make the plugin ID: changing them orphans PhaseLock in saved projects.
juce_add_plugin(PhaseLock
    COMPANY_NAME "AudioLiveLooper"
    PLUGIN_MANUFACTURER_CODE Lvlp
    PLUGIN_CODE Phlk
    PRODUCT_NAME "FIR"
    FORMATS VST3 AU
    VST3_CATEGORIES Fx Tools)

set(HOST_DEFS JUCE_PLUGINHOST_VST3=1 JUCE_PLUGINHOST_AU=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)

target_sources(PhaseLock PRIVATE src/Plugin.cpp)
target_compile_definitions(PhaseLock PUBLIC ${HOST_DEFS} JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(PhaseLock
    PRIVATE juce::juce_audio_processors juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# Scans one plugin file in its own process, so a plugin that crashes while scanning can't take the DAW down.
juce_add_console_app(PhaseLockScanner PRODUCT_NAME "FIRScanner")
set_target_properties(PhaseLockScanner PROPERTIES OUTPUT_NAME FIRScanner)
target_sources(PhaseLockScanner PRIVATE scanner/Scanner.cpp)
target_compile_definitions(PhaseLockScanner PRIVATE ${HOST_DEFS})
target_link_libraries(PhaseLockScanner
    PRIVATE juce::juce_audio_processors
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# The scanner ships next to the plugin binary inside each bundle (the plugin looks for it there).
foreach(fmt VST3 AU)
    if(TARGET PhaseLock_${fmt})
        add_dependencies(PhaseLock_${fmt} PhaseLockScanner)
        add_custom_command(TARGET PhaseLock_${fmt} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:PhaseLockScanner> $<TARGET_FILE_DIR:PhaseLock_${fmt}>)
    endif()
endforeach()

if(MSVC)
    target_compile_options(PhaseLock PRIVATE /utf-8)
    target_compile_options(PhaseLockScanner PRIVATE /utf-8)
endif()

enable_testing()
add_executable(dsp_test tests/dsp_test.cpp)
add_test(NAME dsp_test COMMAND dsp_test)

# Offline end-to-end run against a real plugin (manual: needs installed plugins).
juce_add_console_app(phaselock_real PRODUCT_NAME "phaselock_real")
target_sources(phaselock_real PRIVATE tests/real_test.cpp)
target_compile_definitions(phaselock_real PRIVATE ${HOST_DEFS} JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(phaselock_real PRIVATE juce::juce_audio_processors PUBLIC juce::juce_recommended_config_flags)

# README screenshots of the real editor (manual: needs OTT and kHs 3-Band EQ installed).
juce_add_console_app(phaselock_shots PRODUCT_NAME "phaselock_shots")
target_sources(phaselock_shots PRIVATE tests/shots.cpp)
target_compile_definitions(phaselock_shots PRIVATE ${HOST_DEFS} JUCE_MODAL_LOOPS_PERMITTED=1 JucePlugin_Name="FIR")
target_link_libraries(phaselock_shots PRIVATE juce::juce_audio_utils juce::juce_dsp PUBLIC juce::juce_recommended_config_flags)
if(MSVC)
    target_compile_options(phaselock_shots PRIVATE /utf-8)
endif()
