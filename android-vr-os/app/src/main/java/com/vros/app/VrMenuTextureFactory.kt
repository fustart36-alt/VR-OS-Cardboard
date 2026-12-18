package com.vros.app

import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.graphics.Typeface
import java.nio.ByteBuffer
import kotlin.math.roundToInt

/**
 * Genera texturas RGBA nítidas mediante Android Canvas para el menú flotante 3D de OpenGL ES.
 * De esta manera cada panel y botón flotante dentro de la habitación 3D muestra tipografía clara en español.
 */
object VrMenuTextureFactory {

    // Debe coincidir con enum TextureSlot en vr_home_room_scene.h
    private const val SLOT_HEADER = 0
    private const val SLOT_BTN_HOME = 1
    private const val SLOT_BTN_GAMES = 2
    private const val SLOT_BTN_APPS = 3
    private const val SLOT_BTN_VR_SETTINGS = 4
    private const val SLOT_BTN_RECENTER = 5
    private const val SLOT_BTN_SCAN_QR = 6
    private const val SLOT_INFO_CARD = 7
    private const val SLOT_ACTION_LEFT = 8
    private const val SLOT_ACTION_RIGHT = 9
    private const val SLOT_ACTION_SCALE_MINUS = 10
    private const val SLOT_ACTION_SCALE_PLUS = 11
    private const val SLOT_ACTION_RESET = 12

    fun uploadAllTextures(
        nativeHandle: Long,
        activeSection: Int,
        ipdOffsetMm: Float,
        menuScale: Float,
        hasSavedQrProfile: Boolean,
        hasGyroscope: Boolean
    ) {
        uploadHeader(nativeHandle, hasSavedQrProfile, hasGyroscope)
        uploadButton(nativeHandle, SLOT_BTN_HOME, "Inicio", "Sala 3D", activeSection == VrNativeBridge.SECTION_HOME)
        uploadButton(nativeHandle, SLOT_BTN_GAMES, "Juegos", "Experiencias VR", activeSection == VrNativeBridge.SECTION_GAMES)
        uploadButton(nativeHandle, SLOT_BTN_APPS, "Aplicaciones", "Módulos VR", activeSection == VrNativeBridge.SECTION_APPS)
        uploadButton(nativeHandle, SLOT_BTN_VR_SETTINGS, "Ajustes VR", "Lentes e IPD", activeSection == VrNativeBridge.SECTION_VR_SETTINGS)
        uploadButton(nativeHandle, SLOT_BTN_RECENTER, "Centrar vista", "Alinear cámara", false)
        uploadButton(nativeHandle, SLOT_BTN_SCAN_QR, "Escanear QR", "Perfil Cardboard", false)

        uploadContextualWing(
            nativeHandle = nativeHandle,
            activeSection = activeSection,
            ipdOffsetMm = ipdOffsetMm,
            menuScale = menuScale,
            hasSavedQrProfile = hasSavedQrProfile,
            hasGyroscope = hasGyroscope
        )
    }

    fun uploadContextualWing(
        nativeHandle: Long,
        activeSection: Int,
        ipdOffsetMm: Float,
        menuScale: Float,
        hasSavedQrProfile: Boolean,
        hasGyroscope: Boolean
    ) {
        val (title, lines) = when (activeSection) {
            VrNativeBridge.SECTION_GAMES -> Pair(
                "Biblioteca de juegos VR",
                listOf(
                    "Arquitectura lista para escenas",
                    "nativas (vros::VrExperience).",
                    "",
                    "Mirá el botón inferior para",
                    "activar/ocultar el objetivo 3D",
                    "y probar el seguimiento 360°."
                )
            )
            VrNativeBridge.SECTION_APPS -> Pair(
                "Aplicaciones VR",
                listOf(
                    "Espacio preparado para integrar",
                    "reproductor 360° y utilidades",
                    "nativas OpenGL ES en próximas",
                    "versiones de VR OS."
                )
            )
            VrNativeBridge.SECTION_VR_SETTINGS -> {
                val ipdSign = if (ipdOffsetMm >= 0f) "+" else ""
                val profileText = if (hasSavedQrProfile) "QR personalizado" else "Cardboard V1 base"
                Pair(
                    "Calibración de lentes y vista",
                    listOf(
                        "Perfil óptico: $profileText",
                        "Ajuste IPD: $ipdSign${ipdOffsetMm.roundToInt()} mm",
                        "Escala menú 3D: ${(menuScale * 100f).roundToInt()}%",
                        "Giroscopio: ${if (hasGyroscope) "Activo" else "No detectado"}"
                    )
                )
            }
            else -> Pair(
                "VR OS · Habitación 3D",
                listOf(
                    "Girá la cabeza 360° para ver",
                    "toda la sala estereoscópica.",
                    "",
                    "Mantené la mirada 1.1s sobre",
                    "un botón o usá el disparador",
                    "/ mando Bluetooth para elegir."
                )
            )
        }

        uploadInfoCard(nativeHandle, SLOT_INFO_CARD, title, lines)

        if (activeSection == VrNativeBridge.SECTION_VR_SETTINGS) {
            uploadButton(nativeHandle, SLOT_ACTION_LEFT, "IPD -1 mm", "Más cerca", false)
            uploadButton(nativeHandle, SLOT_ACTION_RIGHT, "IPD +1 mm", "Más lejos", false)
            uploadButton(nativeHandle, SLOT_ACTION_SCALE_MINUS, "Menú -", "Más chico", false)
            uploadButton(nativeHandle, SLOT_ACTION_SCALE_PLUS, "Menú +", "Más grande", false)
            uploadButton(nativeHandle, SLOT_ACTION_RESET, "Restablecer ajustes", "IPD 0 mm · 100%", false)
        } else if (activeSection == VrNativeBridge.SECTION_GAMES) {
            uploadButton(nativeHandle, SLOT_ACTION_RESET, "Probar objetivo 3D", "Activar / ocultar", true)
        }
    }

