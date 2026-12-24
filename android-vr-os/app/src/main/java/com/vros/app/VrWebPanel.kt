package com.vros.app

import android.annotation.SuppressLint
import android.app.Activity
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.graphics.Typeface
import android.os.Handler
import android.os.Looper
import android.os.SystemClock
import android.view.MotionEvent
import android.view.View
import android.webkit.CookieManager
import android.webkit.WebChromeClient
import android.webkit.WebView
import android.webkit.WebViewClient
import android.widget.FrameLayout
import java.net.URLEncoder
import java.nio.ByteBuffer

/**
 * Navegador dentro de VR: una WebView escondida detras de la vista 3D se dibuja a una textura,
 * mas una barra superior y un teclado dibujados aca. La parte nativa manda los toques por eventos de texto.
 */
class VrWebPanel(
    private val activity: Activity,
    private val container: FrameLayout,
    private val uploader: (Int, Int, Int, ByteArray) -> Unit
) {
    private val handler = Handler(Looper.getMainLooper())
    private var webView: WebView? = null
    private var active = false
    private var site = 1
    private var loadedSite = 0
    private val typed = StringBuilder()
    private val pageBitmap = Bitmap.createBitmap(PAGE_W, PAGE_H, Bitmap.Config.ARGB_8888)
    private val pageCanvas = Canvas(pageBitmap)
    private val bufA = ByteArray(PAGE_W * PAGE_H * 4)
    private val bufB = ByteArray(PAGE_W * PAGE_H * 4)
    private var useA = true

    private val renderTick = object : Runnable {
        override fun run() {
            if (!active) return
            val wv = webView
            if (wv != null) {
                try {
                    pageCanvas.drawColor(Color.WHITE)
                    wv.draw(pageCanvas)
                    val arr = if (useA) bufA else bufB
                    useA = !useA
                    pageBitmap.copyPixelsToBuffer(ByteBuffer.wrap(arr))
                    uploader(SLOT_PAGE, PAGE_W, PAGE_H, arr)
                    hideKeyboard(wv)
                } catch (e: Throwable) {
                    android.util.Log.e("VROS_WEB", "Error dibujando la pagina", e)
                }
            }
            handler.postDelayed(this, 90L)
        }
    }

    @SuppressLint("SetJavaScriptEnabled")
    private fun ensureWebView(): WebView {
        val existing = webView
        if (existing != null) return existing
        val wv = WebView(activity)
        wv.setLayerType(View.LAYER_TYPE_SOFTWARE, null)
        wv.isFocusable = false
        wv.isFocusableInTouchMode = false
        activity.window.setSoftInputMode(android.view.WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_HIDDEN)
        val st = wv.settings
        st.javaScriptEnabled = true
        st.domStorageEnabled = true
        st.mediaPlaybackRequiresUserGesture = false
        st.loadWithOverviewMode = true
        st.useWideViewPort = true
        st.userAgentString = "Mozilla/5.0 (Linux; Android 13; Pixel 7) AppleWebKit/537.36 " +
            "(KHTML, like Gecko) Chrome/124.0.0.0 Mobile Safari/537.36"
        CookieManager.getInstance().setAcceptCookie(true)
        CookieManager.getInstance().setAcceptThirdPartyCookies(wv, true)
        wv.webViewClient = WebViewClient()
        wv.webChromeClient = WebChromeClient()
        container.addView(wv, 0, FrameLayout.LayoutParams(PAGE_W, PAGE_H))
        webView = wv
        return wv
    }

    private fun homeUrl(s: Int): String =
        if (s == 2) "https://m.youtube.com/" else "https://www.google.com/"

    fun open(newSite: Int) {
        site = newSite
        val wv = ensureWebView()
        wv.visibility = View.VISIBLE
        wv.onResume()
        if (loadedSite != site) {
            loadedSite = site
            wv.loadUrl(homeUrl(site))
        }
        typed.setLength(0)
        active = true
        drawBar()
        handler.removeCallbacks(renderTick)
        handler.post(renderTick)
    }

    fun close() {
        active = false
        handler.removeCallbacks(renderTick)
        webView?.onPause()
    }

    fun destroy() {
        active = false
        handler.removeCallbacks(renderTick)
        val wv = webView
        if (wv != null) {
            container.removeView(wv)
            wv.destroy()
        }
        webView = null
    }

    /** Se llama desde el hilo de la UI con cada evento que manda la parte nativa. */
    fun handle(ev: String) {
        val wv = webView
        when {
            ev == "open:google" -> open(1)
            ev == "open:youtube" -> open(2)
            ev == "close" -> close()
            ev == "site:google" -> open(1)
            ev == "site:youtube" -> open(2)
            ev == "back" -> if (wv != null && wv.canGoBack()) wv.goBack()
            ev == "scroll:up" -> wv?.evaluateJavascript("window.scrollBy(0,-320)", null)
            ev == "scroll:down" -> wv?.evaluateJavascript("window.scrollBy(0,320)", null)
            ev == "bksp" -> {
                if (typed.isNotEmpty()) typed.deleteCharAt(typed.length - 1)
                drawBar()
            }
            ev == "enter" -> submit()
            ev.startsWith("txt:") -> {
                typed.append(ev.substring(4))
                drawBar()
            }
            ev.startsWith("tap:") -> tap(ev.substring(4))
        }
    }

    private fun submit() {
        val q = typed.toString().trim()
        if (q.isEmpty()) return
        val url = if (!q.contains(' ') && q.contains('.')) {
            if (q.startsWith("http")) q else "https://$q"
        } else if (site == 2) {
            "https://m.youtube.com/results?search_query=" + URLEncoder.encode(q, "UTF-8")
        } else {
            "https://www.google.com/search?q=" + URLEncoder.encode(q, "UTF-8")
        }
        ensureWebView().loadUrl(url)
        typed.setLength(0)
        drawBar()
    }

    private fun tap(arg: String) {
        val wv = webView ?: return
        val parts = arg.split(",")
        val u = parts.getOrNull(0)?.toFloatOrNull() ?: return
        val v = parts.getOrNull(1)?.toFloatOrNull() ?: return
        val x = u * PAGE_W
        val y = v * PAGE_H
        val t = SystemClock.uptimeMillis()
        val down = MotionEvent.obtain(t, t, MotionEvent.ACTION_DOWN, x, y, 0)
        wv.dispatchTouchEvent(down)
        down.recycle()
        handler.postDelayed({
            val t2 = SystemClock.uptimeMillis()
            val up = MotionEvent.obtain(t, t2, MotionEvent.ACTION_UP, x, y, 0)
            wv.dispatchTouchEvent(up)
            up.recycle()
            hideKeyboard(wv)
        }, 70L)
    }

    private fun hideKeyboard(wv: View) {
        wv.clearFocus()
        val imm = activity.getSystemService(android.content.Context.INPUT_METHOD_SERVICE) as android.view.inputmethod.InputMethodManager
        imm.hideSoftInputFromWindow(wv.windowToken, 0)
    }

    /** Texturas fijas (barra y teclado); se vuelven a subir cuando se recrea el contexto GL. */
    fun uploadStatic() {
        drawKeys()
        drawBar()
    }

    private fun pushBitmap(slot: Int, bmp: Bitmap) {
        val arr = ByteArray(bmp.byteCount)
        bmp.copyPixelsToBuffer(ByteBuffer.wrap(arr))
        uploader(slot, bmp.width, bmp.height, arr)
        bmp.recycle()
    }

    private fun drawFit(c: Canvas, s: String, x: Float, baseline: Float, maxW: Float, p: Paint, size: Float) {
        p.textSize = size
        val tw = p.measureText(s)
        if (tw > maxW) p.textSize = size * maxW / tw
        c.drawText(s, x, baseline, p)
    }

    private fun drawBar() {
        val w = 1024
        val h = 85
        val bmp = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888)
        val c = Canvas(bmp)
        val fill = Paint(Paint.ANTI_ALIAS_FLAG)
        val line = Paint(Paint.ANTI_ALIAS_FLAG).apply {
            style = Paint.Style.STROKE
            strokeWidth = 3f
            color = Color.rgb(34, 211, 238)
        }
        val text = Paint(Paint.ANTI_ALIAS_FLAG).apply {
            typeface = Typeface.create(Typeface.SANS_SERIF, Typeface.BOLD)
        }
        for (i in BAR_LABELS.indices) {
            val r = RectF(BAR_X0[i] * w + 3f, 4f, BAR_X1[i] * w - 3f, h - 4f)
            val isField = i == 3
            val selected = (i == 1 && site == 1) || (i == 2 && site == 2)
            fill.color = when {
                isField -> Color.argb(245, 255, 255, 255)
                selected -> Color.rgb(8, 145, 178)
                else -> Color.argb(235, 11, 18, 34)
            }
            c.drawRoundRect(r, 16f, 16f, fill)
            if (!isField) c.drawRoundRect(r, 16f, 16f, line)
            if (isField) {
                text.textAlign = Paint.Align.LEFT
                text.color = if (typed.isEmpty()) Color.rgb(100, 116, 139) else Color.rgb(15, 23, 42)
                var shown = if (typed.isEmpty()) "Escribi y toca Buscar" else typed.toString() + "|"
                val maxW = r.width() - 28f
                text.textSize = 34f
                while (shown.length > 1 && text.measureText(shown) > maxW) shown = shown.substring(1)
                c.drawText(shown, r.left + 14f, h * 0.66f, text)
            } else {
                text.textAlign = Paint.Align.CENTER
                text.color = Color.rgb(241, 245, 249)
                drawFit(c, BAR_LABELS[i], r.centerX(), h * 0.66f, r.width() - 12f, text, 30f)
            }
        }
        pushBitmap(SLOT_BAR, bmp)
    }

    private fun drawKeys() {
        val w = 1024
        val h = 372
        val bmp = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888)
        val c = Canvas(bmp)
        val fill = Paint(Paint.ANTI_ALIAS_FLAG)
        val line = Paint(Paint.ANTI_ALIAS_FLAG).apply {
            style = Paint.Style.STROKE
            strokeWidth = 3f
            color = Color.rgb(42, 66, 105)
        }
        val text = Paint(Paint.ANTI_ALIAS_FLAG).apply {
            typeface = Typeface.create(Typeface.SANS_SERIF, Typeface.BOLD)
            textAlign = Paint.Align.CENTER
            color = Color.rgb(241, 245, 249)
        }
        val unit = w / 11f
        val rowH = h / 5f
        for ((r, row) in KEY_ROWS.withIndex()) {
            var x = 0f
            for ((label, width) in row) {
                val rect = RectF(x * unit + 4f, r * rowH + 4f, (x + width) * unit - 4f, (r + 1) * rowH - 4f)
                val special = label.length > 1
                fill.color = if (special) Color.argb(245, 20, 38, 68) else Color.argb(240, 11, 18, 34)
                c.drawRoundRect(rect, 14f, 14f, fill)
                c.drawRoundRect(rect, 14f, 14f, line)
                val shown = if (label == "<") "Borrar" else label
                drawFit(c, shown, rect.centerX(), rect.centerY() + 15f, rect.width() - 10f, text, 46f)
                x += width
            }
        }
        pushBitmap(SLOT_KEYS, bmp)
    }

    companion object {
        const val SLOT_PAGE = 32
        const val SLOT_BAR = 33
        const val SLOT_KEYS = 34
        const val PAGE_W = 1024
        const val PAGE_H = 640

        private val BAR_LABELS = listOf("Atras", "Google", "YouTube", "", "Subir", "Bajar", "Cerrar")
        private val BAR_X0 = floatArrayOf(0.000f, 0.095f, 0.235f, 0.385f, 0.750f, 0.835f, 0.920f)
        private val BAR_X1 = floatArrayOf(0.090f, 0.230f, 0.380f, 0.745f, 0.830f, 0.915f, 1.000f)

        // Mismo orden y anchos que el teclado de la parte nativa
        private val KEY_ROWS: List<List<Pair<String, Float>>> = listOf(
            "1234567890<".map { it.toString() to 1.0f },
            "qwertyuiop".map { it.toString() to 1.1f },
            "asdfghjkl\u00f1".map { it.toString() to 1.1f },
            "zxcvbnm,.-".map { it.toString() to 1.1f },
            listOf(".com" to 2.5f, "espacio" to 5.0f, "/" to 1.5f, "Buscar" to 2.0f)
        )
    }
}
