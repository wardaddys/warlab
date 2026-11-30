set(WL_TESTS
    tst_core
)

foreach(t ${WL_TESTS})
    qt_add_executable(${t} ${t}.cpp)
    target_link_libraries(${t} PRIVATE warlab-core Qt6::Test Qt6::Core)
    target_compile_definitions(${t} PRIVATE
        WL_FIXTURES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
    add_test(NAME ${t} COMMAND ${t})
endforeach()
