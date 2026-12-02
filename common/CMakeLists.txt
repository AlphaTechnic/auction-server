add_library(common STATIC
  Hello.h
  Hello.cpp
)

# PUBLIC: common's own sources need this include path, and so does every target
# that links common, because their code includes common's headers.
target_include_directories(common PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

# PRIVATE: warnings apply to common's own sources and are not passed on to its users.
target_link_libraries(common PRIVATE project_warnings)
