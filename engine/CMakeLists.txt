# The Betongeist audio engine. Plain C++17, no JUCE, no plugin code.
# Later plugins can reuse this folder (the three-chip room, the Wasp-style filter, the pitch-counting static).

add_library(betongeist_engine STATIC
    src/Engine.cpp
    src/Resampling.cpp
)

target_include_directories(betongeist_engine PUBLIC include)
target_compile_features(betongeist_engine PUBLIC cxx_std_17)

if(BETONGEIST_BUILD_TESTS)
    add_executable(betongeist_engine_test tests/engine_test.cpp)
    target_link_libraries(betongeist_engine_test PRIVATE betongeist_engine)
    add_test(NAME engine COMMAND betongeist_engine_test)
endif()
