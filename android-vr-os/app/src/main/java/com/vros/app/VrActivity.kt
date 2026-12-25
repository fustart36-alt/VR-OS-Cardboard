package com.vros.app

import androidx.camera.lifecycle.ProcessCameraProvider
import androidx.camera.core.ImageProxy
import androidx.camera.core.ImageAnalysis
import androidx.camera.core.CameraSelector
import androidx.activity.result.contract.ActivityResultContracts
import java.util.concurrent.Executors
import java.nio.ByteBuffer
import android.graphics.Bitmap
import android.Manifest
import android.content.Context
import android.content.pm.ActivityInfo
import android.content.pm.PackageManager
import android.graphics.Color
import android.hardware.Sensor
import android.hardware.SensorManager
import android.opengl.GLSurfaceView
import android.os.Bundle
import android.view.Gravity
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.WindowManager
import android.widget.FrameLayout
import android.widget.ImageButton
import android.widget.Toast
import androidx.appcompat.app.AppCompatActivity
import androidx.core.app.ActivityCompat
import androidx.core.content.ContextCompat
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.WindowInsetsControllerCompat
import javax.microedition.khronos.egl.EGLConfig
import javax.microedition.khronos.opengles.GL10

/**
 * Actividad principal nativa de VR OS basada en Google Cardboard SDK + OpenGL ES 2.0.
 * - Bloqueada en orientación horizontal y modo inmersivo.
 * - Renderiza una habitación 3D estereoscópica real de 360° con seguimiento de cabeza.
 * - Soporta selección por mirada (dwell), toque / disparador Cardboard y mandos Bluetooth.
 */
class VrActivity : AppCompatActivity(), GLSurfaceView.Renderer {

    private lateinit var glSurfaceView: GLSurfaceView
    private lateinit var vrPreferences: VrPreferences
    private var nativeHandle: Long = 0L
    private var webPanel: VrWebPanel? = null

    private var handTracker: HandTracker? = null
    private var handSwapVote = 0
    private val handCameraExecutor = Executors.newSingleThreadExecutor()
    private val handPermission = registerForActivityResult(
        ActivityResultContracts.RequestPermission()
    ) { granted -> if (granted) initializeHandTracking() }

    private var hasGyroscope: Boolean = false
    private var texturesDirty: Boolean = true

    private var handDetectionToastShown = false
    private var frameDiagnosticShown = false
    private var diagFrameCount = 0
    private var diagFrameSaved = false
    private var handMissCount = 0
    private var uiTracks: Array<android.media.AudioTrack?>? = null

    private fun makeTrack(pcm: ShortArray): android.media.AudioTrack? = try {
        val t = android.media.AudioTrack.Builder()
            .setAudioAttributes(
                android.media.AudioAttributes.Builder()
                    .setUsage(android.media.AudioAttributes.USAGE_GAME)
                    .setContentType(android.media.AudioAttributes.CONTENT_TYPE_SONIFICATION).build()
            )
            .setAudioFormat(
                android.media.AudioFormat.Builder()
                    .setEncoding(android.media.AudioFormat.ENCODING_PCM_16BIT)
                    .setSampleRate(22050).setChannelMask(android.media.AudioFormat.CHANNEL_OUT_MONO).build()
            )
            .setBufferSizeInBytes(pcm.size * 2)
            .setTransferMode(android.media.AudioTrack.MODE_STATIC).build()
        t.write(pcm, 0, pcm.size)
        t
    } catch (e: Throwable) { null }

