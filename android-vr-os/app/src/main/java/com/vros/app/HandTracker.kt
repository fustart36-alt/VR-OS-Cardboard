package com.vros.app

import android.content.Context
import android.graphics.Bitmap
import com.google.mediapipe.framework.image.BitmapImageBuilder
import com.google.mediapipe.tasks.core.BaseOptions
import com.google.mediapipe.tasks.core.Delegate
import com.google.mediapipe.tasks.vision.core.RunningMode
import com.google.mediapipe.tasks.vision.handlandmarker.HandLandmarker
import com.google.mediapipe.tasks.vision.handlandmarker.HandLandmarkerResult

class HandTracker(private val context: Context) {

    private var detector: HandLandmarker? = null
    private var usingGpu = true
    private var lastTimestampMs = 0L
    @Volatile private var numHands = 1
    @Volatile private var rebuild = false

    fun setNumHands(n: Int) {
        val v = if (n >= 2) 2 else 1
        if (v != numHands) {
            numHands = v
            rebuild = true
        }
    }

    private fun build(delegate: Delegate): HandLandmarker {
        val options = HandLandmarker.HandLandmarkerOptions.builder()
            .setBaseOptions(
                BaseOptions.builder()
                    .setModelAssetPath("hand_landmarker.task")
                    .setDelegate(delegate)
                    .build()
            )
            .setRunningMode(RunningMode.VIDEO)
            .setNumHands(numHands)
            .setMinHandDetectionConfidence(0.25f)
            .setMinHandPresenceConfidence(0.5f)
            .setMinTrackingConfidence(0.3f)
            .build()
        return HandLandmarker.createFromOptions(context, options)
    }

    // Se crea en el mismo hilo que analiza las imagenes (la GPU lo necesita); si la GPU falla, usa CPU.
    private fun ensureDetector(): HandLandmarker {
        detector?.let { return it }
        val d = try {
            build(Delegate.GPU)
        } catch (e: Throwable) {
            usingGpu = false
            build(Delegate.CPU)
        }
        detector = d
        return d
    }

    fun detect(bitmap: Bitmap): HandLandmarkerResult {
        if (rebuild) {
            rebuild = false
            try { detector?.close() } catch (_: Throwable) {}
            detector = null
        }
        val image = BitmapImageBuilder(bitmap).build()
        var ts = android.os.SystemClock.uptimeMillis()
        if (ts <= lastTimestampMs) ts = lastTimestampMs + 1
        lastTimestampMs = ts
        return try {
            ensureDetector().detectForVideo(image, ts)
        } catch (e: Throwable) {
            if (!usingGpu) throw e
            usingGpu = false
            try { detector?.close() } catch (ignorado: Throwable) {}
            detector = build(Delegate.CPU)
            lastTimestampMs = ts + 1
            detector!!.detectForVideo(image, ts + 1)
        }
    }

    fun close() {
        try { detector?.close() } catch (ignorado: Throwable) {}
        detector = null
    }
}
