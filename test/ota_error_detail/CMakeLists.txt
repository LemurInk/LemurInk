find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(OTA_TEST_I18N_DIR "${CMAKE_CURRENT_BINARY_DIR}/i18n")
file(MAKE_DIRECTORY ${OTA_TEST_I18N_DIR})
execute_process(
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/scripts/gen_i18n.py ${REPO_ROOT}/lib/I18n/translations ${OTA_TEST_I18N_DIR}
  WORKING_DIRECTORY ${REPO_ROOT}
  RESULT_VARIABLE OTA_TEST_I18N_RESULT
)
if(NOT OTA_TEST_I18N_RESULT EQUAL 0)
  message(FATAL_ERROR "OTA test i18n generation failed")
endif()

add_executable(OtaErrorDetailTest OtaErrorDetailTest.cpp)

target_include_directories(OtaErrorDetailTest PRIVATE ${OTA_TEST_I18N_DIR} ${REPO_ROOT}/src/network)

target_link_libraries(OtaErrorDetailTest PRIVATE crosspoint_test_common GTest::gtest_main)

gtest_discover_tests(OtaErrorDetailTest)
