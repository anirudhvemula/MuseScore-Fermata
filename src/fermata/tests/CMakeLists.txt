cmake_minimum_required(VERSION 3.20)
project(fermata_analysis_tests LANGUAGES CXX)
enable_testing()
add_executable(fermata_analysis_tests
    audioanalysis_tests.cpp
    ../audioanalysis.cpp
    ../../../muse/framework/audio/common/visualizationbuffer.cpp
)
target_compile_features(fermata_analysis_tests PRIVATE cxx_std_17)
add_test(NAME fermata_analysis_tests COMMAND fermata_analysis_tests)
