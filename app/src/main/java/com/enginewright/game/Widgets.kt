package com.enginewright.game

import android.annotation.SuppressLint
import android.content.Context
import android.graphics.BlurMaskFilter
import android.graphics.Canvas
import android.graphics.LinearGradient
import android.graphics.Paint
import android.graphics.Path
import android.graphics.RadialGradient
import android.graphics.RectF
import android.graphics.Shader
import android.graphics.SweepGradient
import android.view.MotionEvent
import android.view.View
import kotlin.math.atan2
import kotlin.math.cos
import kotlin.math.max
import kotlin.math.min
import kotlin.math.sin

private fun Context.p(color: Int, stroke: Float = 0f, size: Float = 0f, face: android.graphics.Typeface? = null) = Paint(Paint.ANTI_ALIAS_FLAG).apply {
    this.color = color
    if (stroke > 0) { style = Paint.Style.STROKE; strokeWidth = stroke; strokeCap = Paint.Cap.ROUND }
    if (size > 0) { textSize = size; typeface = face ?: C.SEMI; textAlign = Paint.Align.CENTER }
}

/** Analog gauge with a glowing value arc: tachometer, torque dial, etc. */
class GaugeView(ctx: Context) : View(ctx) {
    var value = 0f
    var max = 8000f
    var redFrom = 7000f
    var bandLo = -1f
    var bandHi = -1f
    var label = "RPM"
    var unitScale = 1000f
    var digital = ""
    var digitalColor = C.TEXT
    var majorStep = 1000f
    var arcColor = C.ACCENT
    private var shown = 0f
    private val face = ctx.p(0xFF0B0E13.toInt())
    private val rim = ctx.p(0xFF323B48.toInt(), ctx.dpf(1.5f))
    private val track = ctx.p(0x22FFFFFF, ctx.dpf(5)).apply { strokeCap = Paint.Cap.BUTT }
    private val arc = ctx.p(C.ACCENT, ctx.dpf(5)).apply { strokeCap = Paint.Cap.BUTT }
    private val glow = ctx.p(C.ACCENT, ctx.dpf(9)).apply { strokeCap = Paint.Cap.BUTT; maskFilter = BlurMaskFilter(ctx.dpf(6), BlurMaskFilter.Blur.NORMAL) }
    private val tick = ctx.p(0xFFC7CEDA.toInt(), ctx.dpf(1.6f))
    private val tickMinor = ctx.p(0x66C7CEDA, ctx.dpf(1f))
    private val red = ctx.p(C.BAD, ctx.dpf(3)).apply { strokeCap = Paint.Cap.BUTT }
    private val band = ctx.p(C.GOOD, ctx.dpf(5)).apply { strokeCap = Paint.Cap.BUTT }
    private val needle = ctx.p(0xFFFFE2C2.toInt(), ctx.dpf(2.5f))
    private val num = ctx.p(C.TEXT, 0f, ctx.dpf(10))
    private val lab = ctx.p(C.DIM, 0f, ctx.dpf(8.5f))
    private val dig = ctx.p(C.TEXT, 0f, ctx.dpf(19), C.MONO)
    private val hub = ctx.p(0xFF262D37.toInt())
    private val oval = RectF()
    private val start = 135f
    private val sweep = 270f

    init { setLayerType(LAYER_TYPE_SOFTWARE, null) }

