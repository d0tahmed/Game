cmake_minimum_required(VERSION 3.22.1)
project(enginewright CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(enginewright SHARED
    jni_bridge.cpp
    audio_android.cpp
    game.cpp
    renderer.cpp
    assembly.cpp
    engine_spec.cpp
    mesh.cpp
    sim.cpp
    synth.cpp)

target_compile_options(enginewright PRIVATE
    -O3 -fno-math-errno -ffp-contract=fast -fvisibility=hidden -fno-rtti -Wall -Wno-unused-variable)
target_link_options(enginewright PRIVATE -Wl,--gc-sections -Wl,-z,max-page-size=16384)
target_link_libraries(enginewright GLESv3 aaudio log android)
