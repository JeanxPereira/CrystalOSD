function(crystal_test NAME)
    cmake_parse_arguments(TEST "" "" "SOURCES;LIBRARIES;ARGUMENTS" ${ARGN})
    add_executable(${NAME} ${TEST_SOURCES} QuietFailures.cpp)
    target_link_libraries(${NAME} PRIVATE ${TEST_LIBRARIES})
    add_test(NAME ${NAME} COMMAND ${NAME} ${TEST_ARGUMENTS})
endfunction()

set(BROWSER_SAVES ${CMAKE_SOURCE_DIR}/Source/App/Screens/BrowserSaves.cpp)

crystal_test(HostInputsTest SOURCES app/HostInputsTest.cpp LIBRARIES HostInputs)
crystal_test(PanelConfigTest SOURCES app/PanelConfigTest.cpp LIBRARIES HostInputs)
crystal_test(OutputShapeTest SOURCES app/OutputShapeTest.cpp LIBRARIES HostInputs)
crystal_test(BrowserIconFileTest SOURCES app/BrowserIconFileTest.cpp LIBRARIES Scene ClockAssets)
crystal_test(BrowserSavesTest SOURCES app/BrowserSavesTest.cpp ${BROWSER_SAVES} LIBRARIES ClockAssets Scene)
crystal_test(AssetsTest SOURCES assets/AssetsTest.cpp LIBRARIES ClockAssets ClockStb Scene nlohmann_json::nlohmann_json
    ARGUMENTS ${CMAKE_BINARY_DIR}/assets-scratch)
crystal_test(VectorFontTest SOURCES scene/VectorFontTest.cpp LIBRARIES ClockAssets Scene
    ARGUMENTS ${CMAKE_SOURCE_DIR}/Resources ${CMAKE_SOURCE_DIR}/Fonts/TeXGyreHeros-Regular.otf)
crystal_test(DrawListTest SOURCES scene/DrawListTest.cpp LIBRARIES Scene)
crystal_test(InterpolateTest SOURCES scene/InterpolateTest.cpp LIBRARIES Scene)
add_test(NAME NoEeAddressTest COMMAND ${CMAKE_COMMAND} -DSOURCE=${CMAKE_SOURCE_DIR}/Source -P ${CMAKE_CURRENT_SOURCE_DIR}/NoEeAddress.cmake)
