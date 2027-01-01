# opdarkness: the game's shaders translated for deko3d by the console itself, without DXC nor any file made on a PC
# (src/opdarkness/shaders; docs/ultimate-rebase-plan.md, step 6): this base's XenosRecomp in the game (HLSL), the SDK's glslang
# with HLSL and SPIRV-Tools (REXGLUE_GLSLANG_HLSL), SPIRV-Cross (sources, tag vulkan-sdk-1.4.304.0), then the GLSL conversion and
# the passes of tools/deko3d_glsl.py and tools/deko3d_glsl_opt.py in C++; uam is plume's. From the 1.0.0 and ds2-nx.
# The PC tool, to compare each step with the scripts': od_chaine_deko3d (a target that is not built by default).

set(OD_SPIRV_CROSS_DIR "$ENV{HOME}/workspace/_tools/SPIRV-Cross" CACHE PATH "SPIRV-Cross sources (vulkan-sdk-1.4.304.0)")
set(OD_RPMALLOC_DIR "$ENV{HOME}/workspace/_tools/rpmalloc-1.4.5/rpmalloc" CACHE PATH "rpmalloc 1.4.5 sources")
set(_od_sh "${CMAKE_CURRENT_SOURCE_DIR}/src/opdarkness/shaders")
set(_od_xr "${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/reblue-XenosRecomp/XenosRecomp")
set(_od_preludes "${CMAKE_BINARY_DIR}/od_shader_chain")

add_library(od_spirv_cross STATIC EXCLUDE_FROM_ALL
    "${OD_SPIRV_CROSS_DIR}/spirv_cross.cpp"
    "${OD_SPIRV_CROSS_DIR}/spirv_parser.cpp"
    "${OD_SPIRV_CROSS_DIR}/spirv_cross_parsed_ir.cpp"
    "${OD_SPIRV_CROSS_DIR}/spirv_cfg.cpp"
    "${OD_SPIRV_CROSS_DIR}/spirv_glsl.cpp")
target_include_directories(od_spirv_cross PUBLIC "${OD_SPIRV_CROSS_DIR}")
target_compile_options(od_spirv_cross PRIVATE -w)

# shader_common.h, the HLSL prelude XenosRecomp puts before each shader, as a string in the program (in pieces: a compiler
# may refuse one string literal over 64 KB).
file(READ "${_od_xr}/shader_common.h" _od_text)
string(REPLACE "\r\n" "\n" _od_text "${_od_text}")
string(LENGTH "${_od_text}" _od_len)
set(_od_at 0)
set(_od_inc "")
while(_od_at LESS _od_len)
    string(SUBSTRING "${_od_text}" ${_od_at} 15000 _od_piece)
    string(APPEND _od_inc "R\"OD_PRELUDE(${_od_piece})OD_PRELUDE\"\n")
    math(EXPR _od_at "${_od_at} + 15000")
endwhile()
file(CONFIGURE OUTPUT "${_od_preludes}/od_renut_shader_common.inc" CONTENT "@_od_inc@" @ONLY)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_od_xr}/shader_common.h")
add_library(od_xenosrecomp_renut STATIC EXCLUDE_FROM_ALL "${_od_sh}/od_xenosrecomp_renut.cpp")
target_include_directories(od_xenosrecomp_renut PRIVATE "${_od_xr}" "${_od_preludes}" "${_od_sh}"
    "${REXSDK_DIR}/thirdparty/xxHash")
target_compile_definitions(od_xenosrecomp_renut PRIVATE RENUT_RECOMP=1)
target_compile_options(od_xenosrecomp_renut PRIVATE -fms-extensions -w)
target_link_libraries(od_xenosrecomp_renut PRIVATE fmt::fmt)

set(_od_chain_sources "${_od_sh}/od_chaine_deko3d.cpp" "${_od_sh}/od_deko3d_glsl.cpp" "${_od_sh}/od_switch_cpu.cpp"
    "${_od_sh}/od_alloc_fils.cpp" "${_od_sh}/od_passes_glsl.cpp" "${_od_sh}/od_prep_glslang.cpp"
    "${_od_sh}/od_conteneurs.cpp" "${_od_sh}/od_retouches.cpp" "${_od_sh}/od_motif.cpp" "${_od_sh}/od_passes_base.cpp"
    "${_od_sh}/od_paquet.cpp" "${_od_sh}/od_installation.cpp"
    # glslang's default limits (this glslang has them in StandAlone/, not as a library).
    "${REXSDK_DIR}/thirdparty/glslang/StandAlone/ResourceLimits.cpp")
