# Standalone Windows SDK probe: no game libraries or legacy DX8 dependency.
cmake_minimum_required(VERSION 3.20)
project(GeneralsDX11Smoke LANGUAGES CXX)
if(NOT WIN32)
    message(FATAL_ERROR "DX11 smoke requires Windows and the D3D11 SDK")
endif()
set(wwvegas "${CMAKE_CURRENT_SOURCE_DIR}/../../Core/Libraries/Source/WWVegas")
add_executable(gfx_dx11_smoke
    smoke.cpp
    RendererLifecycleSmoke.cpp
    "${wwvegas}/WW3D2/RenderTexture.cpp"
    "${wwvegas}/WW3D2/Backend/DX11Backend.cpp"
    "${wwvegas}/WW3D2/Backend/DX11FixedFunctionStates.cpp"
    "${wwvegas}/WW3D2/Backend/DX11RenderTargets.cpp"
    "${wwvegas}/WW3D2/Backend/DX11RendererLifecycle.cpp"
    "${wwvegas}/WW3D2/Backend/DX11RendererSamplers.cpp"
    "${wwvegas}/WW3D2/Backend/DX11RendererStates.cpp"
    "${wwvegas}/WW3D2/Backend/DX11SwapChain.cpp"
)
target_compile_features(gfx_dx11_smoke PRIVATE cxx_std_20)
target_compile_definitions(gfx_dx11_smoke PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
if(MSVC)
    target_compile_options(gfx_dx11_smoke PRIVATE /Zc:__cplusplus)
endif()
target_include_directories(gfx_dx11_smoke PRIVATE
    "${wwvegas}"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../Core/Libraries/Source/Lib/Include"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../Dependencies/Utility"
)
target_precompile_headers(gfx_dx11_smoke PRIVATE <Precompiled/precompiled.h> <Precompiled/BaseTypes.h>)
if(NOT TARGET deps_precompiled)
    add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../../Dependencies/Precompiled" precompiled)
endif()
target_link_libraries(gfx_dx11_smoke PRIVATE deps_precompiled d3d11 dxgi user32)
