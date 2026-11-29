package com.enginewright.game

import android.content.Context
import android.content.res.AssetManager
import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.graphics.drawable.StateListDrawable
import android.text.TextUtils
import android.util.TypedValue
import android.view.Gravity
import android.view.HapticFeedbackConstants
import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import android.widget.FrameLayout
import android.widget.LinearLayout
import android.widget.TextView

/** Global UI scale so layouts fit short landscape phones and large tablets alike. */
object UiScale {
    var s = 1f
}

object C {
    const val ACCENT = 0xFFFF8A1C.toInt()
    const val ACCENT_HI = 0xFFFFB25C.toInt()
    const val ACCENT_DARK = 0xFFB85A08.toInt()
    const val TEAL = 0xFF2EC4B6.toInt()
    const val TEXT = 0xFFF1F3F7.toInt()
    const val DIM = 0xFF8F99AB.toInt()
    const val FAINT = 0xFF5C6675.toInt()
    const val GOOD = 0xFF3DDC84.toInt()
    const val WARN = 0xFFFFC233.toInt()
    const val BAD = 0xFFFF5A5A.toInt()
    const val GLASS = 0xC2121820.toInt()
    const val GLASS_HI = 0xD81A222D.toInt()
    const val CARD = 0xE6171D26.toInt()
    const val STROKE = 0x26FFFFFF
    const val SHADE = 0xB8000000.toInt()
    const val INK = 0xFF140B02.toInt()

    lateinit var TITLE: Typeface
    lateinit var SEMI: Typeface
    lateinit var BODY: Typeface
    lateinit var BODY_B: Typeface
    lateinit var LOGO: Typeface
    lateinit var MONO: Typeface

    fun init(a: AssetManager) {
        fun load(name: String, fb: Typeface) = try { Typeface.createFromAsset(a, "fonts/$name") } catch (_: Exception) { fb }
        TITLE = load("BarlowCondensed-Bold.ttf", Typeface.create("sans-serif-condensed", Typeface.BOLD))
        SEMI = load("BarlowCondensed-SemiBold.ttf", Typeface.create("sans-serif-condensed", Typeface.BOLD))
        BODY = load("Barlow-Regular.ttf", Typeface.create("sans-serif", Typeface.NORMAL))
        BODY_B = load("Barlow-Medium.ttf", Typeface.create("sans-serif-medium", Typeface.NORMAL))
        LOGO = load("RussoOne-Regular.ttf", Typeface.create("sans-serif-condensed", Typeface.BOLD))
        MONO = load("ShareTechMono-Regular.ttf", Typeface.MONOSPACE)
    }
}

fun Context.dp(v: Number): Int = (v.toFloat() * resources.displayMetrics.density * UiScale.s + 0.5f).toInt()
fun Context.dpf(v: Number): Float = v.toFloat() * resources.displayMetrics.density * UiScale.s
fun TextView.size(sp: Float) = setTextSize(TypedValue.COMPLEX_UNIT_DIP, sp * UiScale.s)

fun roundRect(color: Int, radius: Float, strokeColor: Int = 0, strokeW: Int = 0): GradientDrawable =
    GradientDrawable().apply {
        setColor(color)
        cornerRadius = radius
        if (strokeW > 0) setStroke(strokeW, strokeColor)
    }

fun gradientRect(top: Int, bottom: Int, radius: Float, strokeColor: Int = 0, strokeW: Int = 0): GradientDrawable =
    GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM, intArrayOf(top, bottom)).apply {
        cornerRadius = radius
        if (strokeW > 0) setStroke(strokeW, strokeColor)
    }

/** Frosted-glass panel background. */
fun Context.glass(radius: Float = 16f, color: Int = C.GLASS): GradientDrawable =
    GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM, intArrayOf(lighten(color, 0.06f), color)).apply {
        cornerRadius = dpf(radius)
        setStroke(dp(1), C.STROKE)
    }

fun lighten(c: Int, f: Float): Int = Color.argb(Color.alpha(c), (Color.red(c) + (255 - Color.red(c)) * f).toInt(),
    (Color.green(c) + (255 - Color.green(c)) * f).toInt(), (Color.blue(c) + (255 - Color.blue(c)) * f).toInt())

fun darken(c: Int, f: Float): Int = Color.argb(Color.alpha(c), (Color.red(c) * f).toInt(), (Color.green(c) * f).toInt(), (Color.blue(c) * f).toInt())
fun withAlpha(c: Int, a: Int): Int = (c and 0x00FFFFFF) or (a shl 24)

fun Context.text(s: String, size: Float = 14f, color: Int = C.TEXT, face: Typeface = C.BODY, lines: Int = 0): TextView =
    TextView(this).apply {
        text = s
        size(size)
        setTextColor(color)
        typeface = face
        includeFontPadding = false
        if (lines > 0) { maxLines = lines; ellipsize = TextUtils.TruncateAt.END }
    }

enum class Btn { PRIMARY, SECONDARY, DANGER, GHOST, GOOD, TEAL }

fun btnColors(kind: Btn): Triple<Int, Int, Int> = when (kind) {
    Btn.PRIMARY -> Triple(C.ACCENT, C.INK, 0)
    Btn.SECONDARY -> Triple(0xE6262E3A.toInt(), C.TEXT, 0x30FFFFFF)
    Btn.DANGER -> Triple(0xFF4A1818.toInt(), 0xFFFFD6D6.toInt(), 0x60FF5A5A)
    Btn.GHOST -> Triple(0x14FFFFFF, C.TEXT, 0x38FFFFFF)
    Btn.GOOD -> Triple(0xFF22B566.toInt(), 0xFF04140B.toInt(), 0)
    Btn.TEAL -> Triple(C.TEAL, 0xFF03201D.toInt(), 0)
}

