add_executable(LeoTodoTest
  LeoTodoTest.cpp
  LeoTrainTest.cpp
  LeoRoutineTest.cpp
  LeoSignTest.cpp
  LeoLinkTest.cpp
  LeoAppsTest.cpp
  LeoNotesTest.cpp
  LeoCalendarTest.cpp
  LeoUiTest.cpp
  ${REPO_ROOT}/lib/Leo/LeoTodo.cpp
  ${REPO_ROOT}/lib/Leo/LeoTrain.cpp
  ${REPO_ROOT}/lib/Leo/LeoRoutine.cpp
  ${REPO_ROOT}/lib/Leo/LeoSign.cpp
  ${REPO_ROOT}/lib/Leo/LeoLink.cpp
  ${REPO_ROOT}/lib/Leo/LeoApps.cpp
  ${REPO_ROOT}/lib/Leo/LeoNotes.cpp
  ${REPO_ROOT}/lib/Leo/LeoCalendar.cpp
  ${REPO_ROOT}/lib/Leo/LeoUi.cpp
)

target_include_directories(LeoTodoTest PRIVATE
  ${REPO_ROOT}/lib/Leo
)

target_link_libraries(LeoTodoTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(LeoTodoTest)

# Not a test: a small tool the server's differential test runs.
add_executable(LeoDump
  LeoDump.cpp
  ${REPO_ROOT}/lib/Leo/LeoTodo.cpp
  ${REPO_ROOT}/lib/Leo/LeoTrain.cpp
  ${REPO_ROOT}/lib/Leo/LeoRoutine.cpp
)
target_include_directories(LeoDump PRIVATE ${REPO_ROOT}/lib/Leo)
target_link_libraries(LeoDump PRIVATE crosspoint_test_common)
