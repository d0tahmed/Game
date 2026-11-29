package com.enginewright.game

import android.content.Context
import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.graphics.drawable.StateListDrawable
import android.text.TextUtils
import android.view.Gravity
import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import android.widget.FrameLayout
import android.widget.LinearLayout
import android.widget.TextView

object C {
    const val ACCENT = 0xFFFF8A1C.toInt()
    const val ACCENT_DARK = 0xFFB85A08.toInt()
    const val TEAL = 0xFF2EC4B6.toInt()
    const val TEXT = 0xFFECEFF4.toInt()
    const val DIM = 0xFF8D97A8.toInt()
    const val GOOD = 0xFF3DDC84.toInt()
    const val WARN = 0xFFFFC233.toInt()
    const val BAD = 0xFFFF4D4D.toInt()
    const val PANEL = 0xE0141920.toInt()
    const val PANEL2 = 0xE61C222B.toInt()
    const val CARD = 0xF01A2029.toInt()
    const val LINE = 0x33FFFFFF
    const val SHADE = 0xB0000000.toInt()

    val TITLE: Typeface = Typeface.create("sans-serif-condensed", Typeface.BOLD)
    val BODY: Typeface = Typeface.create("sans-serif", Typeface.NORMAL)
    val BODY_B: Typeface = Typeface.create("sans-serif-medium", Typeface.NORMAL)
    val MONO: Typeface = Typeface.create(Typeface.MONOSPACE, Typeface.BOLD)
}

fun Context.dp(v: Number): Int = (v.toFloat() * resources.displayMetrics.density + 0.5f).toInt()
fun Context.dpf(v: Number): Float = v.toFloat() * resources.displayMetrics.density

fun roundRect(color: Int, radius: Float, strokeColor: Int = 0, strokeW: Int = 0): GradientDrawable =
    GradientDrawable().apply {
        setColor(color)
        cornerRadius = radius
        if (strokeW > 0) setStroke(strokeW, strokeColor)
    }

fun Context.text(s: String, size: Float = 14f, color: Int = C.TEXT, face: Typeface = C.BODY, lines: Int = 0): TextView =
    TextView(this).apply {
        text = s
        textSize = size
        setTextColor(color)
        typeface = face
        includeFontPadding = false
        if (lines > 0) { maxLines = lines; ellipsize = TextUtils.TruncateAt.END }
    }

enum class Btn { PRIMARY, SECONDARY, DANGER, GHOST, GOOD }

fun Context.button(label: String, kind: Btn = Btn.PRIMARY, size: Float = 14f, onClick: (View) -> Unit): TextView {
    val (bg, fg, stroke) = when (kind) {
        Btn.PRIMARY -> Triple(C.ACCENT, 0xFF1A0E02.toInt(), 0)
        Btn.SECONDARY -> Triple(0xFF262E3A.toInt(), C.TEXT, 0x40FFFFFF)
        Btn.DANGER -> Triple(0xFF5A1A1A.toInt(), 0xFFFFD6D6.toInt(), 0x60FF4D4D)
        Btn.GHOST -> Triple(0x00000000, C.TEXT, 0x50FFFFFF)
        Btn.GOOD -> Triple(0xFF1E6B45.toInt(), 0xFFE6FFF0.toInt(), 0x603DDC84)
    }
    val r = dpf(10)
    val pressed = roundRect(darken(bg, 0.75f, kind == Btn.GHOST), r, stroke, if (stroke != 0) dp(1) else 0)
    val normal = roundRect(bg, r, stroke, if (stroke != 0) dp(1) else 0)
    val sl = StateListDrawable().apply {
        addState(intArrayOf(android.R.attr.state_pressed), pressed)
        addState(intArrayOf(-android.R.attr.state_enabled), roundRect(0xFF22262C.toInt(), r))
        addState(intArrayOf(), normal)
    }
    return TextView(this).apply {
        text = label
        textSize = size
        setTextColor(fg)
        typeface = C.TITLE
        letterSpacing = 0.06f
        gravity = Gravity.CENTER
        background = sl
        setPadding(dp(16), dp(10), dp(16), dp(10))
        isClickable = true
        setOnClickListener {
            (context as? MainActivity)?.click()
            onClick(it)
        }
    }
}