    override fun onDraw(c: Canvas) {
        shown += (value - shown) * 0.35f
        val w = width.toFloat(); val h = height.toFloat()
        val r = min(w, h) * 0.46f
        val cx = w / 2; val cy = h / 2
        face.shader = RadialGradient(cx, cy - r * 0.3f, r * 1.3f, 0xFF1A2029.toInt(), 0xFF07090C.toInt(), Shader.TileMode.CLAMP)
        c.drawCircle(cx, cy, r, face)
        c.drawCircle(cx, cy, r, rim)
        oval.set(cx - r * 0.84f, cy - r * 0.84f, cx + r * 0.84f, cy + r * 0.84f)
        c.drawArc(oval, start, sweep, false, track)
        if (bandLo >= 0 && bandHi > bandLo) c.drawArc(oval, start + sweep * (bandLo / max), sweep * ((bandHi - bandLo) / max), false, band)
        if (redFrom in 0f..max) {
            val ro = RectF(cx - r * 0.93f, cy - r * 0.93f, cx + r * 0.93f, cy + r * 0.93f)
            c.drawArc(ro, start + sweep * (redFrom / max), sweep * (1 - redFrom / max), false, red)
        }
        val frac = (shown / max).coerceIn(0f, 1.04f)
        arc.color = arcColor; glow.color = withAlpha(arcColor, 0x90)
        if (frac > 0.002f) {
            c.drawArc(oval, start, sweep * frac, false, glow)
            c.drawArc(oval, start, sweep * frac, false, arc)
        }
        var v = 0f
        val minor = majorStep / 5f
        while (v <= max + 0.01f) {
            val a = Math.toRadians((start + sweep * v / max).toDouble())
            val major = kotlin.math.abs(v / majorStep - Math.round(v / majorStep)) < 0.01f
            val r0 = if (major) r * 0.66f else r * 0.7f
            c.drawLine(cx + cos(a).toFloat() * r0, cy + sin(a).toFloat() * r0, cx + cos(a).toFloat() * r * 0.74f, cy + sin(a).toFloat() * r * 0.74f,
                if (major) tick else tickMinor)
            if (major) {
                val tr = r * 0.53f
                val txt = (v / unitScale).let { if (it == it.toInt().toFloat()) it.toInt().toString() else "%.1f".format(it) }
                c.drawText(txt, cx + cos(a).toFloat() * tr, cy + sin(a).toFloat() * tr + num.textSize * 0.35f, num)
            }
            v += minor
        }
        c.drawText(label, cx, cy + r * 0.34f, lab)
        if (digital.isNotEmpty()) { dig.color = digitalColor; c.drawText(digital, cx, cy + r * 0.66f, dig) }
        val a = Math.toRadians((start + sweep * frac).toDouble())
        c.drawLine(cx - cos(a).toFloat() * r * 0.1f, cy - sin(a).toFloat() * r * 0.1f, cx + cos(a).toFloat() * r * 0.8f, cy + sin(a).toFloat() * r * 0.8f, needle)
        c.drawCircle(cx, cy, r * 0.07f, hub)
        if (kotlin.math.abs(shown - value) > max * 0.001f) postInvalidateOnAnimation()
    }
}

/** Dyno sheet: torque and power against rpm. */
class DynoChartView(ctx: Context) : View(ctx) {
    var rpm = FloatArray(0)
    var nm = FloatArray(0)
    var kw = FloatArray(0)
    var redline = 7000f
    var imperial = false
    private val grid = ctx.p(0x16FFFFFF, ctx.dpf(1))
    private val tq = ctx.p(C.ACCENT, ctx.dpf(2.2f))
    private val pw = ctx.p(C.TEAL, ctx.dpf(2.2f))
    private val fillT = Paint(Paint.ANTI_ALIAS_FLAG)
    private val txt = ctx.p(C.FAINT, 0f, ctx.dpf(8.5f)).apply { textAlign = Paint.Align.CENTER }
    private val leg = ctx.p(C.TEXT, 0f, ctx.dpf(10.5f)).apply { textAlign = Paint.Align.LEFT }
    private val bg = ctx.p(0xD00B0E13.toInt())

    fun set(data: FloatArray, n: Int) {
        rpm = FloatArray(n) { data[it * 3] }
        nm = FloatArray(n) { data[it * 3 + 1] }
        kw = FloatArray(n) { data[it * 3 + 2] }
        invalidate()
    }

