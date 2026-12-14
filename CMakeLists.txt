cmake_minimum_required(VERSION 3.22)

# Runtime de C++ estático: el .exe funciona en cualquier Windows sin instalar nada extra.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(TAPDAW VERSION 0.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(JUCE)

juce_add_gui_app(TAPDAW
    PRODUCT_NAME "TAPDAW"
    COMPANY_NAME "TAPELAB"
    VERSION 0.2.0)

target_sources(TAPDAW PRIVATE Source/Main.cpp)

target_compile_definitions(TAPDAW PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_USE_MP3AUDIOFORMAT=1)

# El código fuente está en UTF-8 (tildes y eñes en los textos de la interfaz).
target_compile_options(TAPDAW PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)

target_link_libraries(TAPDAW PRIVATE
    juce::juce_audio_utils
    juce::juce_audio_formats
    juce::juce_audio_devices
    juce::juce_gui_basics
    juce::juce_recommended_config_flags)