    private fun uploadHeader(nativeHandle: Long, hasSavedQrProfile: Boolean, hasGyroscope: Boolean) {
        val width = 1024
        val height = 220
        val bmp = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888)
        val canvas = Canvas(bmp)

        drawCardBase(canvas, width, height, highlight = false, borderColor = Color.rgb(34, 211, 238))

        val titlePaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
            color = Color.rgb(34, 211, 238)
            textSize = 66f
            typeface = Typeface.create(Typeface.SANS_SERIF, Typeface.BOLD)
        }
        val subPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
            color = Color.rgb(186, 204, 224)
            textSize = 34f
            typeface = Typeface.create(Typeface.SANS_SERIF, Typeface.NORMAL)
        }

        val profile = if (hasSavedQrProfile) "Lentes QR activos" else "Perfil Cardboard V1"
        val sensor = if (hasGyroscope) "Sensores 3DOF activos" else "Sin giroscopio físico"

        canvas.drawText("VR OS 0.2 · Google Cardboard", 48f, 102f, titlePaint)
        canvas.drawText("$profile  ·  $sensor", 48f, 166f, subPaint)

        uploadBitmap(nativeHandle, SLOT_HEADER, bmp)
    }

    private fun uploadButton(
        nativeHandle: Long,
        slot: Int,
        title: String,
        subtitle: String,
        selected: Boolean
    ) {
        val width = 512
        val height = 220
        val bmp = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888)
        val canvas = Canvas(bmp)

        val border = if (selected) Color.rgb(34, 211, 238) else Color.rgb(42, 66, 105)
        drawCardBase(canvas, width, height, highlight = selected, borderColor = border)

        val titlePaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
            color = if (selected) Color.rgb(103, 232, 249) else Color.rgb(241, 245, 249)
            textSize = 52f
            typeface = Typeface.create(Typeface.SANS_SERIF, Typeface.BOLD)
            textAlign = Paint.Align.CENTER
        }
        val subPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
            color = Color.rgb(148, 163, 184)
            textSize = 32f
            typeface = Typeface.create(Typeface.SANS_SERIF, Typeface.NORMAL)
            textAlign = Paint.Align.CENTER
        }

        canvas.drawText(title, width * 0.5f, 104f, titlePaint)
        canvas.drawText(subtitle, width * 0.5f, 162f, subPaint)

        uploadBitmap(nativeHandle, slot, bmp)
    }

    private fun uploadInfoCard(
        nativeHandle: Long,
        slot: Int,
        title: String,
        lines: List<String>
    ) {
        val width = 768
        val height = 460
        val bmp = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888)
        val canvas = Canvas(bmp)

        drawCardBase(canvas, width, height, highlight = false, borderColor = Color.rgb(42, 66, 105))

        val titlePaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
            color = Color.rgb(34, 211, 238)
            textSize = 44f
            typeface = Typeface.create(Typeface.SANS_SERIF, Typeface.BOLD)
        }
        val bodyPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
            color = Color.rgb(226, 232, 240)
            textSize = 34f
            typeface = Typeface.create(Typeface.SANS_SERIF, Typeface.NORMAL)
        }

        canvas.drawText(title, 44f, 82f, titlePaint)

        var y = 148f
        for (line in lines) {
            if (line.isNotEmpty()) {
                canvas.drawText(line, 44f, y, bodyPaint)
            }
            y += 48f
        }

        uploadBitmap(nativeHandle, slot, bmp)
    }

    private fun drawCardBase(
        canvas: Canvas,
        width: Int,
        height: Int,
        highlight: Boolean,
        borderColor: Int
    ) {
        canvas.drawColor(Color.TRANSPARENT)
        val rect = RectF(8f, 8f, width - 8f, height - 8f)

        val bgPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
            style = Paint.Style.FILL
            color = if (highlight) Color.argb(242, 20, 38, 68) else Color.argb(235, 11, 18, 34)
        }
        canvas.drawRoundRect(rect, 28f, 28f, bgPaint)

        val strokePaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
            style = Paint.Style.STROKE
            strokeWidth = if (highlight) 8f else 5f
            color = borderColor
        }
        canvas.drawRoundRect(rect, 28f, 28f, strokePaint)
    }

    private fun uploadBitmap(nativeHandle: Long, slot: Int, bitmap: Bitmap) {
        val byteCount = bitmap.byteCount
        val buffer = ByteBuffer.allocate(byteCount)
        bitmap.copyPixelsToBuffer(buffer)
        VrNativeBridge.nativeUploadTexture(
            handle = nativeHandle,
            slotId = slot,
            width = bitmap.width,
            height = bitmap.height,
            rgbaBytes = buffer.array()
        )
        bitmap.recycle()
    }
}