    override fun onDraw(c: Canvas) {
        val w = width.toFloat(); val h = height.toFloat()
        val pad = context.dpf(14)
        c.drawRoundRect(0f, 0f, w, h, context.dpf(14), context.dpf(14), bg)
        val x0 = pad; val x1 = w - pad; val y0 = pad * 2.2f; val y1 = h - pad * 1.3f
        for (i in 0..3) { val y = y0 + (y1 - y0) * i / 3; c.drawLine(x0, y, x1, y, grid) }
        val rmax = redline * 1.02f
        var r = 1000f
        while (r < rmax) { val x = x0 + (x1 - x0) * r / rmax; c.drawLine(x, y0, x, y1, grid); c.drawText("${(r / 1000).toInt()}k", x, h - pad * 0.35f, txt); r += 1000f }
        if (rpm.size < 2) {
            leg.color = C.DIM
            c.drawText("Press DYNO to run a full-throttle pull", x0, (y0 + y1) / 2, leg)
            return
        }
        val tmax = (nm.maxOrNull() ?: 1f) * 1.12f
        val pmax = (kw.maxOrNull() ?: 1f) * 1.12f
        val pt = Path(); val pp = Path(); val area = Path()
        for (i in rpm.indices) {
            val x = x0 + (x1 - x0) * rpm[i] / rmax
            val yt = y1 - (y1 - y0) * (nm[i] / tmax).coerceIn(0f, 1f)
            val yp = y1 - (y1 - y0) * (kw[i] / pmax).coerceIn(0f, 1f)
            if (i == 0) { pt.moveTo(x, yt); pp.moveTo(x, yp); area.moveTo(x, y1); area.lineTo(x, yp) } else { pt.lineTo(x, yt); pp.lineTo(x, yp); area.lineTo(x, yp) }
            if (i == rpm.size - 1) { area.lineTo(x, y1); area.close() }
        }
        fillT.shader = LinearGradient(0f, y0, 0f, y1, withAlpha(C.TEAL, 0x55), withAlpha(C.TEAL, 0x00), Shader.TileMode.CLAMP)
        c.drawPath(area, fillT)
        c.drawPath(pt, tq); c.drawPath(pp, pw)
        val pkT = nm.indices.maxByOrNull { nm[it] } ?: 0
        val pkP = kw.indices.maxByOrNull { kw[it] } ?: 0
        val tVal = if (imperial) "%.0f lb-ft".format(nm[pkT] * 0.7376f) else "%.0f Nm".format(nm[pkT])
        val pVal = "%.0f hp".format(kw[pkP] * 1.341f)
        leg.color = C.ACCENT; c.drawText("● $tVal @ ${rpm[pkT].toInt()}", x0, pad * 1.25f, leg)
        leg.color = C.TEAL; c.drawText("● $pVal @ ${rpm[pkP].toInt()}", x0 + (w - pad * 2) * 0.52f, pad * 1.25f, leg)
    }
}

/** Top-down piston view to rotate a ring gap onto its target clock position. */
class RingDialView(ctx: Context, private val onAngle: (Float) -> Unit) : View(ctx) {
    var angle = 0f
    var target = 0f
    private val piston = ctx.p(0xFF2C333D.toInt())
    private val ring = ctx.p(0xFFD9DEE5.toInt(), ctx.dpf(6))
    private val gap = ctx.p(0xFF0B0E13.toInt(), ctx.dpf(10)).apply { strokeCap = Paint.Cap.BUTT }
    private val tgt = ctx.p(C.GOOD, ctx.dpf(3))
    private val tgtGlow = ctx.p(withAlpha(C.GOOD, 0x60), ctx.dpf(8)).apply { maskFilter = BlurMaskFilter(ctx.dpf(5), BlurMaskFilter.Blur.NORMAL) }
    private val handle = ctx.p(C.ACCENT)
    private val pin = ctx.p(0x40FFFFFF, ctx.dpf(4))
    private val lab = ctx.p(C.DIM, 0f, ctx.dpf(8.5f))
    private val oval = RectF()

    init { setLayerType(LAYER_TYPE_SOFTWARE, null) }

