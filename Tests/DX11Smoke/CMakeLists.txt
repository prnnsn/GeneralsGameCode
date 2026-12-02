# Standalone Windows SDK probe: no game libraries or legacy DX8 dependency.
cmake_minimum_required(VERSION 3.20)
project(GeneralsDX11Smoke LANGUAGES CXX)
if(NOT WIN32)
    message(FATAL_ERROR "DX11 smoke requires Windows and the D3D11 SDK")
endif()
set(wwvegas "${CMAKE_CURRENT_SOURCE_DIR}/../../Core/Libraries/Source/WWVegas")
add_executable(gfx_dx11_smoke
    smoke.cpp
    "${wwvegas}/WW3D2/RenderTexture.cpp"
    "${wwvegas}/WW3D2/Backend/DX11RenderTargets.cpp"
    "${wwvegas}/WW3D2/Backend/DX11SwapChain.cpp"
)
target_compile_features(gfx_dx11_smoke PRIVATE cxx_std_20)
target_compile_definitions(gfx_dx11_smoke PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
if(MSVC)
    target_compile_options(gfx_dx11_smoke PRIVATE /Zc:__cplusplus)
endif()
target_include_directories(gfx_dx11_smoke PRIVATE "${wwvegas}")
target_link_libraries(gfx_dx11_smoke PRIVATE d3d11 dxgi user32)
