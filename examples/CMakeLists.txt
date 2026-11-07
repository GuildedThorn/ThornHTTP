add_executable(fetch fetch.c)
target_link_libraries(fetch PRIVATE ThornHTTP::thornhttp)
thornhttp_set_warnings(fetch)

if(THORNHTTP_ENABLE_SANITIZERS)
    thornhttp_enable_sanitizers(fetch)
endif()
