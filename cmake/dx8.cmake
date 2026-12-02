FetchContent_Declare(
    dx8
    GIT_REPOSITORY https://github.com/TheSuperHackers/min-dx8-sdk.git
    GIT_TAG        7bddff8c01f5fb931c3cb73d4aa8e66d303d97bc
)

FetchContent_MakeAvailable(dx8)

# W3D still needs the SDK types and legacy Bezier needs D3DX8. The DX8
# backend links the D3D8 import library through its separate backend target.
add_library(rts_dx8_headers INTERFACE)
target_include_directories(rts_dx8_headers INTERFACE
    "$<TARGET_PROPERTY:d3d8lib,INTERFACE_INCLUDE_DIRECTORIES>"
)
target_compile_definitions(rts_dx8_headers INTERFACE
    "$<TARGET_PROPERTY:d3d8lib,INTERFACE_COMPILE_DEFINITIONS>"
)

add_library(rts_dx8_support INTERFACE)
target_link_libraries(rts_dx8_support INTERFACE rts_dx8_headers)
if(MSVC AND NOT IS_VS6_BUILD)
    # Pin only the static D3DX8 library. Providing its directory as a link
    # search path also shadows the Windows SDK's DirectInput libraries.
    target_link_libraries(rts_dx8_support INTERFACE
        "${dx8_SOURCE_DIR}/d3dx8.lib"
        "$<FILTER:$<TARGET_PROPERTY:d3d8lib,INTERFACE_LINK_LIBRARIES>,EXCLUDE,^(d3d8|d3dx8|dinput8|dxguid)$>"
    )
else()
    target_link_libraries(rts_dx8_support INTERFACE
        "$<FILTER:$<TARGET_PROPERTY:d3d8lib,INTERFACE_LINK_LIBRARIES>,EXCLUDE,^d3d8$>"
    )
    target_link_directories(rts_dx8_support INTERFACE
        "$<TARGET_PROPERTY:d3d8lib,INTERFACE_LINK_DIRECTORIES>"
    )
endif()
target_link_options(rts_dx8_support INTERFACE
    "$<TARGET_PROPERTY:d3d8lib,INTERFACE_LINK_OPTIONS>"
)
