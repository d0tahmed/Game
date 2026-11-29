package com.enginewright.game

import android.annotation.SuppressLint
import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.LinearGradient
import android.graphics.Paint
import android.graphics.Path
import android.graphics.RectF
import android.graphics.Shader
import android.view.MotionEvent
import android.view.View
import kotlin.math.atan2
import kotlin.math.cos
import kotlin.math.max
import kotlin.math.min
import kotlin.math.sin

private fun Context.p(color: Int, stroke: Float = 0f, size: Float = 0f) = Paint(Paint.ANTI_ALIAS_FLAG).apply {
    this.color = color
    if (stroke > 0) { style = Paint.Style.STROKE; strokeWidth = stroke; strokeCap = Paint.Cap.ROUND }
    if (size > 0) { textSize = size; typeface = C.TITLE; textAlign = Paint.Align.CENTER }
}

/** Analog gauge: tachometer, torque wrench dial, etc. */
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
    private var shown = 0f
    private val face = ctx.p(0xFF0E1116.toInt())
    private val rim = ctx.p(0xFF3A4350.toInt(), ctx.dpf(2))
    private val tick = ctx.p(0xFFB8C0CC.toInt(), ctx.dpf(2))
    private val tickMinor = ctx.p(0x80B8C0CC.toInt(), ctx.dpf(1))
    private val red = ctx.p(C.BAD, ctx.dpf(5)).apply { strokeCap = Paint.Cap.BUTT }
    private val band = ctx.p(C.GOOD, ctx.dpf(7)).apply { strokeCap = Paint.Cap.BUTT }
    private val needle = ctx.p(C.ACCENT, ctx.dpf(3.5f))
    private val num = ctx.p(C.TEXT, 0f, ctx.dpf(11))
    private val lab = ctx.p(C.DIM, 0f, ctx.dpf(10))
    private val dig = ctx.p(C.TEXT, 0f, ctx.dpf(20)).apply { typeface = C.MONO }
    private val hub = ctx.p(0xFF2A313B.toInt())
    private val oval = RectF()
    private val start = 135f
    private val sweep = 270f

    override fun onDraw(c: Canvas) {
        shown += (value - shown) * 0.35f
        val w = width.toFloat(); val h = height.toFloat()
        val r = min(w, h) * 0.47f
        val cx = w / 2; val cy = h / 2
        c.drawCircle(cx, cy, r, face)
        c.drawCircle(cx, cy, r, rim)
        oval.set(cx - r * 0.86f, cy - r * 0.86f, cx + r * 0.86f, cy + r * 0.86f)
        if (bandLo >= 0 && bandHi > bandLo) {
            c.drawArc(oval, start + sweep * (bandLo / max), sweep * ((bandHi - bandLo) / max), false, band)
        }
        if (redFrom in 0f..max) c.drawArc(oval, start + sweep * (redFrom / max), sweep * (1 - redFrom / max), false, red)
        var v = 0f
        val minor = majorStep / 5f
        while (v <= max + 0.01f) {
            val a = Math.toRadians((start + sweep * v / max).toDouble())
            val major = (v / majorStep - Math.round(v / majorStep)).let { kotlin.math.abs(it) < 0.01f }
            val r0 = if (major) r * 0.76f else r * 0.82f
            c.drawLine(cx + cos(a).toFloat() * r0, cy + sin(a).toFloat() * r0, cx + cos(a).toFloat() * r * 0.9f, cy + sin(a).toFloat() * r * 0.9f,
                if (major) tick else tickMinor)
            if (major) {
                val tr = r * 0.62f
                val txt = (v / unitScale).let { if (it == it.toInt().toFloat()) it.toInt().toString() else "%.1f".format(it) }
                c.drawText(txt, cx + cos(a).toFloat() * tr, cy + sin(a).toFloat() * tr + num.textSize * 0.35f, num)
            }
            v += minor
        }
        c.drawText(label, cx, cy + r * 0.38f, lab)
        if (digital.isNotEmpty()) { dig.color = digitalColor; c.drawText(digital, cx, cy + r * 0.66f, dig) }
        val a = Math.toRadians((start + sweep * (shown.coerceIn(0f, max * 1.04f)) / max).toDouble())
        c.drawLine(cx - cos(a).toFloat() * r * 0.12f, cy - sin(a).toFloat() * r * 0.12f, cx + cos(a).toFloat() * r * 0.84f, cy + sin(a).toFloat() * r * 0.84f, needle)
        c.drawCircle(cx, cy, r * 0.08f, hub)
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
    private val grid = ctx.p(0x22FFFFFF, ctx.dpf(1))
    private val tq = ctx.p(C.ACCENT, ctx.dpf(2.5f))
    private val pw = ctx.p(C.TEAL, ctx.dpf(2.5f))
    private val txt = ctx.p(C.DIM, 0f, ctx.dpf(9)).apply { textAlign = Paint.Align.LEFT }
    private val leg = ctx.p(C.TEXT, 0f, ctx.dpf(10)).apply { textAlign = Paint.Align.LEFT }
    private val bg = ctx.p(0xCC0E1116.toInt())

    fun set(data: FloatArray, n: Int) {
        rpm = FloatArray(n) { data[it * 3] }
        nm = FloatArray(n) { data[it * 3 + 1] }
        kw = FloatArray(n) { data[it * 3 + 2] }
        invalidate()
    }

    override fun onDraw(c: Canvas) {
        val w = width.toFloat(); val h = height.toFloat()
        val pad = context.dpf(26)
        c.drawRoundRect(0f, 0f, w, h, context.dpf(12), context.dpf(12), bg)
        val x0 = pad; val x1 = w - pad * 0.6f; val y0 = pad * 0.7f; val y1 = h - pad * 0.8f
        for (i in 0..4) { val y = y0 + (y1 - y0) * i / 4; c.drawLine(x0, y, x1, y, grid) }
        val rmax = redline * 1.02f
        var r = 1000f
        while (r < rmax) { val x = x0 + (x1 - x0) * r / rmax; c.drawLine(x, y0, x, y1, grid); c.drawText("${(r / 1000).toInt()}k", x - 6, h - pad * 0.25f, txt); r += 1000f }
        if (rpm.size < 2) { c.drawText("Run a dyno pull to plot torque & power", x0 + 8, (y0 + y1) / 2, leg); return }
        val tmax = (nm.maxOrNull() ?: 1f) * 1.15f
        val pmax = (kw.maxOrNull() ?: 1f) * 1.15f
        val pt = Path(); val pp = Path()
        for (i in rpm.indices) {
            val x = x0 + (x1 - x0) * rpm[i] / rmax
            val yt = y1 - (y1 - y0) * (nm[i] / tmax).coerceIn(0f, 1f)
            val yp = y1 - (y1 - y0) * (kw[i] / pmax).coerceIn(0f, 1f)
            if (i == 0) { pt.moveTo(x, yt); pp.moveTo(x, yp) } else { pt.lineTo(x, yt); pp.lineTo(x, yp) }
        }
        c.drawPath(pt, tq); c.drawPath(pp, pw)
        val pkT = nm.indices.maxByOrNull { nm[it] } ?: 0
        val pkP = kw.indices.maxByOrNull { kw[it] } ?: 0
        val tVal = if (imperial) "%.0f lb-ft".format(nm[pkT] * 0.7376f) else "%.0f Nm".format(nm[pkT])
        val pVal = if (imperial) "%.0f hp".format(kw[pkP] * 1.341f) else "%.0f kW (%.0f hp)".format(kw[pkP], kw[pkP] * 1.341f)
        leg.color = C.ACCENT; c.drawText("TORQUE  $tVal @ ${rpm[pkT].toInt()}", x0 + 6, y0 + context.dpf(12), leg)
        leg.color = C.TEAL; c.drawText("POWER   $pVal @ ${rpm[pkP].toInt()}", x0 + 6, y0 + context.dpf(26), leg)
    }
}

