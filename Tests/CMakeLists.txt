add_subdirectory(Google)

# This probe uses the production renderer and needs a desktop session.
if(RTS_BUILD_ZEROHOUR)
    add_executable(gfx_dx11_renderer_smoke EXCLUDE_FROM_ALL
        DX11Smoke/RendererLifecycleSmoke.cpp
        Google/Core/GoogleTestMain.cpp
    )
    target_link_libraries(gfx_dx11_renderer_smoke PRIVATE
        z_gameenginedevice
        z_wwaudio
        zi_always
        GTest::gtest
        comctl32
        imm32
        vfw32
        winmm
    )
endif()
