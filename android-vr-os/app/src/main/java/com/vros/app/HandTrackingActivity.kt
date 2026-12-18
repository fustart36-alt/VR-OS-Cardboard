package com.vros.app

import android.Manifest
import android.content.pm.PackageManager
import android.os.Bundle
import android.widget.TextView
import androidx.camera.core.CameraSelector
import androidx.camera.core.ImageAnalysis
import androidx.camera.core.Preview
import androidx.camera.core.ImageProxy
import androidx.camera.lifecycle.ProcessCameraProvider
import androidx.camera.view.PreviewView
import androidx.core.app.ActivityCompat
import androidx.core.content.ContextCompat
import androidx.appcompat.app.AppCompatActivity
import java.util.concurrent.Executors

class HandTrackingActivity : AppCompatActivity() {
    private lateinit var preview: PreviewView
    private lateinit var status: TextView
    private lateinit var tracker: HandTracker
    private val executor = Executors.newSingleThreadExecutor()

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)

        preview = PreviewView(this)
        status = TextView(this).apply {
            text = "Buscando manos..."
            textSize = 20f
            setTextColor(android.graphics.Color.WHITE)
            setBackgroundColor(android.graphics.Color.BLACK)
            setPadding(20, 20, 20, 20)
        }

        val layout = android.widget.FrameLayout(this)
        layout.addView(preview)
        layout.addView(status)
        setContentView(layout)

        tracker = HandTracker(this)

        if (ContextCompat.checkSelfPermission(this, Manifest.permission.CAMERA)
            == PackageManager.PERMISSION_GRANTED) {
            startCamera()
        } else {
            ActivityCompat.requestPermissions(
                this, arrayOf(Manifest.permission.CAMERA), 100
            )
        }
    }

    override fun onRequestPermissionsResult(
        requestCode: Int, permissions: Array<out String>, grantResults: IntArray
    ) {
        super.onRequestPermissionsResult(requestCode, permissions, grantResults)
        if (requestCode == 100 && grantResults.isNotEmpty() &&
            grantResults[0] == PackageManager.PERMISSION_GRANTED) {
            startCamera()
        }
    }

    private fun startCamera() {
        val future = ProcessCameraProvider.getInstance(this)
        future.addListener({
            val provider = future.get()
            val analysis = ImageAnalysis.Builder()
                .setBackpressureStrategy(ImageAnalysis.STRATEGY_KEEP_ONLY_LATEST)
                .build()

            analysis.setAnalyzer(executor) { image -> analyze(image) }

            val cameraPreview = Preview.Builder().build()
            cameraPreview.setSurfaceProvider(preview.surfaceProvider)

            provider.unbindAll()
            provider.bindToLifecycle(
                this, CameraSelector.DEFAULT_FRONT_CAMERA,
                cameraPreview, analysis
            )
        }, ContextCompat.getMainExecutor(this))
    }

    private fun analyze(image: ImageProxy) {
        try {
            val bitmap = image.toBitmap()
            val result = tracker.detect(bitmap)
            val count = result.landmarks().size
            runOnUiThread {
                status.text = if (count == 0) {
                    "No se detectan manos"
                } else {
                    "Manos detectadas: $count"
                }
            }
            bitmap.recycle()
        } catch (e: Exception) {
            runOnUiThread { status.text = "Error al analizar la cámara" }
        } finally {
            image.close()
        }
    }

    override fun onDestroy() {
        super.onDestroy()
        executor.shutdown()
        if (::tracker.isInitialized) tracker.close()
    }
}
