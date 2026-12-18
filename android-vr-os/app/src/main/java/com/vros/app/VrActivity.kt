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

    private var handTracker: HandTracker? = null
    private val handCameraExecutor = Executors.newSingleThreadExecutor()
    private val handPermission = registerForActivityResult(
        ActivityResultContracts.RequestPermission()
    ) { granted -> if (granted) initializeHandTracking() }

    private var hasGyroscope: Boolean = false
    private var texturesDirty: Boolean = true

    private var handDetectionToastShown = false
    private var frameDiagnosticShown = false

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
            val analysis = ImageAnalysis.Builder()
                .setOutputImageFormat(ImageAnalysis.OUTPUT_IMAGE_FORMAT_RGBA_8888)
                .setBackpressureStrategy(ImageAnalysis.STRATEGY_KEEP_ONLY_LATEST)
                .build()
            analysis.setAnalyzer(handCameraExecutor) { image -> analyzeHandFrame(image) }
            provider.unbindAll()
            provider.bindToLifecycle(this, CameraSelector.DEFAULT_FRONT_CAMERA, analysis)
            runOnUiThread {
                android.widget.Toast.makeText(this, "CÁMARA CONECTADA", android.widget.Toast.LENGTH_LONG).show()
            }
        }, ContextCompat.getMainExecutor(this))
    }

    private fun analyzeHandFrame(image: ImageProxy) {
        try {
            val plane = image.planes[0]
            val source = plane.buffer.duplicate()
            val packed = ByteArray(image.width * image.height * 4)
            for (y in 0 until image.height) {
                source.position(y * plane.rowStride)
                source.get(packed, y * image.width * 4, image.width * 4)
            }
            val bitmap = Bitmap.createBitmap(
                image.width, image.height, Bitmap.Config.ARGB_8888
            )
            bitmap.copyPixelsFromBuffer(ByteBuffer.wrap(packed))
            if (!frameDiagnosticShown) {
                frameDiagnosticShown = true
                runOnUiThread {
                    android.widget.Toast.makeText(this, "IMAGEN RECIBIDA", android.widget.Toast.LENGTH_LONG).show()
                }
            }
            val rotation = image.imageInfo.rotationDegrees
            val matrix = android.graphics.Matrix().apply {
                postRotate(rotation.toFloat())
            }
            val uprightBitmap = if (rotation != 0) {
                Bitmap.createBitmap(bitmap, 0, 0, bitmap.width, bitmap.height, matrix, true)
            } else bitmap
            val result = handTracker?.detect(uprightBitmap)
            if (uprightBitmap !== bitmap) uprightBitmap.recycle()
            if (result != null && result.landmarks().isNotEmpty()) {
                if (!handDetectionToastShown) {
                      handDetectionToastShown = true
                      runOnUiThread {
                          android.widget.Toast.makeText(this, "MANOS DETECTADAS", android.widget.Toast.LENGTH_LONG).show()
                      }
                  }
            }
            val detected = result?.landmarks()?.take(2) ?: emptyList()
            val points = FloatArray(detected.size * 63)
            var index = 0
            for (hand in detected) {
                for (landmark in hand) {
                    points[index++] = landmark.x()
                    points[index++] = landmark.y()
                    points[index++] = landmark.z()
                }
            }
            if (nativeHandle != 0L) {
                VrNativeBridge.nativeSetHandLandmarks(nativeHandle, points)
            }
            bitmap.recycle()
        } catch (e: Throwable) {
            android.util.Log.e("VROS_HAND", "Error procesando cámara o manos", e)
            runOnUiThread { android.widget.Toast.makeText(this, "Error de seguimiento: ${e.message}", android.widget.Toast.LENGTH_LONG).show() }
        } finally {
            image.close()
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
    override fun onTouchEvent(event: MotionEvent?): Boolean {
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
                refreshAllMenuTexturesOnGlThread()
            }
            VrNativeBridge.ACTION_SECTION_CHANGED -> {
                refreshAllMenuTexturesOnGlThread()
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
