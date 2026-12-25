package com.vros.app

import android.content.Context

/**
 * Persistencia local de la calibración fina de separación interpupilar (IPD) y escala 3D.
 * Los parámetros ópticos completos de las lentes (distorsión k1/k2, distancia lente-pantalla)
 * los guarda directamente el SDK oficial de Google Cardboard tras escanear el código QR.
 */
class VrPreferences(context: Context) {

    private val prefs = context.applicationContext.getSharedPreferences(
        PREFS_NAME,
        Context.MODE_PRIVATE
    )

    var ipdOffsetMm: Float
        get() = prefs.getFloat(KEY_IPD_OFFSET_MM, 0f).coerceIn(-10f, 10f)
        set(value) {
            prefs.edit().putFloat(KEY_IPD_OFFSET_MM, value.coerceIn(-10f, 10f)).apply()
        }

    var menuScale: Float
        get() = prefs.getFloat(KEY_MENU_SCALE, 1.0f).coerceIn(0.75f, 1.35f)
        set(value) {
            prefs.edit().putFloat(KEY_MENU_SCALE, value.coerceIn(0.75f, 1.35f)).apply()
        }

    var furColor: Int
        get() = prefs.getInt("fur_color", 0).coerceIn(0, 7)
        set(value) { prefs.edit().putInt("fur_color", value.coerceIn(0, 7)).apply() }

    var chestColor: Int
        get() = prefs.getInt("chest_color", 0).coerceIn(0, 7)
        set(value) { prefs.edit().putInt("chest_color", value.coerceIn(0, 7)).apply() }

    private companion object {
        const val PREFS_NAME = "vr_os_cardboard_prefs"
        const val KEY_IPD_OFFSET_MM = "ipd_offset_mm"
        const val KEY_MENU_SCALE = "menu_scale"
    }
}
