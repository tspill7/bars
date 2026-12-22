add_executable(bars_tests test_main.cpp)
target_link_libraries(bars_tests PRIVATE barscore)
add_test(NAME bars_tests COMMAND bars_tests)
