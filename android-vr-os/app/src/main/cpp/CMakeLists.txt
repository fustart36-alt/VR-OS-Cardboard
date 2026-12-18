cmake_minimum_required(VERSION 3.22.1)
project("vros_native" LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Librería compartida oficial del Google Cardboard SDK (extraída de cardboard-sdk.aar)
set(CARDBOARD_LIB_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../libraries")

add_library(cardboard_sdk SHARED IMPORTED)
set_target_properties(
    cardboard_sdk PROPERTIES
    IMPORTED_LOCATION "${CARDBOARD_LIB_DIR}/jni/${ANDROID_ABI}/libGfxPluginCardboard.so"
)

add_library(
    vros_native
    SHARED
    core/vr_math.h
    core/vr_scene.h
    scene/vr_home_room_scene.h
    scene/vr_home_room_scene.cc
    engine/cardboard_vr_engine.h
    engine/cardboard_vr_engine.cc
    jni/vros_jni.cc
)

target_include_directories(
    vros_native
    PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CARDBOARD_LIB_DIR}/include"
)

find_library(log-lib log)
find_library(android-lib android)
find_library(gles2-lib GLESv2)
find_library(egl-lib EGL)

target_link_libraries(
    vros_native
    cardboard_sdk
    ${gles2-lib}
    ${egl-lib}
    ${android-lib}
    ${log-lib}
    m
)
