function(crystal_test NAME)
    cmake_parse_arguments(TEST "" "" "SOURCES;LIBRARIES;ARGUMENTS" ${ARGN})
    add_executable(${NAME} ${TEST_SOURCES} QuietFailures.cpp)
    target_link_libraries(${NAME} PRIVATE ${TEST_LIBRARIES})
    add_test(NAME ${NAME} COMMAND ${NAME} ${TEST_ARGUMENTS})
endfunction()

set(BROWSER_SAVES ${CMAKE_SOURCE_DIR}/Source/App/Screens/BrowserSaves.cpp)

crystal_test(ScreensTest SOURCES app/ScreensTest.cpp LIBRARIES ClockInput)
crystal_test(InputTest SOURCES app/InputTest.cpp LIBRARIES ClockInput)
crystal_test(PicturesTest SOURCES app/PicturesTest.cpp ${CMAKE_SOURCE_DIR}/Source/App/Golden/Pictures.cpp LIBRARIES Scene
    ARGUMENTS ${CMAKE_BINARY_DIR}/assets-scratch)
crystal_test(HostInputsTest SOURCES app/HostInputsTest.cpp LIBRARIES HostInputs)
crystal_test(PanelConfigTest SOURCES app/PanelConfigTest.cpp LIBRARIES HostInputs)
crystal_test(BrowserPadRepeatTest SOURCES app/BrowserPadRepeatTest.cpp LIBRARIES Scene)
crystal_test(BrowserSaveCursorTest SOURCES app/BrowserSaveCursorTest.cpp LIBRARIES Scene)
crystal_test(BrowserIconFileTest SOURCES app/BrowserIconFileTest.cpp LIBRARIES Scene ClockAssets)
crystal_test(BrowserSavesTest SOURCES app/BrowserSavesTest.cpp ${BROWSER_SAVES} LIBRARIES ClockAssets Scene)
crystal_test(BrowserDetailTest SOURCES app/BrowserDetailTest.cpp ${BROWSER_SAVES} LIBRARIES ClockAssets Scene)
crystal_test(AssetsTest SOURCES assets/AssetsTest.cpp LIBRARIES ClockAssets ClockStb Scene nlohmann_json::nlohmann_json
    ARGUMENTS ${CMAKE_BINARY_DIR}/assets-scratch)
crystal_test(DeviceTest SOURCES render/DeviceTest.cpp LIBRARIES ClockRender)
crystal_test(NativeRendererTest SOURCES render/NativeRendererTest.cpp LIBRARIES ClockRender Scene ARGUMENTS ${CLOCK_BIN_DIR}/shaders)
