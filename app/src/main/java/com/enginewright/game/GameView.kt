package com.enginewright.game

import android.annotation.SuppressLint
import android.content.Context
import android.opengl.GLSurfaceView
import android.view.MotionEvent
import javax.microedition.khronos.egl.EGL10
import javax.microedition.khronos.egl.EGLConfig
import javax.microedition.khronos.egl.EGLDisplay
import javax.microedition.khronos.opengles.GL10
import kotlin.math.abs
import kotlin.math.hypot

/** OpenGL ES 3 surface hosting the native renderer, with orbit / pinch / pan / tap gestures. */
@SuppressLint("ViewConstructor")
class GameView(ctx: Context, private val onEvents: (List<String>) -> Unit) : GLSurfaceView(ctx) {

    var renderScale = 0.85f
        set(v) {
            field = v
            applyScale()
        }

    init {
        setEGLContextClientVersion(3)
        setEGLConfigChooser(MsaaChooser())
        preserveEGLContextOnPause = true
        setRenderer(object : Renderer {
            override fun onSurfaceCreated(gl: GL10?, config: EGLConfig?) = Native.onSurfaceCreated()
            override fun onSurfaceChanged(gl: GL10?, w: Int, h: Int) = Native.onSurfaceChanged(w, h)
            override fun onDrawFrame(gl: GL10?) {
                val s = Native.onDrawFrame(System.nanoTime() / 1e9) ?: return
                val list = s.split('\n').filter { it.isNotEmpty() }
                if (list.isNotEmpty()) post { onEvents(list) }
            }
        })
        renderMode = RENDERMODE_CONTINUOUSLY
    }

    fun cmd(c: String, a: String = "", v: Float = 0f) = queueEvent { Native.command(c, a, v) }

    override fun onSizeChanged(w: Int, h: Int, oldw: Int, oldh: Int) {
        super.onSizeChanged(w, h, oldw, oldh)
        applyScale()
    }

    private fun applyScale() {
        if (width > 0 && height > 0) holder.setFixedSize((width * renderScale).toInt(), (height * renderScale).toInt())
    }

    // ---------------------------------------------------------------- gestures
    private var lastX = 0f
    private var lastY = 0f
    private var downX = 0f
    private var downY = 0f
    private var downTime = 0L
    private var moved = false
    private var multi = false
    private var lastDist = 0f
    private var lastMidX = 0f
    private var lastMidY = 0f
    private var lastTap = 0L
    private val slop = 12f * resources.displayMetrics.density

    private fun send(type: Int, x: Float, y: Float) = queueEvent { Native.touch(type, x, y) }

    @SuppressLint("ClickableViewAccessibility")
    override fun onTouchEvent(e: MotionEvent): Boolean {
        val h = height.coerceAtLeast(1).toFloat()
        when (e.actionMasked) {
            MotionEvent.ACTION_DOWN -> {
                lastX = e.x; lastY = e.y; downX = e.x; downY = e.y
                downTime = e.eventTime; moved = false; multi = false
                send(5, 0f, 0f)
            }
            MotionEvent.ACTION_POINTER_DOWN -> {
                if (e.pointerCount >= 2) {
                    multi = true; moved = true
                    lastDist = dist(e); lastMidX = midX(e); lastMidY = midY(e)
                }
            }
            MotionEvent.ACTION_MOVE -> {
                if (!multi && e.pointerCount == 1) {
                    if (abs(e.x - downX) + abs(e.y - downY) > slop) moved = true
                    if (moved) send(0, (e.x - lastX) / h, (e.y - lastY) / h)
                    lastX = e.x; lastY = e.y
                } else if (e.pointerCount >= 2) {
                    val d = dist(e)
                    if (lastDist > 1f && d > 1f) send(1, d / lastDist, 0f)
                    val mx = midX(e); val my = midY(e)
                    send(2, (mx - lastMidX) / h, (my - lastMidY) / h)
                    lastDist = d; lastMidX = mx; lastMidY = my
                }
            }
            MotionEvent.ACTION_POINTER_UP -> {
                val keep = if (e.actionIndex == 0) 1 else 0
                if (keep < e.pointerCount) { lastX = e.getX(keep); lastY = e.getY(keep) }
            }
            MotionEvent.ACTION_UP -> {
                send(6, 0f, 0f)
                if (!moved && !multi && e.eventTime - downTime < 350) {
                    if (e.eventTime - lastTap < 280) send(4, 0f, 0f)
                    else send(3, e.x / width.coerceAtLeast(1), e.y / h)
                    lastTap = e.eventTime
                }
            }
        }
        return true
    }

    private fun dist(e: MotionEvent) = hypot(e.getX(0) - e.getX(1), e.getY(0) - e.getY(1))
    private fun midX(e: MotionEvent) = (e.getX(0) + e.getX(1)) * 0.5f
    private fun midY(e: MotionEvent) = (e.getY(0) + e.getY(1)) * 0.5f

    /** Prefers 4x MSAA with a 24-bit depth buffer, falling back gracefully. */
    private class MsaaChooser : EGLConfigChooser {
        override fun chooseConfig(egl: EGL10, display: EGLDisplay): EGLConfig {
            val es3 = 0x40
            val attempts = listOf(
                intArrayOf(EGL10.EGL_RED_SIZE, 8, EGL10.EGL_GREEN_SIZE, 8, EGL10.EGL_BLUE_SIZE, 8, EGL10.EGL_DEPTH_SIZE, 24,
                    EGL10.EGL_RENDERABLE_TYPE, es3, EGL10.EGL_SAMPLE_BUFFERS, 1, EGL10.EGL_SAMPLES, 4, EGL10.EGL_NONE),
                intArrayOf(EGL10.EGL_RED_SIZE, 8, EGL10.EGL_GREEN_SIZE, 8, EGL10.EGL_BLUE_SIZE, 8, EGL10.EGL_DEPTH_SIZE, 16,
                    EGL10.EGL_RENDERABLE_TYPE, es3, EGL10.EGL_SAMPLE_BUFFERS, 1, EGL10.EGL_SAMPLES, 4, EGL10.EGL_NONE),
                intArrayOf(EGL10.EGL_RED_SIZE, 8, EGL10.EGL_GREEN_SIZE, 8, EGL10.EGL_BLUE_SIZE, 8, EGL10.EGL_DEPTH_SIZE, 24,
                    EGL10.EGL_RENDERABLE_TYPE, es3, EGL10.EGL_NONE),
                intArrayOf(EGL10.EGL_RED_SIZE, 5, EGL10.EGL_GREEN_SIZE, 6, EGL10.EGL_BLUE_SIZE, 5, EGL10.EGL_DEPTH_SIZE, 16,
                    EGL10.EGL_RENDERABLE_TYPE, es3, EGL10.EGL_NONE),
            )
            for (a in attempts) {
                val num = IntArray(1)
                if (egl.eglChooseConfig(display, a, null, 0, num) && num[0] > 0) {
                    val cfgs = arrayOfNulls<EGLConfig>(num[0])
                    egl.eglChooseConfig(display, a, cfgs, num[0], num)
                    cfgs.firstOrNull { it != null }?.let { return it }
                }
            }
            throw IllegalStateException("No OpenGL ES 3 config available")
        }
    }
}
