add_executable(LeoStoreTest
  LeoStoreTest.cpp
  ${REPO_ROOT}/src/leo/LeoStore.cpp
  ${REPO_ROOT}/lib/Leo/LeoTodo.cpp
  ${REPO_ROOT}/lib/Leo/LeoTrain.cpp
  ${REPO_ROOT}/lib/Leo/LeoRoutine.cpp
)

target_include_directories(LeoStoreTest PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/stubs
  ${REPO_ROOT}/lib/Leo
  ${REPO_ROOT}/src/leo
)

target_link_libraries(LeoStoreTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(LeoStoreTest)