    override fun onDraw(c: Canvas) {
        val w = width.toFloat(); val h = height.toFloat(); val r = min(w, h) * 0.34f
        val cx = w / 2; val cy = h / 2
        piston.shader = RadialGradient(cx - r * 0.3f, cy - r * 0.3f, r * 1.4f, 0xFF4A535F.toInt(), 0xFF1A1F26.toInt(), Shader.TileMode.CLAMP)
        c.drawCircle(cx, cy, r, piston)
        c.drawLine(cx - r * 1.12f, cy, cx + r * 1.12f, cy, pin)
        c.drawText("PIN AXIS", cx + r * 0.62f, cy - lab.textSize * 0.6f, lab)
        oval.set(cx - r, cy - r, cx + r, cy + r)
        c.drawArc(oval, 0f, 360f, false, ring)
        val ga = angle - 90f
        c.drawArc(oval, ga - 7f, 14f, false, gap)
        val ta = Math.toRadians((target - 90f).toDouble())
        val tx0 = cx + cos(ta).toFloat() * r * 0.75f; val ty0 = cy + sin(ta).toFloat() * r * 0.75f
        val tx1 = cx + cos(ta).toFloat() * r * 1.3f; val ty1 = cy + sin(ta).toFloat() * r * 1.3f
        c.drawLine(tx0, ty0, tx1, ty1, tgtGlow)
        c.drawLine(tx0, ty0, tx1, ty1, tgt)
        val ha = Math.toRadians(ga.toDouble())
        c.drawCircle(cx + cos(ha).toFloat() * r * 1.25f, cy + sin(ha).toFloat() * r * 1.25f, context.dpf(7), handle)
        c.drawText("drag the gap ●", cx, h - lab.textSize * 0.4f, lab)
    }

    @SuppressLint("ClickableViewAccessibility")
    override fun onTouchEvent(e: MotionEvent): Boolean {
        if (e.actionMasked == MotionEvent.ACTION_DOWN || e.actionMasked == MotionEvent.ACTION_MOVE) {
            val a = Math.toDegrees(atan2((e.y - height / 2f).toDouble(), (e.x - width / 2f).toDouble())).toFloat() + 90f
            angle = (a + 360f) % 360f
            onAngle(angle)
            invalidate()
            parent?.requestDisallowInterceptTouchEvent(true)
        }
        return true
    }
}

/** Spring-loaded vertical throttle pedal. */
class ThrottleView(ctx: Context, private val onValue: (Float) -> Unit) : View(ctx) {
    var value = 0f
        private set
    private val track = Paint(Paint.ANTI_ALIAS_FLAG)
    private val border = ctx.p(0x30FFFFFF, ctx.dpf(1))
    private val fill = Paint(Paint.ANTI_ALIAS_FLAG)
    private val glow = Paint(Paint.ANTI_ALIAS_FLAG).apply { maskFilter = BlurMaskFilter(ctx.dpf(10), BlurMaskFilter.Blur.NORMAL) }
    private val tick = ctx.p(0x30FFFFFF, ctx.dpf(1))
    private val lab = ctx.p(C.DIM, 0f, ctx.dpf(8.5f))
    private val pct = ctx.p(C.TEXT, 0f, ctx.dpf(14), C.MONO)
    private val knob = ctx.p(0xFFF1F3F7.toInt())
    private var touching = false

    init { setLayerType(LAYER_TYPE_SOFTWARE, null) }

    fun setExternal(v: Float) { if (!touching) { value = v; invalidate() } }

    override fun onDraw(c: Canvas) {
        val w = width.toFloat(); val h = height.toFloat()
        val r = w * 0.5f
        val top = context.dpf(16); val bot = h - context.dpf(18)
        track.shader = LinearGradient(0f, top, 0f, bot, 0xFF141920.toInt(), 0xFF0A0D11.toInt(), Shader.TileMode.CLAMP)
        c.drawRoundRect(0f, top, w, bot, r, r, track)
        c.drawRoundRect(0f, top, w, bot, r, r, border)
        for (k in 1..3) { val y = bot - (bot - top) * k / 4f; c.drawLine(w * 0.25f, y, w * 0.75f, y, tick) }
        val fh = (bot - top) * value
        if (fh > 1f) {
            fill.shader = LinearGradient(0f, bot, 0f, bot - fh, C.ACCENT_DARK, C.ACCENT_HI, Shader.TileMode.CLAMP)
            glow.color = withAlpha(C.ACCENT, 0x70)
            c.drawRoundRect(0f, bot - fh, w, bot, r, r, glow)
            c.drawRoundRect(0f, bot - fh, w, bot, r, r, fill)
        }
        c.drawCircle(w / 2, bot - fh.coerceAtLeast(r), r * 0.55f, knob)
        c.drawText("THROTTLE", w / 2, context.dpf(9), lab)
        c.drawText("${(value * 100).toInt()}%", w / 2, h - context.dpf(3), pct)
        if (value <= 0.001f && !touching) { lab.color = C.FAINT; c.drawText("▲ drag", w / 2, bot - r * 2.3f, lab); lab.color = C.DIM }
        if (!touching && value > 0f) {
            value = max(0f, value - 0.07f)
            onValue(value)
            postInvalidateOnAnimation()
        }
    }