set(_od_chain_includes "${_od_sh}" "${REXSDK_DIR}/thirdparty/glslang" "${REXSDK_DIR}/thirdparty/glslang/StandAlone"
    "${REXSDK_DIR}/thirdparty/spirv-tools/include" "${REXSDK_DIR}/thirdparty/xxHash")

if(REXGLUE_PLATFORM_SWITCH AND BANJO_RENUT_RENDERER)
    # In the game: a library of its own (its include folders and glslang's are not the game's), and what the game does with it at
    # the start and while it runs (od_shaders_console.cpp). uam is plume's: only the game's variants are compiled, by plume.
    # rpmalloc, with a cache for each thread: newlib's allocator has one lock (od_alloc_fils.cpp). devkitA64 lacks sys/mman.h and
    # sysconf, of which rpmalloc asks the page's size alone.
    enable_language(C)
    add_library(od_rpmalloc STATIC "${OD_RPMALLOC_DIR}/rpmalloc.c")
    target_include_directories(od_rpmalloc PRIVATE "${_od_sh}/compat_switch" PUBLIC "${OD_RPMALLOC_DIR}")
    target_compile_definitions(od_rpmalloc PRIVATE RPMALLOC_CONFIGURABLE=1 ENABLE_OVERRIDE=0 ENABLE_PRELOAD=0
        sysconf=od_rpmalloc_sysconf)
    target_compile_options(od_rpmalloc PRIVATE -w)
    add_library(od_shader_chain OBJECT ${_od_chain_sources})
    target_include_directories(od_shader_chain PRIVATE ${_od_chain_includes})
    target_link_libraries(od_shader_chain PUBLIC od_xenosrecomp_renut od_spirv_cross glslang SPIRV SPIRV-Tools-opt renut_zstd
        od_rpmalloc fmt::fmt rex::runtime)
    # The chain runs once, at the first launch: not in the link-time optimisation of the game's own code.
    target_compile_options(od_shader_chain PRIVATE -fno-lto)
    # Into the program without its include folders or definitions: all of the game would be compiled again for them.
    target_sources(renut PRIVATE $<TARGET_OBJECTS:od_shader_chain>)
    foreach(_od_lib od_xenosrecomp_renut od_spirv_cross glslang SPIRV SPIRV-Tools-opt od_rpmalloc)
        target_link_libraries(renut PRIVATE "$<LINK_ONLY:${_od_lib}>")
    endforeach()
    target_sources(banjo_renut_gpu PRIVATE "${_od_sh}/od_shaders_console.cpp" "${_od_sh}/od_recueil.cpp")
    # The pipelines of the plays so far (tools/opdarkness_recueil.py), built ahead when no pipeline_list_release.bin is beside the NRO.
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/src/renut_engine/gpu/render/pipeline.cpp" APPEND PROPERTY
        COMPILE_DEFINITIONS OD_RECUEIL=1)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/src/opdarkness/od_demarrage.cpp" APPEND PROPERTY
        COMPILE_DEFINITIONS OD_SHADERS_CONSOLE=1)
endif()

if(NOT REXGLUE_PLATFORM_SWITCH)
    if(NOT TARGET uamlib)
        add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/uam" "${CMAKE_BINARY_DIR}/uam-pc" EXCLUDE_FROM_ALL)
    endif()
    add_library(od_rpmalloc_pc STATIC EXCLUDE_FROM_ALL "${OD_RPMALLOC_DIR}/rpmalloc.c")
    target_include_directories(od_rpmalloc_pc PUBLIC "${OD_RPMALLOC_DIR}")
    target_compile_definitions(od_rpmalloc_pc PRIVATE RPMALLOC_CONFIGURABLE=1 ENABLE_OVERRIDE=0 ENABLE_PRELOAD=0)
    target_compile_options(od_rpmalloc_pc PRIVATE -w)
    add_executable(od_chaine_deko3d EXCLUDE_FROM_ALL "${_od_sh}/od_chaine_outil.cpp" ${_od_chain_sources})
    target_include_directories(od_chaine_deko3d PRIVATE ${_od_chain_includes} "${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/uam")
    target_compile_definitions(od_chaine_deko3d PRIVATE OD_CHAINE_OUTIL=1 OD_CHAINE_UAM=1 OD_ALLOC_FILS_FORCE=1)
    target_link_libraries(od_chaine_deko3d PRIVATE od_xenosrecomp_renut od_spirv_cross glslang SPIRV SPIRV-Tools-opt
        fmt::fmt uamlib od_rpmalloc_pc renut_zstd pthread rex::runtime)
endif()
