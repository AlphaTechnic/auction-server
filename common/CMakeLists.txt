add_library(common STATIC
  Hello.h
  Hello.cpp
)

# PUBLIC: common's own sources need this include path, and so does every target
# that links common, because their code includes common's headers.
target_include_directories(common PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
