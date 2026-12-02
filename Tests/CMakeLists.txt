add_subdirectory(Google)

# This probe uses the production renderer and needs a desktop session.
if(RTS_BUILD_ZEROHOUR_DX11_EXPERIMENTAL OR RTS_BUILD_GENERALS_DX11_EXPERIMENTAL)
    set(lifecycle_game g)
    if(RTS_BUILD_ZEROHOUR_DX11_EXPERIMENTAL)
        set(lifecycle_game z)
    endif()

    add_executable(gfx_dx11_renderer_smoke EXCLUDE_FROM_ALL
        DX11Smoke/RendererLifecycleSmoke.cpp
        Google/Core/GoogleTestMain.cpp
    )
    target_link_libraries(gfx_dx11_renderer_smoke PRIVATE
        ${lifecycle_game}_gameenginedevice
        ${lifecycle_game}_wwaudio
        ${lifecycle_game}i_always
        GTest::gtest
        comctl32
        imm32
        vfw32
        winmm
    )
endif()