    @SuppressLint("ClickableViewAccessibility")
    override fun onTouchEvent(e: MotionEvent): Boolean {
        val top = context.dpf(16); val bot = height - context.dpf(18)
        when (e.actionMasked) {
            MotionEvent.ACTION_DOWN, MotionEvent.ACTION_MOVE -> {
                touching = true
                value = ((bot - e.y) / (bot - top)).coerceIn(0f, 1f)
                onValue(value)
                parent?.requestDisallowInterceptTouchEvent(true)
            }
            MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> touching = false
        }
        invalidate()
        return true
    }
}

/** Pressure-volume diagram of the focused cylinder (the engine's work loop). */
class PvChartView(ctx: Context) : View(ctx) {
    private val data = FloatArray(160)
    private var n = 0
    var curV = 0f
    var curP = 1f
    private val line = ctx.p(C.TEAL, ctx.dpf(1.8f))
    private val dot = ctx.p(C.ACCENT)
    private val dotGlow = Paint(Paint.ANTI_ALIAS_FLAG).apply { color = withAlpha(C.ACCENT, 0x80); maskFilter = BlurMaskFilter(ctx.dpf(6), BlurMaskFilter.Blur.NORMAL) }
    private val axis = ctx.p(0x30FFFFFF, ctx.dpf(1))
    private val lab = ctx.p(C.FAINT, 0f, ctx.dpf(8f)).apply { textAlign = Paint.Align.LEFT }
    private val bg = ctx.p(0x900B0E13.toInt())

    init { setLayerType(LAYER_TYPE_SOFTWARE, null) }

    fun refresh() { n = Native.pvLoop(data); invalidate() }

    override fun onDraw(c: Canvas) {
        val w = width.toFloat(); val h = height.toFloat(); val pad = context.dpf(12)
        c.drawRoundRect(0f, 0f, w, h, context.dpf(10), context.dpf(10), bg)
        c.drawLine(pad, h - pad, w - pad * 0.5f, h - pad, axis)
        c.drawLine(pad, pad * 0.5f, pad, h - pad, axis)
        c.drawText("PRESSURE", pad * 1.3f, pad * 1.1f, lab)
        c.drawText("VOLUME", w - pad * 4.2f, h - pad * 0.25f, lab)
        if (n < 4) return
        var pmax = 1f
        for (i in 0 until n) pmax = max(pmax, data[i * 2 + 1])
        pmax = kotlin.math.ln(pmax + 1f)
        fun x(v: Float) = pad + (w - pad * 2f) * v
        fun y(p: Float) = h - pad - (h - pad * 2f) * (kotlin.math.ln(p + 1f) / pmax)
        val path = Path()
        for (i in 0..n) {
            val k = i % n
            val px = x(data[k * 2]); val py = y(data[k * 2 + 1])
            if (i == 0) path.moveTo(px, py) else path.lineTo(px, py)
        }
        c.drawPath(path, line)
        c.drawCircle(x(curV), y(curP), context.dpf(7), dotGlow)
        c.drawCircle(x(curV), y(curP), context.dpf(3.5f), dot)
    }
}

/** Screen-space labels from the native side: torque sequence numbers and stroke names. */
class LabelOverlay(ctx: Context) : View(ctx) {
    private val buf = FloatArray(6 * 160)
    private var n = 0
    private val circ = ctx.p(0xE60E1217.toInt())
    private val ring = ctx.p(C.WARN, ctx.dpf(1.5f))
    private val num = ctx.p(C.TEXT, 0f, ctx.dpf(10))
    private val pill = ctx.p(0xD0101419.toInt())
    private val strokes = arrayOf("INTAKE", "COMPRESSION", "POWER", "EXHAUST")
    private val strokeCol = intArrayOf(0xFF4DA3FF.toInt(), 0xFFE0C64A.toInt(), 0xFFFF7A2E.toInt(), 0xFFA3A9B2.toInt())
    private val rect = RectF()

