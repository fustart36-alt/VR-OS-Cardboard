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
    private const val SLOT_MENU_BACK = 14
    private const val SLOT_HANDLE = 15
    private const val SLOT_CHESS_BAR = 16
    private const val SLOT_CS_WHITE = 17
    private const val SLOT_CS_BLACK = 18
    private const val SLOT_CS_RANDOM = 19
    private const val SLOT_CS_EASY = 20
    private const val SLOT_CS_MEDIUM = 21
    private const val SLOT_CS_HARD = 22
    private const val SLOT_CS_PLAY = 23
    private const val SLOT_CS_EXIT = 24
    private const val SLOT_CS_YOUR_TURN = 25
    private const val SLOT_CS_THINKING = 26
    private const val SLOT_CS_CHECK = 27
    private const val SLOT_CS_WIN = 28
    private const val SLOT_CS_LOSE = 29
    private const val SLOT_CS_DRAW = 30
    private const val SLOT_HOME_BANNER = 31

    fun uploadAllTextures(
        nativeHandle: Long,
        activeSection: Int,
        ipdOffsetMm: Float,
        menuScale: Float,
        hasSavedQrProfile: Boolean,
        hasGyroscope: Boolean
    ) {
        uploadNav(nativeHandle, SLOT_BTN_HOME, "Inicio", "Sala 3D")
        uploadNav(nativeHandle, SLOT_BTN_GAMES, "Juegos", "Experiencias VR")
        uploadNav(nativeHandle, SLOT_BTN_APPS, "Aplicaciones", "Módulos VR")
        uploadNav(nativeHandle, SLOT_BTN_VR_SETTINGS, "Ajustes VR", "Lentes e IPD")
        uploadBar(nativeHandle, SLOT_BTN_RECENTER, "Centrar vista", "Alinear la cámara al frente")
        uploadBar(nativeHandle, SLOT_BTN_SCAN_QR, "Escanear QR",
            if (hasSavedQrProfile) "Perfil QR guardado" else "Cargar perfil Cardboard")
        uploadTile(nativeHandle, SLOT_HEADER, 0, "Tiro al blanco")
        uploadBar(nativeHandle, SLOT_INFO_CARD, "Próximamente", "Reproductor 360° y utilidades VR")
        uploadSettingsBars(nativeHandle, ipdOffsetMm, menuScale)
        uploadPanelBack(nativeHandle)
        uploadHandle(nativeHandle)
        uploadChessTextures(nativeHandle)
        uploadHomeBanner(nativeHandle)
        uploadTile(nativeHandle, 35, 2, "Google")
        uploadTile(nativeHandle, 36, 3, "YouTube")
        uploadTile(nativeHandle, 37, 4, "Mono VR")
        uploadLobbyScreen(nativeHandle, lobPage, lobHover, lobCode, lobMsg)
        uploadLobbyKeys(nativeHandle)
        uploadCustomScreen(nativeHandle, cusFur, cusChest, cusHover)
    }

    private var cusFur = 0
    private var cusChest = 0
    private var cusHover = -1

    // Consola de personalizacion (1024x512). Rectangulos iguales a CusTarget() del motor.
    fun uploadCustomScreen(nativeHandle: Long, fur: Int, chest: Int, hover: Int) {
        cusFur = fur; cusChest = chest; cusHover = hover
        val w = 1024
        val h = 512
        val bmp = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888)
        val c = Canvas(bmp)
        val amber = Color.rgb(255, 189, 107)
        val bold = Typeface.create(Typeface.SANS_SERIF, Typeface.BOLD)
        c.drawColor(Color.rgb(9, 11, 15))
        val p = Paint(Paint.ANTI_ALIAS_FLAG)
        p.color = amber; p.textSize = 38f; p.typeface = bold; p.textAlign = Paint.Align.LEFT
        c.drawText("PERSONALIZACI\u00d3N", 40f, 62f, p)
        p.color = Color.argb(140, 255, 189, 107); p.strokeWidth = 2f
        c.drawLine(40f, 80f, w - 40f, 80f, p)
        val furNames = arrayOf("Marr\u00f3n", "Grafito", "Rojizo", "Dorado", "Humo", "Bosque", "Acero", "Violeta")
        val chestNames = arrayOf("Crema", "Blanco", "Gris", "\u00c1mbar", "Rosa", "Menta", "Celeste", "Negro")
        val furCols = intArrayOf(Color.rgb(120, 82, 70), Color.rgb(70, 72, 82), Color.rgb(170, 75, 45), Color.rgb(190, 140, 70),
            Color.rgb(190, 190, 196), Color.rgb(50, 100, 70), Color.rgb(60, 95, 150), Color.rgb(110, 70, 150))
        val chestCols = intArrayOf(Color.rgb(230, 194, 138), Color.rgb(242, 242, 238), Color.rgb(158, 160, 170), Color.rgb(242, 184, 90),
            Color.rgb(235, 190, 185), Color.rgb(165, 220, 200), Color.rgb(173, 205, 235), Color.rgb(51, 51, 56))
        for (part in 0..1) {
            val y0 = (if (part == 0) 0.30f else 0.67f) * h
            p.style = Paint.Style.FILL; p.color = Color.rgb(241, 245, 249); p.textSize = 28f; p.typeface = bold
            val label = if (part == 0) "Pelaje" else "Pecho y cara"
            val sel = if (part == 0) furNames[fur.coerceIn(0, 7)] else chestNames[chest.coerceIn(0, 7)]
            c.drawText("$label  \u00b7  $sel", 50f, y0 - 14f, p)
            for (i in 0..7) {
                val r = RectF((0.05f + i * 0.1125f) * w, y0, (0.05f + i * 0.1125f + 0.10f) * w, y0 + 0.20f * h)
                p.style = Paint.Style.FILL
                p.color = if (part == 0) furCols[i] else chestCols[i]
                c.drawRoundRect(r, 12f, 12f, p)
                val chosen = (if (part == 0) fur else chest) == i
                val hov = hover == part * 8 + i
                p.style = Paint.Style.STROKE
                p.strokeWidth = if (hov) 7f else if (chosen) 6f else 2f
                p.color = if (hov) Color.WHITE else if (chosen) amber else Color.argb(110, 255, 189, 107)
                c.drawRoundRect(r, 12f, 12f, p)
            }
        }
        p.style = Paint.Style.FILL; p.color = Color.rgb(148, 163, 184); p.textSize = 22f; p.typeface = Typeface.SANS_SERIF
        c.drawText("Mir\u00e1 un color y pulsa B. Se guarda solo.", 40f, h - 22f, p)
        uploadBitmap(nativeHandle, 40, bmp)
    }

    private var lobPage = 0
    private var lobHover = -1
    private var lobCode = ""
    private var lobMsg = 0

    // Pantalla de la computadora del lobby (textura 1024x576). Los rectangulos coinciden con ScreenTarget() del motor.
    fun uploadLobbyScreen(nativeHandle: Long, page: Int, hover: Int, code: String, msg: Int) {
        lobPage = page; lobHover = hover; lobCode = code; lobMsg = msg
        val w = 1024
        val h = 576
        val bmp = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888)
        val c = Canvas(bmp)
        val amber = Color.rgb(255, 189, 107)
        val grey = Color.rgb(148, 163, 184)
        val bold = Typeface.create(Typeface.SANS_SERIF, Typeface.BOLD)
        c.drawColor(Color.rgb(9, 11, 15))
        val p = Paint(Paint.ANTI_ALIAS_FLAG)
        p.color = Color.argb(26, 255, 189, 107)
        p.strokeWidth = 1f
        for (x in 0..w step 64) c.drawLine(x.toFloat(), 0f, x.toFloat(), h.toFloat(), p)
        for (y in 0..h step 64) c.drawLine(0f, y.toFloat(), w.toFloat(), y.toFloat(), p)
        p.color = amber; p.textSize = 40f; p.typeface = bold; p.textAlign = Paint.Align.LEFT
        c.drawText("VR OS  \u00b7  RED", 40f, 66f, p)
        p.color = grey; p.textSize = 24f; p.textAlign = Paint.Align.RIGHT
        c.drawText("SIN SERVIDOR", w - 40f, 62f, p)
        p.color = Color.argb(140, 255, 189, 107); p.strokeWidth = 2f
        c.drawLine(40f, 84f, w - 40f, 84f, p)
        val titles = arrayOf("Buscar partida p\u00fablica", "Crear partida privada", "Introducir c\u00f3digo de sala", "Invitar amigos")
        val subs = arrayOf("Partidas abiertas", "Sala con c\u00f3digo", "Unirse con c\u00f3digo", "Enviar invitaciones")
        if (page == 0) {
            for (k in 0..3) {
                val x0 = (0.04f + (k % 2) * 0.48f) * w
                val y0 = (0.20f + (k / 2) * 0.38f) * h
                val r = RectF(x0, y0, x0 + 0.44f * w, y0 + 0.34f * h)
                p.style = Paint.Style.FILL
                p.color = if (hover == k) Color.rgb(44, 34, 22) else Color.rgb(18, 22, 29)
                c.drawRoundRect(r, 14f, 14f, p)
                p.style = Paint.Style.STROKE
                p.strokeWidth = if (hover == k) 5f else 2f
                p.color = if (hover == k) amber else Color.argb(150, 255, 189, 107)
                c.drawRoundRect(r, 14f, 14f, p)
                p.style = Paint.Style.FILL
                p.color = amber; p.textSize = 64f; p.typeface = bold; p.textAlign = Paint.Align.LEFT
                c.drawText("${k + 1}", r.left + 28f, r.top + 84f, p)
                p.color = Color.rgb(241, 245, 249); p.textSize = 29f
                c.drawText(titles[k], r.left + 28f, r.top + 128f, p)
                p.color = grey; p.textSize = 22f; p.typeface = Typeface.SANS_SERIF
                c.drawText(subs[k], r.left + 28f, r.top + 160f, p)
            }
        } else {
            val k = (page - 1).coerceIn(0, 3)
            p.style = Paint.Style.FILL
            p.color = amber; p.textSize = 44f; p.typeface = bold; p.textAlign = Paint.Align.LEFT
            c.drawText("${k + 1}  ${titles[k]}", 40f, 150f, p)
            p.color = Color.rgb(241, 245, 249); p.textSize = 26f; p.typeface = Typeface.SANS_SERIF
            val desc = when (k) {
                0 -> "Aqu\u00ed aparecer\u00e1n las partidas p\u00fablicas disponibles."
                1 -> "Aqu\u00ed se crear\u00e1 una sala privada y su c\u00f3digo."
                2 -> "Escrib\u00ed el c\u00f3digo con el teclado y presion\u00e1 ENTER."
                else -> "Aqu\u00ed podr\u00e1s invitar a tus amigos a tu sala."
            }
            c.drawText(desc, 40f, 205f, p)
            if (k == 2) {
                for (i in 0 until 6) {
                    val r = RectF(40f + i * 86f, 240f, 40f + i * 86f + 74f, 330f)
                    p.style = Paint.Style.FILL; p.color = Color.rgb(18, 22, 29)
                    c.drawRoundRect(r, 10f, 10f, p)
                    p.style = Paint.Style.STROKE; p.strokeWidth = 2f; p.color = Color.argb(170, 255, 189, 107)
                    c.drawRoundRect(r, 10f, 10f, p)
                    if (i < code.length) {
                        p.style = Paint.Style.FILL; p.color = amber; p.textSize = 54f; p.typeface = bold
                        p.textAlign = Paint.Align.CENTER
                        c.drawText(code[i].toString(), r.centerX(), r.centerY() + 19f, p)
                    }
                }
                p.textAlign = Paint.Align.LEFT
            } else {
                p.style = Paint.Style.FILL; p.color = grey; p.textSize = 24f
                c.drawText("Estado: el sistema multijugador todav\u00eda no est\u00e1 implementado.", 40f, 270f, p)
            }
            val note = when (msg) {
                1 -> "C\u00f3digo incompleto: ingres\u00e1 al menos 4 caracteres."
                2 -> "Sin servidor: todav\u00eda no se puede entrar a la sala $code."
                else -> ""
            }
            if (note.isNotEmpty()) {
                p.style = Paint.Style.FILL; p.color = Color.rgb(248, 180, 120); p.textSize = 26f; p.textAlign = Paint.Align.LEFT
                c.drawText(note, 40f, 400f, p)
            }
            val b = RectF(0.04f * w, 0.84f * h, 0.30f * w, 0.96f * h)
            p.style = Paint.Style.FILL; p.color = if (hover == 4) Color.rgb(44, 34, 22) else Color.rgb(18, 22, 29)
            c.drawRoundRect(b, 12f, 12f, p)
            p.style = Paint.Style.STROKE; p.strokeWidth = if (hover == 4) 5f else 2f
            p.color = if (hover == 4) amber else Color.argb(150, 255, 189, 107)
            c.drawRoundRect(b, 12f, 12f, p)
            p.style = Paint.Style.FILL; p.color = amber; p.textSize = 30f; p.typeface = bold; p.textAlign = Paint.Align.CENTER
            c.drawText("\u2190 Volver", b.centerX(), b.centerY() + 10f, p)
        }
        uploadBitmap(nativeHandle, 38, bmp)
    }

    // Atlas de leyendas del teclado (1024x256): celdas de 64 px y especiales en la fila de abajo
    private fun uploadLobbyKeys(nativeHandle: Long) {
        val bmp = Bitmap.createBitmap(1024, 256, Bitmap.Config.ARGB_8888)
        val c = Canvas(bmp)
        val keyCol = Color.rgb(44, 46, 52)
        val rim = Color.rgb(24, 25, 29)
        c.drawColor(keyCol)
        val p = Paint(Paint.ANTI_ALIAS_FLAG)
        p.typeface = Typeface.create(Typeface.SANS_SERIF, Typeface.BOLD)
        p.color = Color.rgb(240, 228, 205)
        p.textAlign = Paint.Align.CENTER
        val atlas = "1234567890QWERTYUIOPASDFGHJKLZXCVBNM"
        p.textSize = 38f
        for (i in atlas.indices) {
            val cx = (i % 16) * 64f + 32f
            val cy = (i / 16) * 64f + 32f
            c.drawText(atlas[i].toString(), cx, cy + 13f, p)
        }
        p.textSize = 30f
        c.drawText("BORRAR", 128f, 192f + 42f, p)
        c.drawText("ENTER", 384f, 192f + 42f, p)
        c.drawText("ESPACIO", 640f, 192f + 42f, p)
        p.style = Paint.Style.STROKE; p.strokeWidth = 3f; p.color = rim
        for (i in 0 until 36) c.drawRect((i % 16) * 64f + 1f, (i / 16) * 64f + 1f, (i % 16) * 64f + 63f, (i / 16) * 64f + 63f, p)
        uploadBitmap(nativeHandle, 39, bmp)
    }

    private fun uploadHomeBanner(nativeHandle: Long) {
        val width = 1024
        val height = 277
        val bmp = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888)
        val canvas = Canvas(bmp)
        val rect = RectF(8f, 8f, width - 8f, height - 8f)
        val fill = Paint(Paint.ANTI_ALIAS_FLAG).apply {
            shader = android.graphics.LinearGradient(
                0f, 0f, width.toFloat(), height.toFloat(),
                Color.rgb(20, 18, 62), Color.rgb(104, 64, 214), android.graphics.Shader.TileMode.CLAMP
            )
        }
        canvas.drawRoundRect(rect, 40f, 40f, fill)
        val glow = Paint(Paint.ANTI_ALIAS_FLAG).apply { color = Color.argb(60, 255, 255, 255) }
        canvas.drawCircle(880f, 70f, 90f, glow)
        canvas.drawCircle(960f, 190f, 40f, glow)
        canvas.drawCircle(120f, 215f, 28f, glow)
        val stroke = Paint(Paint.ANTI_ALIAS_FLAG).apply {
            color = Color.rgb(34, 211, 238)
            style = Paint.Style.STROKE
            strokeWidth = 6f
        }
        canvas.drawRoundRect(rect, 40f, 40f, stroke)
        val titlePaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
            color = Color.WHITE
            textSize = 170f
            typeface = Typeface.create(Typeface.SANS_SERIF, Typeface.BOLD)
            textAlign = Paint.Align.CENTER
        }
        val subPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
            color = Color.rgb(221, 214, 254)
            textSize = 54f
            typeface = Typeface.create(Typeface.SANS_SERIF, Typeface.NORMAL)
            textAlign = Paint.Align.CENTER
        }
        canvas.drawText("VR OS", width / 2f, 160f, titlePaint)
        canvas.drawLine(300f, 184f, 724f, 184f, stroke)
        canvas.drawText("Tu mundo en realidad virtual", width / 2f, 242f, subPaint)
        uploadBitmap(nativeHandle, SLOT_HOME_BANNER, bmp)
    }

    private fun uploadChessTextures(h: Long) {
        uploadTile(h, SLOT_CHESS_BAR, 1, "Ajedrez")
        uploadOpt(h, SLOT_CS_WHITE, "Blancas", "color")
        uploadOpt(h, SLOT_CS_BLACK, "Negras", "color")
        uploadOpt(h, SLOT_CS_RANDOM, "Al azar", "color")
        uploadOpt(h, SLOT_CS_EASY, "Fácil", "nivel")
        uploadOpt(h, SLOT_CS_MEDIUM, "Medio", "nivel")
        uploadOpt(h, SLOT_CS_HARD, "Difícil", "nivel")
        uploadBar(h, SLOT_CS_PLAY, "Jugar ahora", "Empezar la partida")
        uploadNav(h, SLOT_CS_EXIT, "Salir", "al menú")
        uploadBar(h, SLOT_CS_YOUR_TURN, "Tu turno", "Elegí una pieza y luego su destino")
        uploadBar(h, SLOT_CS_THINKING, "El bot piensa...", "Esperá su jugada")
        uploadBar(h, SLOT_CS_CHECK, "¡Jaque!", "Protegé a tu rey")
        uploadBar(h, SLOT_CS_WIN, "¡Ganaste!", "Jaque mate al bot")
        uploadBar(h, SLOT_CS_LOSE, "Perdiste", "Jaque mate. Probá de nuevo")
        uploadBar(h, SLOT_CS_DRAW, "Tablas", "Empate")
    }

    private fun uploadOpt(nativeHandle: Long, slot: Int, title: String, subtitle: String) {
        val width = 512
        val height = 229
        val bmp = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888)
        val canvas = Canvas(bmp)
        drawCardBase(canvas, width, height, highlight = false, borderColor = Color.rgb(34, 211, 238))
        val titlePaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
            color = Color.rgb(241, 245, 249)
            textSize = 62f
            typeface = Typeface.create(Typeface.SANS_SERIF, Typeface.BOLD)
            textAlign = Paint.Align.CENTER
        }
        val subPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
            color = Color.rgb(148, 163, 184)
            textSize = 34f
            typeface = Typeface.create(Typeface.SANS_SERIF, Typeface.NORMAL)
            textAlign = Paint.Align.CENTER
        }
        canvas.drawText(title, width / 2f, 110f, titlePaint)
        canvas.drawText(subtitle, width / 2f, 170f, subPaint)
        uploadBitmap(nativeHandle, slot, bmp)
    }

    private fun uploadPanelBack(nativeHandle: Long) {
        val bmp = Bitmap.createBitmap(1024, 652, Bitmap.Config.ARGB_8888)
        val canvas = Canvas(bmp)
        val rect = RectF(6f, 6f, 1018f, 646f)
        val fill = Paint(Paint.ANTI_ALIAS_FLAG).apply { color = Color.argb(185, 10, 16, 30) }
        canvas.drawRoundRect(rect, 56f, 56f, fill)
        val stroke = Paint(Paint.ANTI_ALIAS_FLAG).apply {
            color = Color.argb(230, 34, 211, 238)
            style = Paint.Style.STROKE
            strokeWidth = 8f
        }
        canvas.drawRoundRect(rect, 56f, 56f, stroke)
        uploadBitmap(nativeHandle, SLOT_MENU_BACK, bmp)
    }

    private fun uploadHandle(nativeHandle: Long) {
        val bmp = Bitmap.createBitmap(512, 60, Bitmap.Config.ARGB_8888)
        val canvas = Canvas(bmp)
        val paint = Paint(Paint.ANTI_ALIAS_FLAG).apply { color = Color.WHITE }
        canvas.drawRoundRect(RectF(4f, 4f, 508f, 56f), 26f, 26f, paint)
        uploadBitmap(nativeHandle, SLOT_HANDLE, bmp)
    }

    fun uploadSettingsBars(nativeHandle: Long, ipdOffsetMm: Float, menuScale: Float) {
        val ipd = ipdOffsetMm.roundToInt()
        val ipdText = "actual: ${if (ipd >= 0) "+" else ""}$ipd mm"
        val scaleText = "actual: ${(menuScale * 100f).roundToInt()}%"
        uploadBar(nativeHandle, SLOT_ACTION_LEFT, "IPD -1 mm", "Acercar los cuadros · $ipdText")
        uploadBar(nativeHandle, SLOT_ACTION_RIGHT, "IPD +1 mm", "Separar los cuadros · $ipdText")
        uploadBar(nativeHandle, SLOT_ACTION_SCALE_MINUS, "Menú -", "Más chico · $scaleText")
        uploadBar(nativeHandle, SLOT_ACTION_SCALE_PLUS, "Menú +", "Más grande · $scaleText")
        uploadBar(nativeHandle, SLOT_ACTION_RESET, "Restablecer ajustes", "IPD 0 mm · Menú 100%")
    }

    private fun uploadNav(nativeHandle: Long, slot: Int, title: String, subtitle: String) {
        val width = 512
        val height = 183
        val bmp = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888)
        val canvas = Canvas(bmp)
        drawCardBase(canvas, width, height, highlight = false, borderColor = Color.rgb(42, 66, 105))
        val titlePaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
            color = Color.rgb(241, 245, 249)
            textSize = 50f
            typeface = Typeface.create(Typeface.SANS_SERIF, Typeface.BOLD)
            textAlign = Paint.Align.CENTER
        }
        val subPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
            color = Color.rgb(148, 163, 184)
            textSize = 30f
            typeface = Typeface.create(Typeface.SANS_SERIF, Typeface.NORMAL)
            textAlign = Paint.Align.CENTER
        }
        canvas.drawText(title, width * 0.5f, 88f, titlePaint)
        canvas.drawText(subtitle, width * 0.5f, 138f, subPaint)
        uploadBitmap(nativeHandle, slot, bmp)
    }

    private fun uploadTile(nativeHandle: Long, slot: Int, kind: Int, title: String) {
        val size = 512
        val bmp = Bitmap.createBitmap(size, size, Bitmap.Config.ARGB_8888)
        val c = Canvas(bmp)
        drawCardBase(c, size, size, highlight = false, borderColor = Color.rgb(34, 211, 238))
        val p = Paint(Paint.ANTI_ALIAS_FLAG)
        val cx = 256f
        val cy = 205f
        if (kind == 0) {
            val rings = intArrayOf(Color.rgb(239, 68, 68), Color.WHITE, Color.rgb(239, 68, 68), Color.WHITE, Color.rgb(239, 68, 68))
            var r = 125f
            for (col in rings) {
                p.color = col
                c.drawCircle(cx, cy, r, p)
                r -= 25f
            }
            p.color = Color.rgb(250, 204, 21)
            p.strokeWidth = 10f
            c.drawLine(cx, cy, cx + 105f, cy - 105f, p)
            c.drawCircle(cx + 105f, cy - 105f, 11f, p)
        } else if (kind == 1) {
            val sq = 55f
            val x0 = cx - 2f * sq
            val y0 = cy - 2f * sq
            for (i in 0 until 4) {
                for (j in 0 until 4) {
                    p.color = if ((i + j) % 2 == 0) Color.rgb(226, 232, 240) else Color.rgb(51, 65, 85)
                    c.drawRect(x0 + i * sq, y0 + j * sq, x0 + (i + 1) * sq, y0 + (j + 1) * sq, p)
                }
            }
            val fillP = Paint(Paint.ANTI_ALIAS_FLAG)
            fillP.color = Color.rgb(250, 204, 21)
            val strokeP = Paint(Paint.ANTI_ALIAS_FLAG)
            strokeP.style = Paint.Style.STROKE
            strokeP.strokeWidth = 6f
            strokeP.color = Color.rgb(15, 23, 42)
            val body = android.graphics.Path()
            body.moveTo(cx - 20f, cy - 20f)
            body.lineTo(cx + 20f, cy - 20f)
            body.lineTo(cx + 44f, cy + 62f)
            body.lineTo(cx - 44f, cy + 62f)
            body.close()
            c.drawPath(body, fillP)
            c.drawPath(body, strokeP)
            val baseR = android.graphics.RectF(cx - 60f, cy + 62f, cx + 60f, cy + 86f)
            c.drawRoundRect(baseR, 10f, 10f, fillP)
            c.drawRoundRect(baseR, 10f, 10f, strokeP)
            c.drawCircle(cx, cy - 46f, 28f, fillP)
            c.drawCircle(cx, cy - 46f, 28f, strokeP)
        } else if (kind == 2) {
            p.color = Color.WHITE
            c.drawCircle(cx, cy, 120f, p)
            p.color = Color.rgb(66, 133, 244)
            p.textAlign = Paint.Align.CENTER
            p.textSize = 190f
            p.typeface = Typeface.create(Typeface.SANS_SERIF, Typeface.BOLD)
            c.drawText("G", cx, cy + 66f, p)
        } else if (kind == 4) {
            p.color = Color.rgb(61, 33, 20)
            c.drawCircle(cx, cy, 118f, p)
            p.color = Color.rgb(205, 140, 115)
            c.drawCircle(cx - 122f, cy - 8f, 34f, p)
            c.drawCircle(cx + 122f, cy - 8f, 34f, p)
            p.color = Color.rgb(238, 204, 150)
            c.drawOval(android.graphics.RectF(cx - 92f, cy - 62f, cx + 92f, cy + 108f), p)
            p.color = Color.rgb(46, 22, 14)
            c.drawCircle(cx - 42f, cy - 10f, 24f, p)
            c.drawCircle(cx + 42f, cy - 10f, 24f, p)
            p.color = Color.WHITE
            c.drawCircle(cx - 34f, cy - 18f, 8f, p)
            c.drawCircle(cx + 50f, cy - 18f, 8f, p)
            p.color = Color.rgb(222, 160, 135)
            c.drawOval(android.graphics.RectF(cx - 52f, cy + 18f, cx + 52f, cy + 88f), p)
            p.color = Color.rgb(90, 45, 35)
            c.drawCircle(cx - 14f, cy + 40f, 6f, p)
            c.drawCircle(cx + 14f, cy + 40f, 6f, p)
            val smile = Paint(Paint.ANTI_ALIAS_FLAG)
            smile.style = Paint.Style.STROKE
            smile.strokeWidth = 7f
            smile.color = Color.rgb(90, 45, 35)
            c.drawArc(android.graphics.RectF(cx - 30f, cy + 38f, cx + 30f, cy + 78f), 25f, 130f, false, smile)
        } else {
            p.color = Color.rgb(220, 38, 38)
            c.drawRoundRect(android.graphics.RectF(cx - 135f, cy - 95f, cx + 135f, cy + 95f), 44f, 44f, p)
            p.color = Color.WHITE
            val tri = android.graphics.Path()
            tri.moveTo(cx - 35f, cy - 55f)
            tri.lineTo(cx - 35f, cy + 55f)
            tri.lineTo(cx + 60f, cy)
            tri.close()
            c.drawPath(tri, p)
        }
        val tp = Paint(Paint.ANTI_ALIAS_FLAG)
        tp.color = Color.rgb(241, 245, 249)
        tp.textAlign = Paint.Align.CENTER
        tp.typeface = Typeface.create(Typeface.SANS_SERIF, Typeface.BOLD)
        tp.textSize = 56f
        val tw = tp.measureText(title)
        if (tw > 440f) tp.textSize = 56f * 440f / tw
        c.drawText(title, cx, 455f, tp)
        uploadBitmap(nativeHandle, slot, bmp)
    }

    private fun uploadBar(nativeHandle: Long, slot: Int, title: String, subtitle: String) {
        val width = 1024
        val height = 146
        val bmp = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888)
        val canvas = Canvas(bmp)
        drawCardBase(canvas, width, height, highlight = false, borderColor = Color.rgb(34, 211, 238))
        val titlePaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
            color = Color.rgb(241, 245, 249)
            textSize = 52f
            typeface = Typeface.create(Typeface.SANS_SERIF, Typeface.BOLD)
        }
        val subPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
            color = Color.rgb(148, 163, 184)
            textSize = 30f
            typeface = Typeface.create(Typeface.SANS_SERIF, Typeface.NORMAL)
        }
        canvas.drawText(title, 48f, 66f, titlePaint)
        canvas.drawText(subtitle, 48f, 112f, subPaint)
        uploadBitmap(nativeHandle, slot, bmp)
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
