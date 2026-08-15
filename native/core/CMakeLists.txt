cmake_minimum_required(VERSION 3.22.1)
project(audiophile_audio_core LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(AUDIO_CORE_SOURCES
    src/output_truth.cpp
    src/engine.cpp
    src/wav_decoder.cpp
    src/wav_decode_pump.cpp
    src/pcm_ring_buffer.cpp
    src/pcm_ring_renderer.cpp
    src/pcm_converter.cpp
    src/smoothed_gain.cpp
)

if(ANDROID)
    add_library(audio_core SHARED ${AUDIO_CORE_SOURCES} src/native_bridge.cpp)
    target_compile_options(audio_core PRIVATE -Wall -Wextra -Werror)
else()
    add_library(audio_core STATIC ${AUDIO_CORE_SOURCES})
    target_compile_options(audio_core PRIVATE -Wall -Wextra -Werror -pedantic)

    add_executable(audio_core_tests
        tests/test_main.cpp
        tests/test_wav_decoder.cpp
        tests/test_pcm_ring_buffer.cpp
    )
    target_link_libraries(audio_core_tests PRIVATE audio_core)
    target_compile_options(audio_core_tests PRIVATE -Wall -Wextra -Werror -pedantic)
endif()

target_include_directories(audio_core PUBLIC include)
