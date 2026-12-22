cmake_minimum_required(VERSION 3.22)

# macOS: binario universal (Apple Silicon + Intel). Debe ir ANTES de project().
if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal binary" FORCE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS" FORCE)
endif()

project(EffectsRandom VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.15
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)

# Codigos AU: primera letra mayuscula y el resto minusculas. No cambiarlos nunca.
juce_add_plugin(EffectsRandom
    COMPANY_NAME                "JeyB"
    PRODUCT_NAME                "Effects Random"
    BUNDLE_ID                   "com.jeyb.effectsrandom"
    PLUGIN_MANUFACTURER_CODE    Jeyb
    PLUGIN_CODE                 Efrd
    FORMATS                     VST3 AU Standalone
    VST3_CATEGORIES             "Fx"
    AU_MAIN_TYPE                kAudioUnitType_Effect
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD     FALSE
)

juce_generate_juce_header(EffectsRandom)

# Coge solo todos los archivos de Source/: no hay que listarlos a mano.
file(GLOB_RECURSE EFFECTS_RANDOM_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/*.h")
target_sources(EffectsRandom PRIVATE ${EFFECTS_RANDOM_SOURCES})
target_include_directories(EffectsRandom PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Source")

if(MSVC)
    target_compile_options(EffectsRandom PRIVATE /utf-8)
endif()

# Fuentes (si faltan en Resources/, compila igual con la fuente del sistema)
set(FONT_SEMI  "${CMAKE_CURRENT_SOURCE_DIR}/Resources/Montserrat-SemiBold.ttf")
set(FONT_EXTRA "${CMAKE_CURRENT_SOURCE_DIR}/Resources/Montserrat-ExtraBoldItalic.ttf")
if(EXISTS "${FONT_SEMI}" AND EXISTS "${FONT_EXTRA}")
    juce_add_binary_data(EffectsRandom_Assets SOURCES "${FONT_SEMI}" "${FONT_EXTRA}")
    target_link_libraries(EffectsRandom PRIVATE EffectsRandom_Assets)
    target_compile_definitions(EffectsRandom PRIVATE HAS_EMBEDDED_MONTSERRAT=1)
else()
    target_compile_definitions(EffectsRandom PRIVATE HAS_EMBEDDED_MONTSERRAT=0)
endif()

target_compile_definitions(EffectsRandom PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_USE_FLAC=1
    JUCE_USE_MP3AUDIOFORMAT=1)

target_link_libraries(EffectsRandom
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