private fun darken(c: Int, f: Float, ghost: Boolean): Int {
    if (ghost) return 0x30FFFFFF
    return Color.argb(Color.alpha(c), (Color.red(c) * f).toInt(), (Color.green(c) * f).toInt(), (Color.blue(c) * f).toInt())
}

fun Context.vbox(gravity: Int = Gravity.NO_GRAVITY, block: LinearLayout.() -> Unit = {}) = LinearLayout(this).apply {
    orientation = LinearLayout.VERTICAL
    this.gravity = gravity
    block()
}

fun Context.hbox(gravity: Int = Gravity.CENTER_VERTICAL, block: LinearLayout.() -> Unit = {}) = LinearLayout(this).apply {
    orientation = LinearLayout.HORIZONTAL
    this.gravity = gravity
    block()
}

fun lp(w: Int, h: Int, weight: Float = 0f) = LinearLayout.LayoutParams(w, h, weight)
fun flp(w: Int, h: Int, gravity: Int) = FrameLayout.LayoutParams(w, h, gravity)
const val MATCH = ViewGroup.LayoutParams.MATCH_PARENT
const val WRAP = ViewGroup.LayoutParams.WRAP_CONTENT

fun View.margins(l: Int = 0, t: Int = 0, r: Int = 0, b: Int = 0): View {
    (layoutParams as? ViewGroup.MarginLayoutParams)?.setMargins(l, t, r, b)
    return this
}

fun Context.panel(color: Int = C.PANEL, radius: Float = 14f): GradientDrawable = roundRect(color, dpf(radius), 0x22FFFFFF, dp(1))

fun Context.spacer(w: Int = 0, h: Int = 0) = View(this).apply { layoutParams = LinearLayout.LayoutParams(w, h) }

fun Context.chip(s: String, color: Int): TextView = text(s, 10f, color, C.TITLE).apply {
    letterSpacing = 0.08f
    background = roundRect((color and 0x00FFFFFF) or 0x26000000, dpf(6), (color and 0x00FFFFFF) or 0x66000000, dp(1))
    setPadding(dp(6), dp(2), dp(6), dp(2))
}

/** Button that reports press and release (for hold-to-tighten and hold-to-crank). */
class HoldButton(ctx: Context, label: String, color: Int, private val onChange: (Boolean) -> Unit) : TextView(ctx) {
    private val normal = roundRect(color, ctx.dpf(16), 0x55FFFFFF, ctx.dp(2))
    private val pressedBg = roundRect(darkenColor(color), ctx.dpf(16), 0xAAFFFFFF.toInt(), ctx.dp(2))
    var down = false
        private set

    init {
        text = label
        textSize = 17f
        typeface = C.TITLE
        letterSpacing = 0.08f
        gravity = Gravity.CENTER
        setTextColor(0xFF111111.toInt())
        background = normal
    }

    @android.annotation.SuppressLint("ClickableViewAccessibility")
    override fun onTouchEvent(e: MotionEvent): Boolean {
        when (e.actionMasked) {
            MotionEvent.ACTION_DOWN -> set(true)
            MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> set(false)
        }
        return true
    }

    fun set(v: Boolean) {
        if (v == down) return
        down = v
        background = if (v) pressedBg else normal
        scaleX = if (v) 0.96f else 1f
        scaleY = if (v) 0.96f else 1f
        if (v) performHapticFeedback(android.view.HapticFeedbackConstants.VIRTUAL_KEY)
        onChange(v)
    }

    private fun darkenColor(c: Int) = Color.rgb((Color.red(c) * 0.7f).toInt(), (Color.green(c) * 0.7f).toInt(), (Color.blue(c) * 0.7f).toInt())
}

fun fmtMoney(v: Int): String {
    val s = kotlin.math.abs(v).toString().reversed().chunked(3).joinToString(",").reversed()
    return (if (v < 0) "-$" else "$") + s
}