    // Sonidos discretos de interfaz: 0 = tecla, 1 = seleccion
    private fun playUiSound(kind: Int) {
        try {
            if (uiTracks == null) {
                val key = ShortArray(780) { i ->
                    val t = i / 22050.0
                    (Math.sin(2 * Math.PI * 1500 * t) * Math.exp(-t * 110) * 5200).toInt().toShort()
                }
                val sel = ShortArray(1500) { i ->
                    val t = i / 22050.0
                    (Math.sin(2 * Math.PI * (880 + 6000 * t) * t) * Math.exp(-t * 40) * 4200).toInt().toShort()
                }
                uiTracks = arrayOf(makeTrack(key), makeTrack(sel))
            }
            val t = uiTracks?.getOrNull(kind) ?: return
            t.stop()
            t.reloadStaticData()
            t.play()
        } catch (e: Throwable) {
        }
    }
    // Controles tactiles provisionales (solo en el juego del mono)
    @Volatile private var touchMono = false
    private var touchVisible = true
    private var joyId = -1
    private var joyX0 = 0f
    private var joyY0 = 0f
    private var joyX = 0f
    private var joyY = 0f
    private var smoothPoints: FloatArray? = null
    private val showCameraBackground = false
    private var handCameraProvider: ProcessCameraProvider? = null

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)

        requestedOrientation = ActivityInfo.SCREEN_ORIENTATION_LANDSCAPE
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        enterImmersiveVrMode()

        vrPreferences = VrPreferences(this)

        val sensorManager = getSystemService(Context.SENSOR_SERVICE) as SensorManager
        hasGyroscope = sensorManager.getDefaultSensor(Sensor.TYPE_GYROSCOPE) != null
        if (!hasGyroscope) {
            Toast.makeText(
                this,
                "Este celular no reporta giroscopio físico; el seguimiento de cabeza Cardboard requiere giroscopio.",
                Toast.LENGTH_LONG
            ).show()
        }

        // Inicializa el motor nativo C++ con el SDK oficial de Google Cardboard
        nativeHandle = VrNativeBridge.nativeOnCreate(this)
        VrNativeBridge.nativeSetCalibration(
            nativeHandle,
            vrPreferences.ipdOffsetMm,
            vrPreferences.menuScale
        )

        glSurfaceView = GLSurfaceView(this).apply {
            setEGLContextClientVersion(2)
            setEGLConfigChooser(8, 8, 8, 8, 16, 0)
            preserveEGLContextOnPause = true
            setRenderer(this@VrActivity)
            renderMode = GLSurfaceView.RENDERMODE_CONTINUOUSLY
        }

        val rootContainer = FrameLayout(this).apply {
            setBackgroundColor(Color.BLACK)
            addView(
                glSurfaceView,
                FrameLayout.LayoutParams(
                    FrameLayout.LayoutParams.MATCH_PARENT,
                    FrameLayout.LayoutParams.MATCH_PARENT
                )
            )
        }

        // Botón discreto superior derecho para escanear QR de lentes antes de colocar el celular en el visor
        val qrOverlayButton = ImageButton(this).apply {
            setImageResource(android.R.drawable.ic_menu_preferences)
            setColorFilter(Color.argb(190, 226, 232, 240))
            setBackgroundColor(Color.argb(90, 11, 18, 34))
            contentDescription = "Escanear código QR de lentes Cardboard"
            setPadding(24, 24, 24, 24)
            setOnClickListener { requestQrScanner() }
        }
        val btnParams = FrameLayout.LayoutParams(
            FrameLayout.LayoutParams.WRAP_CONTENT,
            FrameLayout.LayoutParams.WRAP_CONTENT,
            Gravity.TOP or Gravity.END
        ).apply {
            topMargin = 20
            marginEnd = 20
        }
        rootContainer.addView(qrOverlayButton, btnParams)

        webPanel = VrWebPanel(this, rootContainer) { slot, w, h, bytes ->
            glSurfaceView.queueEvent {
                val hc = nativeHandle
                if (hc != 0L) VrNativeBridge.nativeUploadTexture(hc, slot, w, h, bytes)
            }
        }
        setContentView(rootContainer)
        startHandTracking()
    }

    
    private fun startHandTracking() {
        if (ContextCompat.checkSelfPermission(this, Manifest.permission.CAMERA)
            == PackageManager.PERMISSION_GRANTED) {
            initializeHandTracking()
        } else {
            handPermission.launch(Manifest.permission.CAMERA)
        }
    }

    private fun initializeHandTracking() {
        try {
            if (handTracker == null) handTracker = HandTracker(this)
            bindHandCamera()
        } catch (e: Throwable) {
            android.util.Log.e("VROS_HAND", "Error iniciando seguimiento", e)
        }
    }

    private fun bindHandCamera() {
        val future = ProcessCameraProvider.getInstance(this)
        future.addListener({
            val provider = future.get()
            handCameraProvider = provider
            val abuilder = ImageAnalysis.Builder()
                .setOutputImageFormat(ImageAnalysis.OUTPUT_IMAGE_FORMAT_RGBA_8888)
                .setBackpressureStrategy(ImageAnalysis.STRATEGY_KEEP_ONLY_LATEST)
            try {  // pide mas cuadros por segundo a la camara: menos desenfoque y menos retraso con movimientos rapidos
                androidx.camera.camera2.interop.Camera2Interop.Extender(abuilder).setCaptureRequestOption(
                    android.hardware.camera2.CaptureRequest.CONTROL_AE_TARGET_FPS_RANGE, android.util.Range(30, 60))
            } catch (e: Throwable) {
                android.util.Log.w("VROS_HAND", "No se pudo pedir mas FPS", e)
            }
            val analysis = abuilder.build()
            analysis.setAnalyzer(handCameraExecutor) { image -> analyzeHandFrame(image) }
            provider.unbindAll()
            provider.bindToLifecycle(this, CameraSelector.DEFAULT_BACK_CAMERA, analysis)
        }, ContextCompat.getMainExecutor(this))
    }

    private fun analyzeHandFrame(image: ImageProxy) {
        try {
            val plane = image.planes[0]
            val source = plane.buffer.duplicate()
            val tight = plane.rowStride == image.width * 4
            val packed = if (tight) ByteArray(0) else ByteArray(image.width * image.height * 4)
            if (!tight) for (y in 0 until image.height) {
                source.position(y * plane.rowStride)
                source.get(packed, y * image.width * 4, image.width * 4)
            }
            val bitmap = Bitmap.createBitmap(
                image.width, image.height, Bitmap.Config.ARGB_8888
            )
            if (tight) { source.position(0); bitmap.copyPixelsFromBuffer(source) } else bitmap.copyPixelsFromBuffer(ByteBuffer.wrap(packed))
            val rotation = image.imageInfo.rotationDegrees
            val matrix = android.graphics.Matrix().apply {
                postRotate(rotation.toFloat())
            }
            val uprightBitmap = if (rotation != 0) {
                Bitmap.createBitmap(bitmap, 0, 0, bitmap.width, bitmap.height, matrix, true)
            } else bitmap
            val diagT0 = System.nanoTime()
            val result = handTracker?.detect(uprightBitmap)
            val diagMs = (System.nanoTime() - diagT0) / 1_000_000
            diagFrameCount++
            if (diagFrameCount == -1) {
                diagFrameSaved = true
                saveDebugFrame(uprightBitmap)
            }
            if (diagFrameCount % 90 == 0) {
                var sum = 0L
                var n = 0
                for (sy in 1..9) for (sx in 1..9) {
                    val px = uprightBitmap.getPixel(uprightBitmap.width * sx / 10, uprightBitmap.height * sy / 10)
                    sum += ((px shr 16) and 0xFF) + ((px shr 8) and 0xFF) + (px and 0xFF)
                    n += 3
                }
                var variants = ""
                try {
                    for (deg in intArrayOf()) {
                        val m = android.graphics.Matrix().apply { postRotate(deg.toFloat()) }
                        val rb = Bitmap.createBitmap(uprightBitmap, 0, 0, uprightBitmap.width, uprightBitmap.height, m, true)
                        val c = handTracker?.detect(rb)?.landmarks()?.size ?: -1
                        if (rb !== uprightBitmap) rb.recycle()
                        variants += " r$deg=$c"
                    }
                } catch (e: Throwable) {
                    variants = " err=${e.message}"
                }
                val msg = "F=$diagFrameCount rot=$rotation brillo=${sum / n} manos=${result?.landmarks()?.size ?: -1}" + variants
                android.util.Log.i("VROS_HAND", msg)
            }
            if (showCameraBackground && diagFrameCount % 2 == 0 && nativeHandle != 0L) {
                val camW = uprightBitmap.width
                val camH = uprightBitmap.height
                val camBytes = ByteArray(camW * camH * 4)
                uprightBitmap.copyPixelsToBuffer(ByteBuffer.wrap(camBytes))
                glSurfaceView.queueEvent {
                    val hc = nativeHandle
                    if (hc != 0L) VrNativeBridge.nativeUploadTexture(hc, 13, camW, camH, camBytes)
                }
            }
            if (uprightBitmap !== bitmap) uprightBitmap.recycle()
            val lms = result?.landmarks() ?: emptyList()
            val hds = result?.handednesses() ?: emptyList()
            val order = lms.indices.take(2).sortedByDescending { lms[it][0].x() }
            val detected = order.map { lms[it] }
            val labels = order.map { hds.getOrNull(it)?.firstOrNull()?.categoryName() ?: "" }
            if (labels.size == 2 && labels[0].isNotEmpty()) {
                handSwapVote = (handSwapVote + if (labels[0] == "Left") 1 else -1).coerceIn(-40, 40)
            }
            val points = FloatArray(detected.size * 64)
            var index = 0
            for (hand in detected) {
                for (landmark in hand) {
                    points[index++] = landmark.x()
                    points[index++] = landmark.y()
                    points[index++] = landmark.z()
                }
            }
            for (fi in labels.indices) {  // al final de cada mano: 1 = derecha real, 0 = izquierda real
                val isLeftLabel = labels[fi] == "Left"
                val realRight = if (labels.size == 2) fi == 0 else if (handSwapVote >= 0) isLeftLabel else !isLeftLabel
                points[detected.size * 63 + fi] = if (realRight) 1f else 0f
            }
            val prevPoints = smoothPoints
            if (detected.isNotEmpty() && prevPoints != null && prevPoints.size == points.size) {
                for (si in 0 until detected.size * 63) points[si] = prevPoints[si] + 0.95f * (points[si] - prevPoints[si])
            }
            smoothPoints = if (detected.isNotEmpty()) points.copyOf() else null
            val handle = nativeHandle
            if (detected.isEmpty()) handMissCount++ else handMissCount = 0
            if (handle != 0L && (detected.isNotEmpty() || handMissCount >= 4)) {
                VrNativeBridge.nativeSetHandLandmarks(handle, points)
            }
            bitmap.recycle()
        } catch (e: Throwable) {
            android.util.Log.e("VROS_HAND", "Error procesando cámara o manos", e)
            runOnUiThread { android.widget.Toast.makeText(this, "Error de seguimiento: ${e.message}", android.widget.Toast.LENGTH_LONG).show() }
        } finally {
            image.close()
        }
    }

    private fun saveDebugFrame(bmp: Bitmap) {
        try {
            val values = android.content.ContentValues().apply {
                put(android.provider.MediaStore.Images.Media.DISPLAY_NAME, "vros_debug_frame.jpg")
                put(android.provider.MediaStore.Images.Media.MIME_TYPE, "image/jpeg")
                if (android.os.Build.VERSION.SDK_INT >= 29) {
                    put(android.provider.MediaStore.Images.Media.RELATIVE_PATH, "Pictures/VROS")
                }
            }
            val uri = contentResolver.insert(android.provider.MediaStore.Images.Media.EXTERNAL_CONTENT_URI, values)
            if (uri != null) {
                contentResolver.openOutputStream(uri)?.use { bmp.compress(Bitmap.CompressFormat.JPEG, 90, it) }
            }
        } catch (e: Throwable) {
            android.util.Log.e("VROS_HAND", "No se pudo guardar el frame", e)
        }
    }

    override fun onResume() {
        super.onResume()
        enterImmersiveVrMode()
        if (nativeHandle != 0L) {
            VrNativeBridge.nativeOnResume(nativeHandle)
        }
        texturesDirty = true
        glSurfaceView.onResume()
    }

    override fun onPause() {
        glSurfaceView.onPause()
        if (nativeHandle != 0L) {
            VrNativeBridge.nativeOnPause(nativeHandle)
        }
        super.onPause()
    }

    override fun onDestroy() {
        try {
            handCameraProvider?.unbindAll()
            handCameraExecutor.shutdown()
            handCameraExecutor.awaitTermination(1500, java.util.concurrent.TimeUnit.MILLISECONDS)
            handTracker?.close()
            handTracker = null
        } catch (e: Throwable) {
            android.util.Log.e("VROS_HAND", "Error cerrando seguimiento", e)
        }
        webPanel?.destroy()
        if (nativeHandle != 0L) {
            val handleToDestroy = nativeHandle
            nativeHandle = 0L
            VrNativeBridge.nativeOnDestroy(handleToDestroy)
        }
        super.onDestroy()
    }

    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (hasFocus) {
            enterImmersiveVrMode()
        }
    }

    // Disparador capacitivo de Cardboard o toque en pantalla para seleccionar el botón que mirás
    private fun sendTouchControls(jx: Float, jy: Float, mask: Int) {
        val h = nativeHandle
        if (h != 0L) VrNativeBridge.nativeSetTouchControls(h, jx, jy, mask, touchVisible)
    }

    private fun handleMonoTouch(e: MotionEvent) {
        val w = glSurfaceView.width.toFloat().coerceAtLeast(1f)
        val h = glSurfaceView.height.toFloat().coerceAtLeast(1f)
        val half = w / 2f
        // 0 nada, 1 joystick, 2 botones, 3 mostrar/ocultar. Se usa la posicion dentro de cada ojo.
        fun region(px: Float, py: Float): Int {
            val u = (px % half) / half
            val v = py / h
            return if (u > 0.80f && v < 0.25f) 3 else if (v < 0.25f) 0 else if (u < 0.5f) 1 else 2
        }
        val act = e.actionMasked
        val ai = e.actionIndex
        when (act) {
            MotionEvent.ACTION_DOWN, MotionEvent.ACTION_POINTER_DOWN -> {
                val r = region(e.getX(ai), e.getY(ai))
                if (r == 3) {
                    touchVisible = !touchVisible
                    joyId = -1
                } else if (r == 1 && touchVisible && joyId < 0) {
                    joyId = e.getPointerId(ai)
                    joyX0 = e.getX(ai); joyY0 = e.getY(ai); joyX = joyX0; joyY = joyY0
                }
            }
            MotionEvent.ACTION_MOVE -> {
                val i = e.findPointerIndex(joyId)
                if (i >= 0) { joyX = e.getX(i); joyY = e.getY(i) }
            }
            MotionEvent.ACTION_POINTER_UP -> if (e.getPointerId(ai) == joyId) joyId = -1
            MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> joyId = -1
        }
        var mask = 0
        val ending = act == MotionEvent.ACTION_UP || act == MotionEvent.ACTION_CANCEL
        if (touchVisible && !ending) {
            for (i in 0 until e.pointerCount) {
                if (act == MotionEvent.ACTION_POINTER_UP && i == ai) continue
                if (e.getPointerId(i) == joyId) continue
                val px = e.getX(i); val py = e.getY(i)
                if (region(px, py) != 2) continue
                val u = (px % half) / half
                val v = py / h
                val bx = floatArrayOf(0.84f, 0.66f, 0.84f)
                val by = floatArrayOf(0.62f, 0.76f, 0.88f)
                var best = 0
                var bd = 9f
                for (k in 0..2) {
                    val d = (u - bx[k]) * (u - bx[k]) + (v - by[k]) * (v - by[k])
                    if (d < bd) { bd = d; best = k }
                }
                mask = mask or (1 shl best)
            }
        }
        var jx = 0f
        var jy = 0f
        if (joyId >= 0 && touchVisible) {
            val rad = 0.16f * h
            jx = (joyX - joyX0) / rad
            jy = -(joyY - joyY0) / rad
            val len = Math.sqrt((jx * jx + jy * jy).toDouble()).toFloat()
            if (len > 1f) { jx /= len; jy /= len }
        }
        sendTouchControls(jx, jy, mask)
    }

    override fun onTouchEvent(event: MotionEvent?): Boolean {
        if (event != null && touchMono && nativeHandle != 0L) {
            handleMonoTouch(event)
            return true
        }
        if (event?.action == MotionEvent.ACTION_DOWN && nativeHandle != 0L) {
            VrNativeBridge.nativeOnTrigger(nativeHandle)
            return true
        }
        return super.onTouchEvent(event)
    }

    // Controles compatibles: mandos Bluetooth, botones multimedia / volumen del celular
    override fun onKeyDown(keyCode: Int, event: KeyEvent?): Boolean {
        if (nativeHandle == 0L) return super.onKeyDown(keyCode, event)
        return when (keyCode) {
            KeyEvent.KEYCODE_BUTTON_A,
            KeyEvent.KEYCODE_DPAD_CENTER,
            KeyEvent.KEYCODE_ENTER,
            KeyEvent.KEYCODE_VOLUME_UP -> {
                VrNativeBridge.nativeOnTrigger(nativeHandle)
                true
            }
            KeyEvent.KEYCODE_BUTTON_Y,
            KeyEvent.KEYCODE_VOLUME_DOWN -> {
                VrNativeBridge.nativeRecenter(nativeHandle)
                true
            }
            KeyEvent.KEYCODE_BUTTON_B -> {
                glSurfaceView.queueEvent {
                    VrNativeBridge.nativeOnBack(nativeHandle)
                    texturesDirty = true
                }
                true
            }
            else -> super.onKeyDown(keyCode, event)
        }
    }

    override fun onSurfaceCreated(gl: GL10?, config: EGLConfig?) {
        if (nativeHandle == 0L) return
        VrNativeBridge.nativeOnSurfaceCreated(nativeHandle)
        refreshAllMenuTexturesOnGlThread()
    }

    override fun onSurfaceChanged(gl: GL10?, width: Int, height: Int) {
        if (nativeHandle == 0L) return
        VrNativeBridge.nativeOnSurfaceChanged(nativeHandle, width, height)
    }

    override fun onDrawFrame(gl: GL10?) {
        if (nativeHandle == 0L) return

        val action = VrNativeBridge.nativeOnDrawFrame(nativeHandle)
        if (texturesDirty) {
            refreshAllMenuTexturesOnGlThread()
            texturesDirty = false
        }
        var webEv = VrNativeBridge.nativePollWebEvent(nativeHandle)
        var webCount = 0
        while (webEv != null && webCount < 16) {
            val ev: String = webEv
            if (ev.startsWith("hands:")) {
                handTracker?.setNumHands(ev.substring(6).toIntOrNull() ?: 1)
            } else if (ev.startsWith("scr:")) {
                val parts = ev.substring(4).split("|")
                if (parts.size >= 4) {
                    VrMenuTextureFactory.uploadLobbyScreen(
                        nativeHandle, parts[0].toIntOrNull() ?: 0, parts[1].toIntOrNull() ?: -1,
                        parts[2], parts[3].toIntOrNull() ?: 0
                    )
                }
            } else if (ev.startsWith("cus:")) {
                val parts = ev.substring(4).split("|")
                if (parts.size >= 3) {
                    VrMenuTextureFactory.uploadCustomScreen(
                        nativeHandle, parts[0].toIntOrNull() ?: 0, parts[1].toIntOrNull() ?: 0, parts[2].toIntOrNull() ?: -1
                    )
                }
            } else if (ev.startsWith("col:")) {
                val parts = ev.substring(4).split("|")
                if (parts.size >= 2) {
                    vrPreferences.furColor = parts[0].toIntOrNull() ?: 0
                    vrPreferences.chestColor = parts[1].toIntOrNull() ?: 0
                }
            } else if (ev.startsWith("snd:")) {
                playUiSound(if (ev == "snd:k") 0 else 1)
            } else if (ev.startsWith("touch:")) {
                touchMono = ev == "touch:1"
                if (touchMono) VrNativeBridge.nativeSetAppearance(nativeHandle, vrPreferences.furColor, vrPreferences.chestColor)
                touchVisible = true
                joyId = -1
                sendTouchControls(0f, 0f, 0)
            } else {
                runOnUiThread { webPanel?.handle(ev) }
            }
            webCount++
            webEv = VrNativeBridge.nativePollWebEvent(nativeHandle)
        }
        if (action != VrNativeBridge.ACTION_NONE) {
            handleEngineActionOnGlThread(action)
        }
    }

    private fun handleEngineActionOnGlThread(action: Int) {
        when (action) {
            VrNativeBridge.ACTION_SCAN_CARDBOARD_QR -> {
                runOnUiThread { requestQrScanner() }
            }
            VrNativeBridge.ACTION_IPD_DECREASE,
            VrNativeBridge.ACTION_IPD_INCREASE,
            VrNativeBridge.ACTION_SCALE_DECREASE,
            VrNativeBridge.ACTION_SCALE_INCREASE,
            VrNativeBridge.ACTION_RESET_CALIBRATION -> {
                vrPreferences.ipdOffsetMm = VrNativeBridge.nativeGetIpdOffsetMm(nativeHandle)
                vrPreferences.menuScale = VrNativeBridge.nativeGetMenuScale(nativeHandle)
                VrMenuTextureFactory.uploadSettingsBars(
                    nativeHandle,
                    VrNativeBridge.nativeGetIpdOffsetMm(nativeHandle),
                    VrNativeBridge.nativeGetMenuScale(nativeHandle)
                )
            }
            VrNativeBridge.ACTION_SECTION_CHANGED -> {
            }
        }
    }

    private fun refreshAllMenuTexturesOnGlThread() {
        if (nativeHandle == 0L) return
        VrMenuTextureFactory.uploadAllTextures(
            nativeHandle = nativeHandle,
            activeSection = VrNativeBridge.nativeGetActiveSection(nativeHandle),
            ipdOffsetMm = VrNativeBridge.nativeGetIpdOffsetMm(nativeHandle),
            menuScale = VrNativeBridge.nativeGetMenuScale(nativeHandle),
            hasSavedQrProfile = VrNativeBridge.nativeHasSavedQrProfile(nativeHandle),
            hasGyroscope = hasGyroscope
        )
        webPanel?.uploadStatic()
    }

    private fun requestQrScanner() {
        if (ContextCompat.checkSelfPermission(this, Manifest.permission.CAMERA)
            != PackageManager.PERMISSION_GRANTED
        ) {
            ActivityCompat.requestPermissions(
                this,
                arrayOf(Manifest.permission.CAMERA),
                CAMERA_PERMISSION_REQUEST_CODE
            )
            return
        }
        if (nativeHandle != 0L) {
            VrNativeBridge.nativeScanCardboardQr(nativeHandle)
        }
    }

    override fun onRequestPermissionsResult(
        requestCode: Int,
        permissions: Array<out String>,
        grantResults: IntArray
    ) {
        super.onRequestPermissionsResult(requestCode, permissions, grantResults)
        if (requestCode == CAMERA_PERMISSION_REQUEST_CODE &&
            grantResults.isNotEmpty() &&
            grantResults[0] == PackageManager.PERMISSION_GRANTED &&
            nativeHandle != 0L
        ) {
            VrNativeBridge.nativeScanCardboardQr(nativeHandle)
        }
    }

    private fun enterImmersiveVrMode() {
        val controller = WindowCompat.getInsetsController(window, window.decorView)
        controller.systemBarsBehavior =
            WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
        controller.hide(WindowInsetsCompat.Type.systemBars())
    }

    private companion object {
        const val CAMERA_PERMISSION_REQUEST_CODE = 2001
    }
}
