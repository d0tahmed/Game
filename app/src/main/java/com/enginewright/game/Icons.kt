package com.enginewright.game

import android.content.Context
import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.Path
import android.graphics.RectF
import android.view.View

enum class Icon { BACK, EXPLODE, XRAY, FLIP, VIEW, BENCH, WRENCH, DIAG, LUBE, PARTS, HELP, GEAR, PLAY, STOP, KEY, DYNO, CHECK, NEXT, MUSIC, PISTON, BOLT, STAR, ENGINE, JOB, TOOLBOX, CUBE, TOP, FRONT }

/** Vector icons drawn in a 24x24 grid, so they stay crisp at any size. */
class IconView(ctx: Context, var icon: Icon) : View(ctx) {
    var color = C.TEXT
    var scaleFactor = 0.5f
    private val p = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.STROKE
        strokeCap = Paint.Cap.ROUND
        strokeJoin = Paint.Join.ROUND
    }
    private val path = Path()
    private val r = RectF()

    override fun onDraw(c: Canvas) {
        val s = minOf(width, height) * scaleFactor / 24f
        c.save()
        c.translate(width / 2f - 12f * s, height / 2f - 12f * s)
        c.scale(s, s)
        p.color = color
        p.strokeWidth = 2.1f
        p.style = Paint.Style.STROKE
        drawIcon(c)
        c.restore()
    }

    private fun line(c: Canvas, x0: Float, y0: Float, x1: Float, y1: Float) = c.drawLine(x0, y0, x1, y1, p)
    private fun fill(b: Boolean) { p.style = if (b) Paint.Style.FILL else Paint.Style.STROKE }

    private fun drawIcon(c: Canvas) {
        path.reset()
        when (icon) {
            Icon.BACK -> { path.moveTo(15f, 5f); path.lineTo(8f, 12f); path.lineTo(15f, 19f); c.drawPath(path, p) }
            Icon.NEXT -> { path.moveTo(9f, 5f); path.lineTo(16f, 12f); path.lineTo(9f, 19f); c.drawPath(path, p) }
            Icon.EXPLODE -> {
                r.set(9f, 9f, 15f, 15f); c.drawRect(r, p)
                line(c, 3f, 3f, 7f, 7f); line(c, 21f, 3f, 17f, 7f); line(c, 3f, 21f, 7f, 17f); line(c, 21f, 21f, 17f, 17f)
                line(c, 3f, 3f, 6f, 3f); line(c, 3f, 3f, 3f, 6f); line(c, 21f, 21f, 18f, 21f); line(c, 21f, 21f, 21f, 18f)
            }
            Icon.XRAY -> {
                path.moveTo(2f, 12f); path.quadTo(12f, 3f, 22f, 12f); path.quadTo(12f, 21f, 2f, 12f); c.drawPath(path, p)
                c.drawCircle(12f, 12f, 3.2f, p)
                line(c, 3f, 19f, 21f, 19f)
            }
            Icon.FLIP -> {
                r.set(4f, 4f, 20f, 20f)
                c.drawArc(r, 200f, 140f, false, p); c.drawArc(r, 20f, 140f, false, p)
                path.moveTo(19f, 4f); path.lineTo(19.5f, 8.5f); path.lineTo(15f, 8f); c.drawPath(path, p)
                path.reset(); path.moveTo(5f, 20f); path.lineTo(4.5f, 15.5f); path.lineTo(9f, 16f); c.drawPath(path, p)
            }
            Icon.VIEW -> {
                c.drawCircle(12f, 12f, 7f, p); fill(true); c.drawCircle(12f, 12f, 2f, p); fill(false)
                line(c, 12f, 2f, 12f, 5f); line(c, 12f, 19f, 12f, 22f); line(c, 2f, 12f, 5f, 12f); line(c, 19f, 12f, 22f, 12f)
            }
            Icon.BENCH -> {
                line(c, 3f, 9f, 21f, 9f); line(c, 3f, 11f, 21f, 11f)
                line(c, 5f, 11f, 5f, 20f); line(c, 19f, 11f, 19f, 20f); line(c, 5f, 16f, 19f, 16f)
                r.set(9f, 4f, 15f, 9f); c.drawRect(r, p)
            }
            Icon.WRENCH -> {
                path.moveTo(14.5f, 3.5f); path.cubicTo(11f, 3f, 9f, 6.5f, 10.5f, 9.5f); path.lineTo(3.5f, 16.5f)
                path.lineTo(7.5f, 20.5f); path.lineTo(14.5f, 13.5f); path.cubicTo(17.5f, 15f, 21f, 13f, 20.5f, 9.5f)
                path.lineTo(17.5f, 12f); path.lineTo(14.5f, 11.5f); path.lineTo(12f, 9f); path.lineTo(14.5f, 3.5f)
                c.drawPath(path, p)
            }
            Icon.DIAG -> {
                path.moveTo(2f, 13f); path.lineTo(7f, 13f); path.lineTo(9.5f, 6f); path.lineTo(13.5f, 19f); path.lineTo(16f, 11f)
                path.lineTo(17.5f, 13f); path.lineTo(22f, 13f); c.drawPath(path, p)
            }
            Icon.LUBE -> {
                path.moveTo(12f, 3f); path.cubicTo(8f, 9f, 6f, 12f, 6f, 15f); path.cubicTo(6f, 19f, 9f, 21f, 12f, 21f)
                path.cubicTo(15f, 21f, 18f, 19f, 18f, 15f); path.cubicTo(18f, 12f, 16f, 9f, 12f, 3f); c.drawPath(path, p)
            }
            Icon.PARTS, Icon.CUBE -> {
                path.moveTo(12f, 3f); path.lineTo(20f, 7.5f); path.lineTo(20f, 16.5f); path.lineTo(12f, 21f); path.lineTo(4f, 16.5f)
                path.lineTo(4f, 7.5f); path.close(); c.drawPath(path, p)
                path.reset(); path.moveTo(4f, 7.5f); path.lineTo(12f, 12f); path.lineTo(20f, 7.5f); path.moveTo(12f, 12f); path.lineTo(12f, 21f)
                c.drawPath(path, p)
            }
            Icon.TOP -> { r.set(5f, 5f, 19f, 19f); c.drawRect(r, p); fill(true); c.drawCircle(12f, 12f, 2.5f, p); fill(false) }
            Icon.FRONT -> { r.set(5f, 8f, 19f, 18f); c.drawRect(r, p); line(c, 8f, 8f, 8f, 5f); line(c, 16f, 8f, 16f, 5f) }
            Icon.HELP -> {
                c.drawCircle(12f, 12f, 9f, p)
                path.moveTo(9.5f, 9.5f); path.cubicTo(9.5f, 6f, 15f, 6f, 14.5f, 9.5f); path.cubicTo(14.2f, 11.5f, 12f, 11.5f, 12f, 14f)
                c.drawPath(path, p); fill(true); c.drawCircle(12f, 17f, 1.2f, p); fill(false)
            }
            Icon.GEAR -> {
                c.drawCircle(12f, 12f, 3f, p)
                for (k in 0 until 8) {
                    val a = Math.toRadians(k * 45.0)
                    line(c, 12f + 6f * kotlin.math.cos(a).toFloat(), 12f + 6f * kotlin.math.sin(a).toFloat(),
                        12f + 9f * kotlin.math.cos(a).toFloat(), 12f + 9f * kotlin.math.sin(a).toFloat())
                }
                c.drawCircle(12f, 12f, 6f, p)
            }
            Icon.PLAY -> { fill(true); path.moveTo(8f, 5f); path.lineTo(19f, 12f); path.lineTo(8f, 19f); path.close(); c.drawPath(path, p); fill(false) }
            Icon.STOP -> { fill(true); r.set(6.5f, 6.5f, 17.5f, 17.5f); c.drawRoundRect(r, 2f, 2f, p); fill(false) }
            Icon.KEY -> {
                c.drawCircle(8f, 12f, 4.5f, p); line(c, 12.5f, 12f, 21f, 12f); line(c, 18f, 12f, 18f, 15.5f); line(c, 21f, 12f, 21f, 15f)
            }
            Icon.DYNO -> {
                line(c, 3f, 20f, 21f, 20f); line(c, 3f, 20f, 3f, 4f)
                path.moveTo(4f, 17f); path.cubicTo(9f, 6f, 14f, 6f, 20f, 10f); c.drawPath(path, p)
                path.reset(); path.moveTo(4f, 19f); path.cubicTo(10f, 16f, 15f, 9f, 20f, 5f); c.drawPath(path, p)
            }
            Icon.CHECK -> { path.moveTo(4f, 12.5f); path.lineTo(9.5f, 18f); path.lineTo(20f, 6.5f); c.drawPath(path, p) }
            Icon.MUSIC -> {
                line(c, 9f, 17f, 9f, 5f); line(c, 9f, 5f, 19f, 3f); line(c, 19f, 3f, 19f, 15f)
                fill(true); c.drawCircle(6.5f, 17f, 2.6f, p); c.drawCircle(16.5f, 15f, 2.6f, p); fill(false)
            }
            Icon.PISTON -> {
                r.set(6f, 3f, 18f, 11f); c.drawRoundRect(r, 1.5f, 1.5f, p); line(c, 6f, 6f, 18f, 6f)
                line(c, 12f, 11f, 12f, 17f); c.drawCircle(12f, 19f, 2.5f, p)
            }
            Icon.BOLT -> {
                path.moveTo(7f, 3f); path.lineTo(17f, 3f); path.lineTo(18f, 7f); path.lineTo(6f, 7f); path.close(); c.drawPath(path, p)
                line(c, 9f, 7f, 9f, 21f); line(c, 15f, 7f, 15f, 21f)
                for (y in 0 until 4) line(c, 9f, 10f + y * 3f, 15f, 11.5f + y * 3f)
            }
            Icon.STAR -> {
                fill(true)
                for (k in 0 until 10) {
                    val a = Math.toRadians(-90.0 + k * 36.0)
                    val rr = if (k % 2 == 0) 9.5f else 4f
                    val x = 12f + rr * kotlin.math.cos(a).toFloat(); val y = 12.5f + rr * kotlin.math.sin(a).toFloat()
                    if (k == 0) path.moveTo(x, y) else path.lineTo(x, y)
                }
                path.close(); c.drawPath(path, p); fill(false)
            }
            Icon.ENGINE -> {
                r.set(5f, 8f, 17f, 18f); c.drawRect(r, p)
                line(c, 8f, 8f, 8f, 5f); line(c, 14f, 8f, 14f, 5f); line(c, 6f, 5f, 16f, 5f)
                line(c, 17f, 11f, 20f, 11f); line(c, 20f, 9f, 20f, 15f); line(c, 2f, 11f, 5f, 11f); line(c, 2f, 9f, 2f, 15f)
            }
            Icon.JOB -> {
                r.set(5f, 4f, 19f, 21f); c.drawRoundRect(r, 2f, 2f, p); r.set(9f, 2.5f, 15f, 6f); c.drawRoundRect(r, 1f, 1f, p)
                line(c, 8f, 10f, 16f, 10f); line(c, 8f, 14f, 16f, 14f); line(c, 8f, 18f, 12f, 18f)
            }
            Icon.TOOLBOX -> {
                r.set(3f, 9f, 21f, 20f); c.drawRoundRect(r, 2f, 2f, p); r.set(8f, 5f, 16f, 9f); c.drawRect(r, p); line(c, 3f, 13f, 21f, 13f)
                line(c, 10f, 13f, 10f, 15f); line(c, 14f, 13f, 14f, 15f)
            }
        }
    }
}
