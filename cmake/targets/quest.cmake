include_guard()

include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/targets/android-ndk.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/qpm.cmake)

add_compile_definitions(QUEST)
# Unity and codegen defines (UNITY_6, HAS_CODEGEN) come from extern.cmake (qpm).