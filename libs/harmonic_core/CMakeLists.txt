add_library(harmonic_core STATIC
    src/ChordTheory.cpp
    src/ScaleCatalog.cpp
    src/VoiceLeading.cpp
    src/ModulationEngine.cpp
    src/PerformanceEngine.cpp
)

target_include_directories(harmonic_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_features(harmonic_core PUBLIC cxx_std_20)
target_compile_options(harmonic_core PRIVATE -Wall -Wextra -Wpedantic)

if(BUILD_TESTING)
    add_executable(harmonic_core_tests tests/HarmonicCoreTests.cpp)
    target_link_libraries(harmonic_core_tests PRIVATE harmonic_core)
    target_compile_options(harmonic_core_tests PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME harmonic_core_tests COMMAND harmonic_core_tests)
endif()
