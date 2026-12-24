# Not a test: draws Leo's screens to bitmaps with the reader's fonts.
add_executable(LeoPreview
  LeoPreview.cpp
  ${REPO_ROOT}/lib/Leo/LeoUi.cpp
  ${REPO_ROOT}/lib/Leo/LeoTodo.cpp
  ${REPO_ROOT}/lib/Leo/LeoNotes.cpp
  ${REPO_ROOT}/lib/EpdFont/EpdFont.cpp
  ${REPO_ROOT}/lib/Utf8/Utf8.cpp
)
target_include_directories(LeoPreview PRIVATE
  ${REPO_ROOT}/lib/Leo
  ${REPO_ROOT}/lib/EpdFont
  ${REPO_ROOT}/lib/Utf8
)
