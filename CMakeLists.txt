cmake_minimum_required(VERSION 3.22)

# Defines from qpm: MOD_ID, MOD_VERSION, COMPILE_ID, EXTERN_DIR, NDK and toolchain.
include(${CMAKE_CURRENT_SOURCE_DIR}/qpm_defines.cmake)

option(QUEST "Build for quest" ON)

# Globals
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED 23)
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

set(SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/src)
set(INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/include)

add_compile_options(-frtti -fexceptions -fvisibility=hidden -fPIE -fPIC)

# Include. Include order matters!
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/utils.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/qpm.cmake)

if(${CMAKE_BUILD_TYPE} STREQUAL "RELEASE" OR ${CMAKE_BUILD_TYPE} STREQUAL "RelWithDebInfo" OR ${CMAKE_BUILD_TYPE} STREQUAL "MinSizeRel")
        # Better optimizations
        add_compile_options(-O3)

        # LTO
        set(CMAKE_INTERPROCEDURAL_OPTIMIZATION TRUE)
        add_compile_options(-flto)
endif()

if(${CMAKE_BUILD_TYPE} STREQUAL "DEBUG" OR ${CMAKE_BUILD_TYPE} STREQUAL "RelWithDebInfo")
        add_compile_options(-g)
endif()

# Targets
if(QUEST)
        include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/targets/quest.cmake)
endif()

# stop symbols leaking: libcurl.a is not compiled with -fPIC, so its symbols must be hidden
# when linking into the shared library.
add_link_options(-Wl,--exclude-libs,ALL)
project(${COMPILE_ID}
        VERSION ${MOD_VERSION})

# Post build (after project() so CMAKE_SYSTEM_NAME is known)
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/strip.cmake)

# qpm_defines.cmake is only available once qpm restore has run, so the mod id
# and version are added to the compile definitions here, after project().
add_compile_definitions(MOD_ID="${MOD_ID}")
add_compile_definitions(VERSION="${MOD_VERSION}")

# Set COMPILE_ID for qpm purposes
set(COMPILE_ID ${CMAKE_PROJECT_NAME})

# recursively get all src files
RECURSE_FILES(cpp_file_list ${SOURCE_DIR}/*.cpp)
RECURSE_FILES(c_file_list ${SOURCE_DIR}/*.c)

add_library(
        ${CMAKE_PROJECT_NAME}
        SHARED
        ${cpp_file_list}
        ${c_file_list}
)

# for inline hook
target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE -llog)

target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE ${INCLUDE_DIR})
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE ${SHARED_DIR})

# libcurl (HTTPS for YouTube) and rapidjson (JSON parsing) headers
target_include_directories(${CMAKE_PROJECT_NAME} SYSTEM PRIVATE ${EXTERN_DIR}/includes/libcurl/shared)
target_include_directories(${CMAKE_PROJECT_NAME} SYSTEM PRIVATE ${EXTERN_DIR}/includes/beatsaber-hook/shared/rapidjson/include)

# beatsaber-hook 9 ships its hooking library (flamingo) as a dependency, so the
# old inline-hook sources are only added when the headers are from beatsaber-hook 6.
set(BH_INLINE_HOOK_DIR ${EXTERN_DIR}/includes/beatsaber-hook/shared/inline-hook)
if(EXISTS ${BH_INLINE_HOOK_DIR})
        RECURSE_FILES(src_inline_hook_beatsaber_hook_local_extra_c ${BH_INLINE_HOOK_DIR}/*.c)
        RECURSE_FILES(src_inline_hook_beatsaber_hook_local_extra_cpp ${BH_INLINE_HOOK_DIR}/*.cpp)

        target_sources(${COMPILE_ID} PRIVATE ${src_inline_hook_beatsaber_hook_local_extra_c})
        target_sources(${COMPILE_ID} PRIVATE ${src_inline_hook_beatsaber_hook_local_extra_cpp})
endif()