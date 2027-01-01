add_executable(FirmwareBoardTagTest
  FirmwareBoardTagTest.cpp
  ${REPO_ROOT}/src/network/FirmwareBoardTag.cpp
)

target_compile_definitions(FirmwareBoardTagTest PRIVATE FREEINK_DEVICE_EEGO_A4=1)
target_include_directories(FirmwareBoardTagTest PRIVATE ${REPO_ROOT}/src/network)

target_link_libraries(FirmwareBoardTagTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(FirmwareBoardTagTest)
