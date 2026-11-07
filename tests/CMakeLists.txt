# test_request exercises internal helpers (request serialisation and the
# growable buffer). Those symbols are intentionally hidden in shared builds, so
# that test is linked against a private static copy of the library instead of
# the shared object.
if(BUILD_SHARED_LIBS)
    set(_thornhttp_internal_sources "")
    foreach(source IN LISTS THORNHTTP_SOURCES)
        list(APPEND _thornhttp_internal_sources "${PROJECT_SOURCE_DIR}/${source}")
    endforeach()

    add_library(thornhttp_test_internal STATIC ${_thornhttp_internal_sources})
    target_compile_features(thornhttp_test_internal PUBLIC c_std_99)
    set_target_properties(thornhttp_test_internal PROPERTIES
        C_STANDARD 99
        C_STANDARD_REQUIRED YES
        C_EXTENSIONS NO
    )
    target_include_directories(thornhttp_test_internal PUBLIC
        "${PROJECT_SOURCE_DIR}/include"
        "${THORNHTTP_GENERATED_INCLUDE_DIR}"
        "${PROJECT_SOURCE_DIR}/src"
    )
    target_link_libraries(thornhttp_test_internal PUBLIC Thorn::thorn)
    target_compile_definitions(thornhttp_test_internal PUBLIC THORNHTTP_STATIC_DEFINE)
    if(WIN32)
        target_link_libraries(thornhttp_test_internal PUBLIC ws2_32)
    endif()
    thornhttp_set_warnings(thornhttp_test_internal)
    if(THORNHTTP_ENABLE_SANITIZERS)
        thornhttp_enable_sanitizers(thornhttp_test_internal)
    endif()

    set(_thornhttp_internal_target thornhttp_test_internal)
else()
    set(_thornhttp_internal_target ThornHTTP::thornhttp)
endif()

function(thornhttp_add_test name)
    add_executable(${name} ${ARGN})
    target_link_libraries(${name} PRIVATE ThornHTTP::thornhttp)
    target_include_directories(${name} PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}"
        "${CMAKE_CURRENT_SOURCE_DIR}/../src"
    )
    thornhttp_set_warnings(${name})
    if(THORNHTTP_ENABLE_SANITIZERS)
        thornhttp_enable_sanitizers(${name})
    endif()
    add_test(NAME ${name} COMMAND ${name})
endfunction()

thornhttp_add_test(test_url test_url.c)
thornhttp_add_test(test_headers test_headers.c)
thornhttp_add_test(test_parser test_parser.c)
thornhttp_add_test(test_version test_version.c)
thornhttp_add_test(test_client test_client.c)

# Linked last so its private target is available.
add_executable(test_request test_request.c)
target_link_libraries(test_request PRIVATE ${_thornhttp_internal_target})
target_include_directories(test_request PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/../src"
)
thornhttp_set_warnings(test_request)
if(THORNHTTP_ENABLE_SANITIZERS)
    thornhttp_enable_sanitizers(test_request)
endif()
add_test(NAME test_request COMMAND test_request)
