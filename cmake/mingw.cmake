# MinGW-w64 specific compiler and linker configurations

if(MINGW)
    message(STATUS "Configuring MinGW-w64 build settings")

    # Detect if this is 32-bit or 64-bit MinGW
    if(CMAKE_SIZEOF_VOID_P EQUAL 4)
        set(IS_MINGW32 TRUE)
        message(STATUS "MinGW-w64 32-bit (i686) detected")
    else()
        message(FATAL_ERROR "MinGW-w64 64-bit (x86_64) detected, but this project only supports 32-bit builds. Use the i686-w64-mingw32 toolchain.")
    endif()

    # Windows subsystem
    add_link_options(-mwindows)

    # Static linking of GCC runtime libraries
    # This embeds libgcc and libstdc++ into the executable to avoid DLL dependencies
    add_link_options(-static-libgcc -static-libstdc++)

    # Compatibility flags for legacy code
    add_compile_options(
        -fno-strict-aliasing        # Avoid type-punning issues with DX8/COM
        -msse2                      # GameMath uses SSE intrinsics; some i686 toolchains default to no SSE
    )

    # MSVC compatibility macros for MinGW
    # Note: MinGW already defines _cdecl and _stdcall correctly, so we only add __forceinline
    # The escaped syntax below expands to: -D__forceinline="inline __attribute__((always_inline))"
    # Escaping rules: \( \) = literal parentheses, \ (backslash-space) = space in definition
    add_compile_definitions(
        __forceinline=inline\ __attribute__\(\(always_inline\)\)
        __int64=long\ long
        _int64=long\ long
    )

    # Enable math constants in MinGW's <math.h>
    # MinGW provides M_PI, M_E, etc. in <math.h>, but only when -std=c++XX is NOT used (strict ANSI mode),
    # or when _USE_MATH_DEFINES is defined. Since we compile with -std=c++20, we need this define.
    # The header mingw.h (included via always.h) provides the missing constants (M_1_SQRTPI, M_SQRT_2 alias).
    add_compile_definitions(
        _USE_MATH_DEFINES
    )

    # Ensure proper calling conventions are defined
    # MinGW-w64 should define these, but verify they exist
    include(CheckCXXSymbolExists)
    check_cxx_symbol_exists(STDMETHODCALLTYPE "windows.h" HAVE_STDMETHODCALLTYPE)
    if(NOT HAVE_STDMETHODCALLTYPE)
        add_compile_definitions(
            STDMETHODCALLTYPE=__stdcall
            STDMETHODIMP=HRESULT\ __stdcall
        )
    endif()

    # Windows system libraries shared by both backends.
    link_libraries(
        comctl32    # Common controls
        dinput8     # DirectInput 8
        dxguid      # DirectInput GUID definitions
        dsound      # DirectSound
        gdi32       # GDI
        imm32       # Input Method Manager (IME)
        ole32       # COM runtime
        oleaut32    # COM automation
        user32      # User interface
        uuid        # COM GUIDs
        vfw32       # Video for Windows (AVIFile functions)
        winmm       # Multimedia (timeGetTime, etc.)
    )

    if(NOT RTS_DX11_NO_DX8_SDK)
        link_libraries(d3d8)
        # MinGW-w64 only provides the debug D3DX8 import library.
        if(NOT TARGET d3dx8)
            add_library(d3dx8 INTERFACE IMPORTED GLOBAL)
            set_target_properties(d3dx8 PROPERTIES INTERFACE_LINK_LIBRARIES "d3dx8d")
        endif()
    endif()

    message(STATUS "MinGW-w64 configuration complete")
endif()
