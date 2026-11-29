package com.enginewright.game

import android.app.Activity
import android.os.Build
import android.os.Bundle
import android.view.Choreographer
import android.view.Gravity
import android.view.HapticFeedbackConstants
import android.view.View
import android.view.WindowInsets
import android.view.WindowInsetsController
import android.view.WindowManager
import android.widget.FrameLayout
import android.widget.LinearLayout
import org.json.JSONObject

/** Base class for full-screen UI layers drawn over the 3D view. */
abstract class Screen(val act: MainActivity) {
    abstract val root: View
    /** Ambient music level for this screen (0..1) and engine sound level. */
    open val music = 0.6f
    open val engineGain = 1f
    open fun onShow() {}
    open fun onHide() {}
    open fun onEvent(t: String, o: JSONObject) {}
    open fun tick(tel: FloatArray) {}
    open fun onBack(): Boolean = false
}

class MainActivity : Activity() {
    lateinit var game: GameView
    lateinit var profile: Profile
    lateinit var catalog: List<EngineInfo>
    lateinit var labels: LabelOverlay
    private lateinit var ui: FrameLayout
    private lateinit var dialogLayer: FrameLayout
    private lateinit var toastBox: LinearLayout
    var screen: Screen? = null
        private set
    private val tel = FloatArray(Native.T_COUNT + 8)
    private var frameCount = 0L
    private var dialogClose: (() -> Unit)? = null
    private var running = false

    private val frameCb = object : Choreographer.FrameCallback {
        override fun doFrame(frameTimeNanos: Long) {
            if (!running) return
            onFrame()
            Choreographer.getInstance().postFrameCallback(this)
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        C.init(assets)
        val dm = resources.displayMetrics
        val wDp = maxOf(dm.widthPixels, dm.heightPixels) / dm.density
        val hDp = minOf(dm.widthPixels, dm.heightPixels) / dm.density
        UiScale.s = minOf(hDp / 420f, wDp / 860f).coerceIn(0.74f, 1.3f)
        Native.init()
        profile = Profile(this).also { it.load() }
        catalog = EngineInfo.parse(Native.catalog())
        if (profile.jobs.size < 4) { Jobs.refill(profile, catalog); profile.save() }

        val root = FrameLayout(this)
        game = GameView(this) { onNativeEvents(it) }
        game.renderScale = profile.renderScale()
        root.addView(game, FrameLayout.LayoutParams(MATCH, MATCH))
        labels = LabelOverlay(this)
        root.addView(labels, FrameLayout.LayoutParams(MATCH, MATCH))
        ui = FrameLayout(this)
        root.addView(ui, FrameLayout.LayoutParams(MATCH, MATCH))
        dialogLayer = FrameLayout(this)
        root.addView(dialogLayer, FrameLayout.LayoutParams(MATCH, MATCH))
        toastBox = vbox(Gravity.CENTER_HORIZONTAL)
        root.addView(toastBox, flp(WRAP, WRAP, Gravity.TOP or Gravity.CENTER_HORIZONTAL).also { it.topMargin = dp(50) })
        setContentView(root)
        hideSystemUi()
        applySettings()
        game.cmd("showcase", "v8_62")
        show(TitleScreen(this))
    }

    fun applySettings() {
        game.cmd("tools", "", profile.tools.toFloat())
        game.cmd("volume", "", profile.volume)
        game.cmd("quality", "", profile.quality.toFloat())
        game.cmd("autoflip", "", if (profile.autoFlip) 1f else 0f)
        game.renderScale = profile.renderScale()
        screen?.let { applyAudioMix(it) }
    }

    fun applyAudioMix(s: Screen) {
        game.cmd("music", "", if (profile.music) s.music else 0f)
        game.cmd("engineGain", "", s.engineGain)
    }

    /** Tell the renderer which parts of the screen are covered by UI (fractions), so the engine is framed in the free area. */
    fun setSafe(l: Float, t: Float, r: Float, b: Float) {
        game.cmd("safe", "%.3f,%.3f,%.3f,%.3f".format(java.util.Locale.US, l, t, r, b))
    }

    private fun hideSystemUi() {
        if (Build.VERSION.SDK_INT >= 30) {
            window.setDecorFitsSystemWindows(false)
            window.insetsController?.let {
                it.hide(WindowInsets.Type.systemBars())
                it.systemBarsBehavior = WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
            }
        } else {
            @Suppress("DEPRECATION")
            window.decorView.systemUiVisibility = (View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY or View.SYSTEM_UI_FLAG_FULLSCREEN or
                View.SYSTEM_UI_FLAG_HIDE_NAVIGATION or View.SYSTEM_UI_FLAG_LAYOUT_STABLE or
                View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION or View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN)
        }
    }

    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (hasFocus) hideSystemUi()
    }

    fun show(s: Screen) {
        screen?.onHide()
        ui.removeAllViews()
        closeDialog()
        screen = s
        ui.addView(s.root, FrameLayout.LayoutParams(MATCH, MATCH))
        s.root.alpha = 0f
        s.root.translationY = dpf(8)
        s.root.animate().alpha(1f).translationY(0f).setDuration(240).start()
        applyAudioMix(s)
        s.onShow()
    }

