cmake_minimum_required(VERSION 3.20)
project(GeneralsDX11BufferSmoke LANGUAGES CXX)

if(NOT WIN32)
    message(FATAL_ERROR "DX11 buffer smoke requires Windows and the D3D11 SDK")
endif()

set(wwvegas "${CMAKE_CURRENT_SOURCE_DIR}/../../Core/Libraries/Source/WWVegas")
add_executable(gfx_dx11_buffer_smoke
    smoke.cpp
    IndexedDrawSmoke.cpp
    ResourceRecoverySmoke.cpp
    TextureUploadSmoke.cpp
    TextureStorageSmoke.cpp
    "${wwvegas}/WW3D2/RenderTexture.cpp"
    "${wwvegas}/WW3D2/SpatialDDS.cpp"
    "${wwvegas}/WW3D2/Backend/DX11FixedFunctionProgram.cpp"
    "${wwvegas}/WW3D2/Backend/DX11FixedFunctionStates.cpp"
    "${wwvegas}/WW3D2/Backend/DX11ImmutableBuffer.cpp"
    "${wwvegas}/WW3D2/Backend/DX11IndexedDraw.cpp"
    "${wwvegas}/WW3D2/Backend/DX11Texture2D.cpp"
    "${wwvegas}/WW3D2/Backend/DX11TextureSubresources.cpp"
    "${wwvegas}/WW3D2/Backend/DX11InputLayout.cpp"
    "${wwvegas}/WW3D2/Backend/DX11RenderTargets.cpp"
    "${wwvegas}/WW3D2/Backend/DX11RewritableBuffer.cpp"
    "${wwvegas}/WW3D2/Backend/DX11SurfaceReadback.cpp"
    "${wwvegas}/WW3D2/Backend/DX11StreamingBuffer.cpp"
)
target_compile_features(gfx_dx11_buffer_smoke PRIVATE cxx_std_17)
target_compile_definitions(gfx_dx11_buffer_smoke PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_include_directories(gfx_dx11_buffer_smoke PRIVATE "${wwvegas}")
target_link_libraries(gfx_dx11_buffer_smoke PRIVATE d3d11 d3dcompiler)
