add_executable(AuctionServer
  main.cpp
)

# PRIVATE: nothing links against an executable, so there is no one to propagate to.
target_link_libraries(AuctionServer PRIVATE common project_warnings)
