FetchContent_Declare(
    dx8
    GIT_REPOSITORY https://github.com/TheSuperHackers/min-dx8-sdk.git
    GIT_TAG        7bddff8c01f5fb931c3cb73d4aa8e66d303d97bc
)

FetchContent_MakeAvailable(dx8)

# W3D still needs the SDK types. The legacy Bezier and input paths need the
# helper libraries, while only the DX8 renderer links the D3D8 import library.
add_library(rts_dx8_headers INTERFACE)
target_include_directories(rts_dx8_headers INTERFACE
    "$<TARGET_PROPERTY:d3d8lib,INTERFACE_INCLUDE_DIRECTORIES>"
)
target_compile_definitions(rts_dx8_headers INTERFACE
    "$<TARGET_PROPERTY:d3d8lib,INTERFACE_COMPILE_DEFINITIONS>"
)

add_library(rts_dx8_support INTERFACE)
target_link_libraries(rts_dx8_support INTERFACE
    rts_dx8_headers
    "$<FILTER:$<TARGET_PROPERTY:d3d8lib,INTERFACE_LINK_LIBRARIES>,EXCLUDE,^d3d8$>"
)
target_link_directories(rts_dx8_support INTERFACE
    "$<TARGET_PROPERTY:d3d8lib,INTERFACE_LINK_DIRECTORIES>"
)
target_link_options(rts_dx8_support INTERFACE
    "$<TARGET_PROPERTY:d3d8lib,INTERFACE_LINK_OPTIONS>"
)
