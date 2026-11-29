# libmain.so for SDL3's SDLActivity: the recompiled game, the PC port's hooks and audio (cmake/bf2mc.cmake), the shader
# translator and texture decoder, and the Vulkan renderer. libSDL3 lives inside librexruntime.so, which the SDK builds.
cmake_minimum_required(VERSION 3.25)
project(bf2mc_app C CXX)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
get_filename_component(ROOT ${CMAKE_CURRENT_LIST_DIR}/../../../../.. ABSOLUTE)
set(BF2_APP_LIB_DIR ${CMAKE_LIBRARY_OUTPUT_DIRECTORY})
include(${ROOT}/cmake/bf2mc.cmake)
# the SDK sends its output to its own folder: Gradle packages what lands here
set_target_properties(rexruntime PROPERTIES LIBRARY_OUTPUT_DIRECTORY ${BF2_APP_LIB_DIR})

add_library(main SHARED app_main.cpp perf_hint.cpp vk_context.cpp vk_shaders.cpp vk_renderer.cpp vk_dispatch.cpp
    ${BF2_PORT}/native_gpu/textures.cpp ${BF2_PORT}/native_gpu/xenos_hlsl.cpp)
bf2mc_add_game(main)
target_include_directories(main PRIVATE ${CMAKE_CURRENT_LIST_DIR} ${ROOT}/third_party/rexglue-sdk/thirdparty/glslang)
target_compile_definitions(main PRIVATE ENABLE_HLSL)  # ShaderLang.h hides the HLSL options without it
# APIs newer than minSdk link weakly and are called behind __builtin_available (perf_hint.cpp); an unguarded call fails
set_source_files_properties(perf_hint.cpp PROPERTIES COMPILE_OPTIONS "-D__ANDROID_UNAVAILABLE_SYMBOLS_ARE_WEAK__;-Werror=unguarded-availability")
target_sources(main PRIVATE ${ROOT}/third_party/rexglue-sdk/thirdparty/glslang/StandAlone/ResourceLimits.cpp)
# Vulkan through function pointers (vk_dispatch.cpp): the system loader, or a custom driver through libadrenotools,
# whose hook libraries go into the APK next to libmain.so (packaged uncompressed: useLegacyPackaging)
target_compile_definitions(main PRIVATE VK_NO_PROTOTYPES VK_USE_PLATFORM_ANDROID_KHR)
add_subdirectory(${ROOT}/third_party/libadrenotools ${CMAKE_BINARY_DIR}/libadrenotools)
set_target_properties(main_hook file_redirect_hook gsl_alloc_hook hook_impl PROPERTIES LIBRARY_OUTPUT_DIRECTORY ${BF2_APP_LIB_DIR})
add_dependencies(main main_hook file_redirect_hook gsl_alloc_hook)  # loaded at run time, so built with main
target_link_libraries(main PRIVATE android adrenotools glslang SPIRV Vulkan::Headers)
target_link_options(main PRIVATE -rdynamic)