    init { isClickable = false; isFocusable = false }

    fun update() {
        val m = Native.labels(buf)
        if (m != 0 || n != 0) { n = m; invalidate() }
    }

    override fun onDraw(c: Canvas) {
        val w = width.toFloat(); val h = height.toFloat()
        val rr = context.dpf(9)
        for (i in 0 until n) {
            val x = buf[i * 6] * w; val y = buf[i * 6 + 1] * h
            val kind = buf[i * 6 + 2].toInt(); val v = buf[i * 6 + 3].toInt(); val st = buf[i * 6 + 4].toInt()
            if (kind == 0) {
                ring.color = when (st) { 1 -> C.GOOD; 2 -> C.ACCENT; else -> C.WARN }
                val r = if (st == 2) rr * 1.25f else rr
                c.drawCircle(x, y - rr * 1.6f, r, circ)
                c.drawCircle(x, y - rr * 1.6f, r, ring)
                num.color = ring.color
                c.drawText(if (st == 1) "✓" else v.toString(), x, y - rr * 1.6f + num.textSize * 0.36f, num)
            } else if (kind == 1) {
                val s = "C${buf[i * 6 + 5].toInt()} · ${strokes[v.coerceIn(0, 3)]}"
                num.color = strokeCol[v.coerceIn(0, 3)]
                val tw = num.measureText(s) + context.dpf(14)
                rect.set(x - tw / 2, y - context.dpf(10), x + tw / 2, y + context.dpf(8))
                pill.color = if (st == 1) 0xF01C2530.toInt() else 0xA0101419.toInt()
                c.drawRoundRect(rect, rr, rr, pill)
                c.drawText(s, x, y + num.textSize * 0.32f, num)
            }
        }
    }
}

/** Thin rounded progress bar with gradient fill. */
class BarView(ctx: Context) : View(ctx) {
    var value = 0f
        set(v) { if (field != v) { field = v; invalidate() } }
    var color = C.ACCENT
    private val bg = ctx.p(0x26FFFFFF)
    private val fg = Paint(Paint.ANTI_ALIAS_FLAG)
    override fun onDraw(c: Canvas) {
        val r = height / 2f
        c.drawRoundRect(0f, 0f, width.toFloat(), height.toFloat(), r, r, bg)
        val wv = width * value.coerceIn(0f, 1f)
        if (wv > 1f) {
            fg.shader = LinearGradient(0f, 0f, wv, 0f, darken(color, 0.75f), lighten(color, 0.15f), Shader.TileMode.CLAMP)
            c.drawRoundRect(0f, 0f, max(wv, height.toFloat()), height.toFloat(), r, r, fg)
        }
    }
}

/** Circular progress badge (used for build progress). */
class RingProgress(ctx: Context) : View(ctx) {
    var value = 0f
        set(v) { if (field != v) { field = v; invalidate() } }
    private val track = ctx.p(0x26FFFFFF, ctx.dpf(3.5f))
    private val arc = ctx.p(C.ACCENT, ctx.dpf(3.5f))
    private val txt = ctx.p(C.TEXT, 0f, ctx.dpf(11), C.SEMI)
    private val oval = RectF()
    override fun onDraw(c: Canvas) {
        val s = min(width, height).toFloat(); val pad = context.dpf(3)
        oval.set(pad, pad, s - pad, s - pad)
        c.drawArc(oval, 0f, 360f, false, track)
        arc.shader = SweepGradient(s / 2, s / 2, intArrayOf(C.ACCENT_DARK, C.ACCENT_HI, C.ACCENT_DARK), null)
        c.drawArc(oval, -90f, 360f * value.coerceIn(0f, 1f), false, arc)
        c.drawText("${(value * 100).toInt()}%", s / 2, s / 2 + txt.textSize * 0.36f, txt)
    }
}

fun gradeColor(q: Float) = when {
    q >= 0.9f -> C.GOOD
    q >= 0.75f -> C.WARN
    else -> C.BAD
}

fun gradeLetter(q: Float) = when {
    q >= 0.97f -> "S"
    q >= 0.9f -> "A"
    q >= 0.8f -> "B"
    q >= 0.7f -> "C"
    q >= 0.55f -> "D"
    else -> "F"
}