/** Top-down piston view to rotate a ring gap onto its target clock position. */
class RingDialView(ctx: Context, private val onAngle: (Float) -> Unit) : View(ctx) {
    var angle = 0f
    var target = 0f
    private val piston = ctx.p(0xFF3A414C.toInt())
    private val ring = ctx.p(0xFFD0D4DA.toInt(), ctx.dpf(7))
    private val gap = ctx.p(0xFF0E1116.toInt(), ctx.dpf(11)).apply { strokeCap = Paint.Cap.BUTT }
    private val tgt = ctx.p(C.GOOD, ctx.dpf(3))
    private val pin = ctx.p(0x55FFFFFF, ctx.dpf(5))
    private val lab = ctx.p(C.DIM, 0f, ctx.dpf(10))
    private val oval = RectF()

    override fun onDraw(c: Canvas) {
        val w = width.toFloat(); val h = height.toFloat(); val r = min(w, h) * 0.38f
        val cx = w / 2; val cy = h / 2
        c.drawCircle(cx, cy, r, piston)
        c.drawLine(cx - r * 1.15f, cy, cx + r * 1.15f, cy, pin)
        c.drawText("WRIST PIN AXIS", cx, cy + r * 1.38f, lab)
        oval.set(cx - r, cy - r, cx + r, cy + r)
        c.drawArc(oval, 0f, 360f, false, ring)
        val ga = angle - 90f
        c.drawArc(oval, ga - 7f, 14f, false, gap)
        val ta = Math.toRadians((target - 90f).toDouble())
        c.drawLine(cx + cos(ta).toFloat() * r * 0.72f, cy + sin(ta).toFloat() * r * 0.72f,
            cx + cos(ta).toFloat() * r * 1.28f, cy + sin(ta).toFloat() * r * 1.28f, tgt)
        c.drawText("TARGET", cx + cos(ta).toFloat() * r * 1.45f, cy + sin(ta).toFloat() * r * 1.45f + 8, lab)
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
    var locked = false
    private val track = ctx.p(0xFF1A1F27.toInt())
    private val fill = ctx.p(C.ACCENT)
    private val lab = ctx.p(C.DIM, 0f, ctx.dpf(10))
    private val pct = ctx.p(C.TEXT, 0f, ctx.dpf(13)).apply { typeface = C.MONO }
    private var touching = false

    fun setExternal(v: Float) { if (!touching) { value = v; invalidate() } }

    override fun onDraw(c: Canvas) {
        val w = width.toFloat(); val h = height.toFloat()
        val r = context.dpf(14)
        val top = context.dpf(22)
        c.drawRoundRect(0f, top, w, h, r, r, track)
        val fh = (h - top) * value
        fill.shader = LinearGradient(0f, h, 0f, top, C.ACCENT_DARK, C.ACCENT, Shader.TileMode.CLAMP)
        if (fh > 1f) c.drawRoundRect(0f, h - fh, w, h, r, r, fill)
        c.drawText("THROTTLE", w / 2, context.dpf(10), lab)
        c.drawText("${(value * 100).toInt()}%", w / 2, h - context.dpf(10) - fh.coerceAtMost(h - top - context.dpf(30)) * 0f, pct)
        if (!touching && !locked && value > 0f) {
            value = max(0f, value - 0.08f)
            onValue(value)
            postInvalidateOnAnimation()
        }
    }

    @SuppressLint("ClickableViewAccessibility")
    override fun onTouchEvent(e: MotionEvent): Boolean {
        val top = context.dpf(22)
        when (e.actionMasked) {
            MotionEvent.ACTION_DOWN, MotionEvent.ACTION_MOVE -> {
                touching = true
                value = (1f - (e.y - top) / (height - top)).coerceIn(0f, 1f)
                onValue(value)
                parent?.requestDisallowInterceptTouchEvent(true)
            }
            MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> { touching = false }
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
    private val line = ctx.p(C.TEAL, ctx.dpf(2))
    private val dot = ctx.p(C.ACCENT)
    private val axis = ctx.p(0x44FFFFFF, ctx.dpf(1))
    private val lab = ctx.p(C.DIM, 0f, ctx.dpf(9)).apply { textAlign = Paint.Align.LEFT }
    private val bg = ctx.p(0xCC0E1116.toInt())

    fun refresh() { n = Native.pvLoop(data); invalidate() }

    override fun onDraw(c: Canvas) {
        val w = width.toFloat(); val h = height.toFloat(); val pad = context.dpf(14)
        c.drawRoundRect(0f, 0f, w, h, context.dpf(10), context.dpf(10), bg)
        c.drawLine(pad, h - pad, w - pad * 0.5f, h - pad, axis)
        c.drawLine(pad, pad * 0.5f, pad, h - pad, axis)
        c.drawText("P", pad * 0.3f, pad * 1.4f, lab)
        c.drawText("V", w - pad * 1.2f, h - pad * 0.2f, lab)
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
        c.drawCircle(x(curV), y(curP), context.dpf(4), dot)
    }
}

/** Screen-space labels from the native side: torque sequence numbers and stroke names. */
class LabelOverlay(ctx: Context) : View(ctx) {
    private val buf = FloatArray(6 * 160)
    private var n = 0
    private val circ = ctx.p(0xE0151A21.toInt())
    private val ring = ctx.p(C.WARN, ctx.dpf(1.5f))
    private val num = ctx.p(C.TEXT, 0f, ctx.dpf(11))
    private val pill = ctx.p(0xD0151A21.toInt())
    private val strokes = arrayOf("INTAKE", "COMPRESSION", "POWER", "EXHAUST")
    private val strokeCol = intArrayOf(0xFF4DA3FF.toInt(), 0xFFE0C64A.toInt(), 0xFFFF7A2E.toInt(), 0xFF9AA0A8.toInt())
    private val rect = RectF()

    init { isClickable = false; isFocusable = false }

    fun update() {
        n = Native.labels(buf)
        invalidate()
    }

    override fun onDraw(c: Canvas) {
        val w = width.toFloat(); val h = height.toFloat()
        val rr = context.dpf(10)
        for (i in 0 until n) {
            val x = buf[i * 6] * w; val y = buf[i * 6 + 1] * h
            val kind = buf[i * 6 + 2].toInt(); val v = buf[i * 6 + 3].toInt(); val st = buf[i * 6 + 4].toInt()
            if (kind == 0) {
                ring.color = when (st) { 1 -> C.GOOD; 2 -> C.ACCENT; else -> C.WARN }
                val r = if (st == 2) rr * 1.25f else rr
                c.drawCircle(x, y - rr * 1.6f, r, circ)
                c.drawCircle(x, y - rr * 1.6f, r, ring)
                num.color = ring.color
                c.drawText(v.toString(), x, y - rr * 1.6f + num.textSize * 0.36f, num)
            } else if (kind == 1) {
                val s = "C${buf[i * 6 + 5].toInt()} ${strokes[v.coerceIn(0, 3)]}"
                num.color = strokeCol[v.coerceIn(0, 3)]
                val tw = num.measureText(s) + context.dpf(14)
                rect.set(x - tw / 2, y - context.dpf(11), x + tw / 2, y + context.dpf(9))
                pill.color = if (st == 1) 0xF0202833.toInt() else 0xB0151A21.toInt()
                c.drawRoundRect(rect, rr, rr, pill)
                c.drawText(s, x, y + num.textSize * 0.32f, num)
            }
        }
    }
}

/** Thin progress bar. */
class BarView(ctx: Context) : View(ctx) {
    var value = 0f
        set(v) { field = v; invalidate() }
    var color = C.ACCENT
    private val bg = ctx.p(0x33FFFFFF)
    private val fg = ctx.p(C.ACCENT)
    override fun onDraw(c: Canvas) {
        val r = height / 2f
        c.drawRoundRect(0f, 0f, width.toFloat(), height.toFloat(), r, r, bg)
        fg.color = color
        c.drawRoundRect(0f, 0f, width * value.coerceIn(0f, 1f), height.toFloat(), r, r, fg)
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

@Suppress("unused")
private fun unusedColor() = Color.BLACK