fun Context.button(label: String, kind: Btn = Btn.PRIMARY, size: Float = 14f, onClick: (View) -> Unit): TextView {
    val (bg, fg, stroke) = btnColors(kind)
    val r = dpf(12)
    val sl = StateListDrawable().apply {
        addState(intArrayOf(android.R.attr.state_pressed), gradientRect(darken(bg, 0.78f), darken(bg, 0.7f), r, stroke, if (stroke != 0) dp(1) else 0))
        addState(intArrayOf(-android.R.attr.state_enabled), roundRect(0xFF22262C.toInt(), r))
        addState(intArrayOf(), gradientRect(lighten(bg, 0.12f), bg, r, stroke, if (stroke != 0) dp(1) else 0))
    }
    return TextView(this).apply {
        text = label
        size(size)
        setTextColor(fg)
        typeface = C.TITLE
        letterSpacing = 0.07f
        gravity = Gravity.CENTER
        background = sl
        maxLines = 1
        ellipsize = TextUtils.TruncateAt.END
        setPadding(dp(14), dp(8), dp(14), dp(8))
        isClickable = true
        setOnClickListener {
            it.performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY)
            (context as? MainActivity)?.click()
            onClick(it)
        }
        pressAnim(this)
    }
}

/** Subtle scale-down on press for tactile feel. */
fun pressAnim(v: View) {
    v.setOnTouchListener { view, e ->
        when (e.actionMasked) {
            MotionEvent.ACTION_DOWN -> view.animate().scaleX(0.95f).scaleY(0.95f).setDuration(70).start()
            MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> view.animate().scaleX(1f).scaleY(1f).setDuration(120).start()
        }
        false
    }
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

fun Context.spacer(w: Int = 0, h: Int = 0) = View(this).apply { layoutParams = LinearLayout.LayoutParams(w, h) }

fun Context.chip(s: String, color: Int, size: Float = 10f): TextView = text(s, size, color, C.TITLE).apply {
    letterSpacing = 0.08f
    background = roundRect(withAlpha(color, 0x24), dpf(6), withAlpha(color, 0x70), dp(1))
    setPadding(dp(6), dp(2), dp(6), dp(2))
}

fun Context.divider(): View = View(this).apply { setBackgroundColor(0x18FFFFFF) }

/** Round icon button with a caption underneath. */
class IconButton(ctx: Context, icon: Icon, caption: String, private val sizeDp: Float = 42f, onClick: (IconButton) -> Unit) : LinearLayout(ctx) {
    val iconView = IconView(ctx, icon)
    private val label = ctx.text(caption.uppercase(), 9f, C.DIM, C.SEMI).apply { letterSpacing = 0.08f; gravity = Gravity.CENTER }
    var active = false
        set(v) { field = v; refresh() }
    var accent = C.TEAL

    init {
        orientation = VERTICAL
        gravity = Gravity.CENTER_HORIZONTAL
        addView(iconView, LayoutParams(ctx.dp(sizeDp), ctx.dp(sizeDp)))
        if (caption.isNotEmpty()) addView(label, LayoutParams(ctx.dp(sizeDp + 22), WRAP).also { it.topMargin = ctx.dp(3) })
        isClickable = true
        setOnClickListener {
            performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY)
            (context as? MainActivity)?.click()
            onClick(this)
        }
        pressAnim(iconView)
        iconView.setOnClickListener { performClick() }
        refresh()
    }

    fun setCaption(s: String) { label.text = s.uppercase() }

    private fun refresh() {
        iconView.background = if (active) gradientRect(lighten(accent, 0.15f), accent, context.dpf(sizeDp / 2f))
        else gradientRect(0xE02A333F.toInt(), 0xE01B222B.toInt(), context.dpf(sizeDp / 2f), 0x30FFFFFF, context.dp(1))
        iconView.color = if (active) 0xFF06110F.toInt() else C.TEXT
        label.setTextColor(if (active) accent else C.DIM)
        iconView.invalidate()
    }
}

/** Button that reports press and release (for hold-to-tighten and hold-to-crank). */
class HoldButton(ctx: Context, label: String, private val color: Int, private val onChange: (Boolean) -> Unit) : TextView(ctx) {
    private val normal = gradientRect(lighten(color, 0.15f), color, ctx.dpf(18), 0x40FFFFFF, ctx.dp(1))
    private val pressedBg = gradientRect(darken(color, 0.8f), darken(color, 0.65f), ctx.dpf(18), 0xAAFFFFFF.toInt(), ctx.dp(2))
    var down = false
        private set

    init {
        text = label
        size(16f)
        typeface = C.TITLE
        letterSpacing = 0.1f
        gravity = Gravity.CENTER
        setTextColor(0xFF0D0D0D.toInt())
        background = normal
        elevation = ctx.dpf(6)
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
        animate().scaleX(if (v) 0.94f else 1f).scaleY(if (v) 0.94f else 1f).setDuration(80).start()
        if (v) performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY)
        onChange(v)
    }
}

fun fmtMoney(v: Int): String {
    val s = kotlin.math.abs(v).toString().reversed().chunked(3).joinToString(",").reversed()
    return (if (v < 0) "-$" else "$") + s
}