    private fun onFrame() {
        frameCount++
        labels.update()
        Native.telemetry(tel)
        screen?.tick(tel)
        if (frameCount % 1200L == 0L && profile.session != null && screen is WorkshopScreen) game.cmd("save")
    }

    private fun onNativeEvents(list: List<String>) {
        for (e in list) {
            val o = try { JSONObject(e) } catch (_: Exception) { continue }
            val t = o.optString("t")
            when (t) {
                "toast" -> toast(o.optString("text"), when (o.optString("style")) {
                    "bad" -> C.BAD; "warn" -> C.WARN; "good" -> C.GOOD; else -> C.TEXT
                })
                "haptic" -> game.performHapticFeedback(HapticFeedbackConstants.LONG_PRESS)
                "torqueResult" -> if (o.optString("grade") == "perfect") game.performHapticFeedback(HapticFeedbackConstants.CONFIRM)
                "save" -> profile.session?.let { it.data = o.optString("data"); profile.save() }
            }
            screen?.onEvent(t, o)
        }
    }

    fun click() = game.cmd("ui")
    fun cash() = game.cmd("ui", "", 1f)

    fun toast(text: String, color: Int = C.TEXT) {
        val v = text(text, 12.5f, color, C.BODY_B).apply {
            background = roundRect(0xF0101419.toInt(), dpf(20), withAlpha(color, 0x70), dp(1))
            setPadding(dp(16), dp(8), dp(16), dp(8))
            maxWidth = dp(480)
            gravity = Gravity.CENTER
            elevation = dpf(8)
        }
        toastBox.addView(v, lp(WRAP, WRAP).also { it.bottomMargin = dp(6) })
        while (toastBox.childCount > 3) toastBox.removeViewAt(0)
        v.alpha = 0f
        v.translationY = -dpf(10)
        v.animate().alpha(1f).translationY(0f).setDuration(180).start()
        v.postDelayed({ v.animate().alpha(0f).setDuration(300).withEndAction { toastBox.removeView(v) }.start() }, 3200)
    }

    /** Modal dialog over everything. Returns a close function. */
    fun dialog(content: View, dismissable: Boolean = true): () -> Unit {
        closeDialog()
        val shade = FrameLayout(this).apply {
            setBackgroundColor(C.SHADE)
            isClickable = true
            if (dismissable) setOnClickListener { closeDialog() }
        }
        content.isClickable = true
        shade.addView(content, flp(WRAP, WRAP, Gravity.CENTER))
        dialogLayer.addView(shade, FrameLayout.LayoutParams(MATCH, MATCH))
        shade.alpha = 0f
        shade.animate().alpha(1f).setDuration(160).start()
        content.scaleX = 0.94f; content.scaleY = 0.94f
        content.animate().scaleX(1f).scaleY(1f).setDuration(180).start()
        val close = { dialogLayer.removeView(shade); dialogClose = null }
        dialogClose = close
        return close
    }

    fun closeDialog() { dialogClose?.invoke(); dialogClose = null }

    fun engine(id: String): EngineInfo = catalog.firstOrNull { it.id == id } ?: catalog.first()

    // ---------------------------------------------------------------- sessions
    fun startBuild(e: EngineInfo) {
        profile.money -= e.price
        profile.session = Session(e.id, "build", "", null)
        profile.save()
        game.cmd("load", "build|${e.id}")
        show(WorkshopScreen(this, e, null))
    }

    fun startRepair(j: Job) {
        profile.session = Session(j.engineId, "repair", "", j.id)
        profile.save()
        game.cmd("load", "repair|${j.engineId}|${j.faults}")
        show(WorkshopScreen(this, engine(j.engineId), j))
    }

    fun resumeSession() {
        val s = profile.session ?: return
        val job = s.jobId?.let { id -> profile.jobs.firstOrNull { it.id == id } }
        if (s.data.isNotEmpty()) game.cmd("resume", s.data)
        else if (s.mode == "repair" && job != null) game.cmd("load", "repair|${job.engineId}|${job.faults}")
        else game.cmd("load", "build|${s.engineId}")
        show(WorkshopScreen(this, engine(s.engineId), if (s.mode == "repair") job else null))
    }

    fun abandonSession() {
        profile.session = null
        profile.save()
    }

    override fun onResume() {
        super.onResume()
        game.onResume()
        Native.audioResume()
        hideSystemUi()
        running = true
        Choreographer.getInstance().postFrameCallback(frameCb)
    }

    override fun onPause() {
        if (profile.session != null) game.cmd("save")
        running = false
        Native.setThrottle(0f)
        Native.setTorqueHold(false)
        game.onPause()
        Native.audioPause()
        profile.save()
        super.onPause()
    }

    @Deprecated("Deprecated in Java")
    override fun onBackPressed() {
        if (dialogClose != null) { closeDialog(); return }
        if (screen?.onBack() == true) return
        @Suppress("DEPRECATION")
        super.onBackPressed()
    }
}
