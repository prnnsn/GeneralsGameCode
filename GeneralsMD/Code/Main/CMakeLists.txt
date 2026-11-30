add_executable(z_generals WIN32)

# Use a binary name that doesn't conflict with original game.
if("${CMAKE_SYSTEM}" MATCHES "Windows")
    set_target_properties(z_generals PROPERTIES OUTPUT_NAME "generalszh${RTS_BUILD_OUTPUT_SUFFIX}")
else()
    set_target_properties(z_generals PROPERTIES OUTPUT_NAME "generalszh${RTS_BUILD_OUTPUT_SUFFIX}")
endif()

target_link_libraries(z_generals PRIVATE
    comctl32
    imm32
    vfw32
    winmm
    z_gameenginedevice
    zi_always
)

# TODO Originally referred to build host and user, replace with git info perhaps?
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/GeneratedVersion.h
"#pragma once

#define VERSION_LOCALBUILDNUM 0
#define VERSION_BUILDUSER \"\"
#define VERSION_BUILDLOC \"\"
"
)

# Based on original binary values for these variables.
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/BuildVersion.h
"#pragma once

#define VERSION_MAJOR 1
#define VERSION_MINOR 4
#define VERSION_BUILDNUM 601
"
)

if(MSVC)
    target_link_options(z_generals PRIVATE "/NODEFAULTLIB:libci.lib")
endif()

target_include_directories(z_generals PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_BINARY_DIR}
)

target_sources(z_generals PRIVATE
    WinMain.cpp
    WinMain.h
)

option(RTS_BUILD_DX11_STARTUP_CHECK "Enable the Zero Hour DX11 startup diagnostic" OFF)
if(RTS_BUILD_DX11_STARTUP_CHECK)
    if(NOT WIN32 OR IS_VS6_BUILD)
        message(FATAL_ERROR "The Zero Hour DX11 startup diagnostic requires a modern Windows toolchain")
    endif()
    set(ww3d "${CMAKE_SOURCE_DIR}/Core/Libraries/Source/WWVegas/WW3D2")
    target_sources(z_generals PRIVATE
        DX11StartupCheck.cpp
        DX11StartupCheck.h
        "${ww3d}/Backend/DX11Backend.cpp"
        "${ww3d}/Backend/DX11FixedFunctionProgram.cpp"
        "${ww3d}/Backend/DX11FixedFunctionStates.cpp"
        "${ww3d}/Backend/DX11ImmutableBuffer.cpp"
        "${ww3d}/Backend/DX11IndexedDraw.cpp"
        "${ww3d}/Backend/DX11InputLayout.cpp"
        "${ww3d}/Backend/DX11Render2D.cpp"
        "${ww3d}/Backend/DX11RenderTargets.cpp"
        "${ww3d}/Backend/DX11StreamingBuffer.cpp"
        "${ww3d}/Backend/DX11SwapChain.cpp"
        "${ww3d}/Backend/DX11Texture2D.cpp"
        "${ww3d}/Backend/DX11TextureLoadDevice.cpp"
        "${ww3d}/Backend/DX11W3DTexture.cpp"
    )
    target_compile_definitions(z_generals PRIVATE RTS_DX11_STARTUP_CHECK)
    target_link_libraries(z_generals PRIVATE d3d11 d3dcompiler dxgi)
endif()

# RC files optional for MinGW builds
# Icon: LoadIcon() handles missing resource gracefully (uses default system icon)
# Manifest: DPI awareness metadata (nice to have but not essential)
if(MSVC)
    # VS2005 and later adds default manifest, we need to turn it off to prevent conflict with custom manifest
    if(NOT IS_VS6_BUILD)
        target_link_options(z_generals PRIVATE
            "/MANIFEST:NO"
        )
    endif()

    target_sources(z_generals PRIVATE
        RTS.RC
    )
endif()

# Strip debug symbols to separate file for MinGW Release builds
# This creates generalszh${RTS_BUILD_OUTPUT_SUFFIX}.exe.debug (similar to MSVC .pdb files)
if(MINGW AND COMMAND add_debug_strip_target)
    add_debug_strip_target(z_generals)
endif()
