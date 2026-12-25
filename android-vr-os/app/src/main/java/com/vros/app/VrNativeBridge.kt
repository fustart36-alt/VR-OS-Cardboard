package com.vros.app

import android.app.Activity

/**
 * Puente JNI directo hacia el motor nativo C++ (OpenGL ES 2.0 + Google Cardboard SDK oficial).
 */
object VrNativeBridge {
    init {
        System.loadLibrary("GfxPluginCardboard")
        System.loadLibrary("vros_native")
    }

    const val ACTION_NONE = 0
    const val ACTION_SCAN_CARDBOARD_QR = 1
    const val ACTION_RECENTER_HEAD = 2
    const val ACTION_IPD_DECREASE = 3
    const val ACTION_IPD_INCREASE = 4
    const val ACTION_SCALE_DECREASE = 5
    const val ACTION_SCALE_INCREASE = 6
    const val ACTION_RESET_CALIBRATION = 7
    const val ACTION_SECTION_CHANGED = 8

    const val SECTION_HOME = 0
    const val SECTION_GAMES = 1
    const val SECTION_APPS = 2
    const val SECTION_VR_SETTINGS = 3

    external fun nativeOnCreate(activity: Activity): Long
    external fun nativeOnDestroy(handle: Long)
    external fun nativeOnSurfaceCreated(handle: Long)
    external fun nativeOnSurfaceChanged(handle: Long, width: Int, height: Int)
    external fun nativeOnDrawFrame(handle: Long): Int
    external fun nativeOnPause(handle: Long)
    external fun nativeOnResume(handle: Long)
    external fun nativeOnTrigger(handle: Long)
    external fun nativeOnBack(handle: Long)
    external fun nativeRecenter(handle: Long)
    external fun nativeScanCardboardQr(handle: Long)
    external fun nativeSetCalibration(handle: Long, ipdOffsetMm: Float, menuScale: Float)
    external fun nativeGetIpdOffsetMm(handle: Long): Float
    external fun nativeGetMenuScale(handle: Long): Float
    external fun nativeGetActiveSection(handle: Long): Int
    external fun nativeHasSavedQrProfile(handle: Long): Boolean
    external fun nativeSetHandLandmarks(handle: Long, points: FloatArray)
    external fun nativePollWebEvent(handle: Long): String?
    external fun nativeSetAppearance(handle: Long, fur: Int, chest: Int)
    external fun nativeSetTouchControls(handle: Long, jx: Float, jy: Float, buttons: Int, visible: Boolean)
    external fun nativeUploadTexture(
        handle: Long,
        slotId: Int,
        width: Int,
        height: Int,
        rgbaBytes: ByteArray
    )
}
