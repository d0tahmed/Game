package com.enginewright.game

import android.view.Gravity
import android.view.View
import android.widget.FrameLayout
import android.widget.HorizontalScrollView
import android.widget.LinearLayout
import android.widget.SeekBar
import android.graphics.drawable.GradientDrawable
import android.widget.TextView
import org.json.JSONObject

private fun catColor(cat: String) = when (cat) {
    "Bottom End" -> 0xFF4DA3FF.toInt()
    "Pistons & Rods" -> 0xFF8C7BFF.toInt()
    "Cylinder Head", "Valvetrain" -> 0xFF2EC4B6.toInt()
    "Timing" -> 0xFFFFC233.toInt()
    "Fasteners" -> 0xFFB8C0CC.toInt()
    "Seals" -> 0xFF3DDC84.toInt()
    "Lubrication" -> 0xFFE0A84A.toInt()
    "Ignition", "Fuel" -> 0xFFFF6B6B.toInt()
    "Intake", "Exhaust" -> 0xFFFF8A1C.toInt()
    else -> 0xFF8D97A8.toInt()
}

/** Shared end-of-job accounting for builds and repairs. */
fun handleReport(act: MainActivity, e: EngineInfo, job: Job?, o: JSONObject) {
    val p = act.profile
    val q = o.optDouble("quality", 1.0).toFloat()
    val faults = o.optInt("faults")
    val cost = o.optDouble("partsCost").toFloat().toInt()
    val peakKw = o.optDouble("peakKw").toFloat()
    val theoKw = o.optDouble("theoKw", 1.0).toFloat().coerceAtLeast(1f)
    val peakNm = o.optDouble("peakNm").toFloat()
    val complete = o.optBoolean("complete")
    val time = o.optDouble("time").toFloat()
    val lines = mutableListOf<Pair<String, String>>()
    lines.add("Assembly quality" to "${(q * 100).toInt()}%")
    if (o.optInt("snapped") > 0) lines.add("Snapped bolts" to o.optInt("snapped").toString())
    if (o.optInt("outOfSeq") > 0) lines.add("Out-of-sequence bolts" to o.optInt("outOfSeq").toString())
    if (peakKw > 0) lines.add("Dyno peak" to "${(peakKw * 1.341f).toInt()} hp / ${peakNm.toInt()} Nm")
    lines.add("Time on the stand" to "${(time / 60).toInt()} min ${(time % 60).toInt()} s")
    if (job == null) {
        val perf = if (peakKw > 0) (peakKw / theoKw).coerceIn(0.5f, 1.05f) else 0.85f
        var value = (e.sell * (0.5f + 0.55f * q) * perf).toInt()
        if (faults > 0 || !complete) value = (value * 0.45f).toInt()
        val repGain = if (q >= 0.8f && complete && faults == 0) e.diff else 0
        p.engines.add(BuiltEngine(p.newId(), e.id, e.name, q, if (peakKw > 0) peakKw else e.kw * perf, if (peakNm > 0) peakNm else e.nm * perf, value))
        p.money -= cost
        p.rep += repGain
        p.builds++
        lines.add("Extra parts bought" to fmtMoney(-cost))
        lines.add("Engine value" to fmtMoney(value))
        lines.add("Reputation" to "+$repGain ★")
        p.session = null
        p.save()
        act.show(ResultScreen(act, if (faults == 0 && complete) "BUILD CERTIFIED" else "BUILD HAS PROBLEMS", lines, q, faults == 0 && complete))
    } else {
        val fixed = complete && faults == 0
        var pay = if (fixed) job.payout else (job.payout * 0.2f).toInt()
        if (fixed && q > 0.8f) pay += (job.payout * 0.15f * ((q - 0.8f) / 0.2f)).toInt()
        val fast = fixed && time < job.timeTarget
        if (fast) pay += (job.payout * 0.1f).toInt()
        val net = pay - cost
        val repGain = if (fixed) job.difficulty else -1
        p.money += net
        p.rep = (p.rep + repGain).coerceAtLeast(0)
        p.repairs++
        p.jobs.removeAll { it.id == job.id }
        Jobs.refill(p, act.catalog)
        lines.add("Labour paid" to fmtMoney(pay))
        if (fast) lines.add("Speed bonus" to "+10%")
        lines.add("Parts you bought" to fmtMoney(-cost))
        lines.add("Net" to fmtMoney(net))
        lines.add("Reputation" to (if (repGain >= 0) "+$repGain ★" else "$repGain ★"))
        p.session = null
        p.save()
        act.show(ResultScreen(act, if (fixed) "CUSTOMER HAPPY" else "CAME BACK BROKEN", lines, if (fixed) q else 0.3f, fixed))
    }
}

// ====================================================================== shared HUD pieces
private fun MainActivity.topBar(block: LinearLayout.() -> Unit): LinearLayout = hbox {
    background = GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM, intArrayOf(0xE0070A0E.toInt(), 0x80070A0E.toInt(), 0x00070A0E))
    setPadding(dp(10), dp(6), dp(10), dp(14))
    block()
}

private fun MainActivity.titleBlock(title: String, sub: String, subColor: Int): View = vbox {
    addView(text(title, 16f, C.TEXT, C.TITLE, 1))
    addView(text(sub, 9.5f, subColor, C.SEMI, 1).apply { letterSpacing = 0.18f })
}

// ====================================================================== workshop
class WorkshopScreen(act: MainActivity, private val e: EngineInfo, private val job: Job?) : Screen(act) {
    override val music = 0.25f
    override val engineGain = 1f
    private val repair = job != null
    private val progress = BarView(act)
    private val progText = act.text("", 11.5f, C.DIM, C.MONO)
    private val costText = act.text("", 12f, C.WARN, C.MONO)
    private val hint = act.text("", 11.5f, C.TEXT, C.BODY_B)
    private val trayRow = act.hbox(Gravity.CENTER_VERTICAL)
    private val tray = HorizontalScrollView(act)
    private val trayWrap = act.vbox()
    private val nextLabel = act.text("", 13.5f, C.INK, C.TITLE, 1)
    private val nextSub = act.text("", 9.5f, withAlpha(C.INK, 0xB0), C.SEMI, 1)
    private val nextIcon = IconView(act, Icon.NEXT).apply { color = C.INK; scaleFactor = 0.62f }
    private val nextBtn = act.hbox()
    private lateinit var topBarView: LinearLayout
    private var nextKind = -1
    private var nextName = ""
    private var nextCount = 0
    private var complete = false
    private var removeMode = false
    private var explode = false
    private var xray = false
    private var lube = false
    private var newParts = true
    private var selKind = -1
    private var viewPreset = 0
    private lateinit var removeBtn: IconButton
    // context panels
    private val ctxPanel = act.vbox(Gravity.CENTER_HORIZONTAL)
    private val torqueBox = act.vbox(Gravity.CENTER_HORIZONTAL)
    private val tqHead = act.text("", 9.5f, C.ACCENT, C.SEMI, 1)
    private val tqName = act.text("", 12.5f, C.TEXT, C.SEMI, 1)
    private val tqGauge = GaugeView(act)
    private val tqResult = act.text("", 15f, C.GOOD, C.TITLE)
    private var tqTarget = 50f
    private val alignBox = act.vbox(Gravity.CENTER_HORIZONTAL)
    private val ringDial = RingDialView(act) { a -> act.game.cmd("ringAngle", "", a) }
    private val alignTitle = act.text("", 12.5f, C.TEXT, C.SEMI, 2)
    private val alignInfo = act.text("", 11f, C.DIM)
    private val ringBox = act.vbox(Gravity.CENTER_HORIZONTAL)
    private val timingBox = act.vbox(Gravity.CENTER_HORIZONTAL)
    private val infoCard = act.vbox()
    private var ctxOn = false

    override val root: View = FrameLayout(act).apply {
        // ---- top bar with icon tools
        topBarView = act.topBar {
            addView(IconButton(act, Icon.BACK, "", 34f) { menu() })
            addView(act.titleBlock(e.name.uppercase(), if (repair) "REPAIR · ${job!!.customer.uppercase()}" else "BUILD FROM SCRATCH",
                if (repair) C.WARN else C.TEAL), lp(WRAP, WRAP).also { it.leftMargin = act.dp(8); it.rightMargin = act.dp(14) })
            addView(act.vbox {
                addView(progress, lp(MATCH, act.dp(6)))
                addView(act.hbox {
                    addView(progText, lp(0, WRAP, 1f))
                    addView(costText)
                }, lp(MATCH, WRAP).also { it.topMargin = act.dp(4) })
            }, lp(0, WRAP, 1f).also { it.rightMargin = act.dp(14) })
            fun tool(icon: Icon, cap: String, f: (IconButton) -> Unit): IconButton {
                val b = IconButton(act, icon, cap, 32f, f)
                addView(b, lp(WRAP, WRAP).also { it.leftMargin = act.dp(2) })
                return b
            }
            tool(Icon.EXPLODE, "Explode") { explode = !explode; it.active = explode; act.game.cmd("explode", "", if (explode) 1f else 0f) }
            tool(Icon.XRAY, "X-ray") { xray = !xray; it.active = xray; act.game.cmd("xray", "", if (xray) 1f else 0f) }
            tool(Icon.FLIP, "Flip") { act.game.cmd("flip") }
            tool(Icon.VIEW, "View") { cycleView() }
            removeBtn = tool(Icon.WRENCH, if (repair) "Strip" else "Remove") { setRemove(!removeMode) }
            removeBtn.accent = C.BAD
            if (act.profile.hasTool(32)) tool(Icon.LUBE, "Lube") { lube = !lube; it.active = lube; act.game.cmd("lube", "", if (lube) 1f else 0f) }
            if (repair) {
                tool(Icon.PARTS, "New parts") { newParts = !newParts; it.active = newParts; it.setCaption(if (newParts) "New parts" else "Reuse")
                    act.game.cmd("newParts", "", if (newParts) 1f else 0f) }.active = true
                tool(Icon.DIAG, "Diagnose") { diagDialog() }
            }
            tool(Icon.HELP, "Help") { tutorialDialog(act) }
        }
        addView(topBarView, flp(MATCH, WRAP, Gravity.TOP))
        // ---- hint
        hint.background = roundRect(0xC0101419.toInt(), act.dpf(16), 0x22FFFFFF, act.dp(1))
        hint.setPadding(act.dp(14), act.dp(6), act.dp(14), act.dp(6))
        hint.maxWidth = act.dp(480)
        hint.gravity = Gravity.CENTER
        addView(hint, flp(WRAP, WRAP, Gravity.TOP or Gravity.CENTER_HORIZONTAL).also { it.topMargin = act.dp(60) })
        // ---- tray
        trayWrap.apply {
            background = GradientDrawable(GradientDrawable.Orientation.BOTTOM_TOP, intArrayOf(0xE6070A0E.toInt(), 0x99070A0E.toInt(), 0x00070A0E))
            setPadding(act.dp(10), act.dp(14), act.dp(10), act.dp(8))
            tray.isHorizontalScrollBarEnabled = false
            tray.addView(trayRow)
            addView(tray, lp(MATCH, act.dp(54)))
        }
        addView(trayWrap, flp(MATCH, WRAP, Gravity.BOTTOM))
        // ---- next part button
        nextBtn.apply {
            background = gradientRect(C.ACCENT_HI, C.ACCENT, act.dpf(24))
            elevation = act.dpf(10)
            setPadding(act.dp(16), act.dp(6), act.dp(10), act.dp(6))
            addView(act.vbox {
                addView(nextLabel)
                addView(nextSub)
            }, lp(WRAP, WRAP))
            addView(nextIcon, lp(act.dp(26), act.dp(26)).also { it.leftMargin = act.dp(8) })
            isClickable = true
            setOnClickListener {
                it.performHapticFeedback(android.view.HapticFeedbackConstants.VIRTUAL_KEY)
                act.click()
                when {
                    complete && !removeMode -> act.game.cmd("run")
                    nextKind >= 0 -> act.game.cmd("install", "", nextKind.toFloat())
                }
            }
            setOnLongClickListener { if (nextKind >= 0) act.game.cmd("installAll", "", nextKind.toFloat()); true }
            pressAnim(this)
        }
        addView(nextBtn, flp(WRAP, act.dp(46), Gravity.END or Gravity.BOTTOM).also { it.rightMargin = act.dp(14); it.bottomMargin = act.dp(84) })
        // ---- context panel (torque / align)
        ctxPanel.apply {
            background = act.glass(18f, 0xE8101419.toInt())
            elevation = act.dpf(12)
            setPadding(act.dp(12), act.dp(10), act.dp(12), act.dp(12))
            visibility = View.GONE
            torqueBox.apply {
                addView(tqHead.apply { letterSpacing = 0.14f })
                addView(tqName, lp(act.dp(172), WRAP).also { it.topMargin = act.dp(2) })
                tqName.gravity = Gravity.CENTER
                tqGauge.label = "N·m"
                tqGauge.unitScale = 1f
                addView(tqGauge, lp(act.dp(112), act.dp(112)))
                addView(tqResult, lp(WRAP, act.dp(20)))
                addView(HoldButton(act, "HOLD TO TIGHTEN", C.ACCENT) { down -> Native.setTorqueHold(down) }, lp(act.dp(172), act.dp(50)))
                addView(act.text("NEXT BOLT ›", 10f, C.DIM, C.SEMI).apply {
                    letterSpacing = 0.12f; setPadding(act.dp(10), act.dp(6), act.dp(10), 0)
                    setOnClickListener { act.click(); act.game.cmd("torqueNext") }
                })
            }
            addView(torqueBox)
            alignBox.apply {
                addView(act.text("ALIGNMENT", 9.5f, C.TEAL, C.SEMI).apply { letterSpacing = 0.14f })
                addView(alignTitle, lp(act.dp(172), WRAP).also { it.topMargin = act.dp(2) })
                alignTitle.gravity = Gravity.CENTER
                addView(alignInfo, lp(act.dp(172), WRAP).also { it.topMargin = act.dp(2) })
                alignInfo.gravity = Gravity.CENTER
                ringBox.addView(ringDial, lp(act.dp(138), act.dp(138)))
                ringBox.addView(act.button("SET RING", Btn.PRIMARY, 13f) { act.game.cmd("ringSet") }, lp(act.dp(172), act.dp(42)))
                addView(ringBox)
                timingBox.addView(act.hbox {
                    addView(act.button("◀ TOOTH", Btn.SECONDARY, 12f) { act.game.cmd("timingShift", "", -1f) }, lp(act.dp(82), act.dp(42)).also { it.rightMargin = act.dp(8) })
                    addView(act.button("TOOTH ▶", Btn.SECONDARY, 12f) { act.game.cmd("timingShift", "", 1f) }, lp(act.dp(82), act.dp(42)))
                }, lp(WRAP, WRAP).also { it.topMargin = act.dp(10) })
                timingBox.addView(act.button("LOCK TIMING", Btn.PRIMARY, 13f) { act.game.cmd("timingSet") }, lp(act.dp(172), act.dp(42)).also { it.topMargin = act.dp(8) })
                addView(timingBox)
            }
            addView(alignBox)
        }
        addView(ctxPanel, flp(WRAP, WRAP, Gravity.END or Gravity.CENTER_VERTICAL).also { it.rightMargin = act.dp(12); it.topMargin = act.dp(30) })
        // ---- info card
        infoCard.apply {
            background = act.glass(16f, 0xEE101419.toInt())
            elevation = act.dpf(10)
            setPadding(act.dp(14), act.dp(10), act.dp(14), act.dp(12))
            visibility = View.GONE
            setOnClickListener { visibility = View.GONE }
        }
        addView(infoCard, flp(act.dp(280), WRAP, Gravity.START or Gravity.TOP).also { it.leftMargin = act.dp(12); it.topMargin = act.dp(62) })
        addOnLayoutChangeListener { _, _, _, _, _, _, _, _, _ -> post { updateSafe() } }
    }

    override fun onShow() {
        act.game.cmd("tools", "", act.profile.tools.toFloat())
        act.game.cmd("newParts", "", 1f)
        if (!act.profile.tutorialSeen) tutorialDialog(act)
        costText.visibility = if (repair) View.VISIBLE else View.GONE
        if (repair) act.toast("“${job!!.complaint}”", C.WARN)
        nextLabel.text = "LOADING…"
        updateSafe()
    }

    private fun updateSafe() {
        val w = root.width.toFloat(); val h = root.height.toFloat()
        if (w <= 0 || h <= 0) return
        val t = (topBarView.height * 0.82f) / h
        if (ctxOn) act.setSafe(0.03f, t, (ctxPanel.width + act.dp(24)) / w, 0.05f)
        else act.setSafe(0.03f, t, 0.03f, (trayWrap.height + act.dp(40)) / h)
    }

    private fun showCtx(on: Boolean) {
        if (on == ctxOn) return
        ctxOn = on
        if (on) {
            ctxPanel.visibility = View.VISIBLE
            ctxPanel.alpha = 0f; ctxPanel.translationX = act.dpf(40)
            ctxPanel.animate().alpha(1f).translationX(0f).setDuration(200).start()
            trayWrap.animate().translationY(trayWrap.height.toFloat()).alpha(0f).setDuration(200).start()
            nextBtn.animate().alpha(0f).setDuration(150).withEndAction { nextBtn.visibility = View.GONE }.start()
        } else {
            Native.setTorqueHold(false)
            ctxPanel.animate().alpha(0f).translationX(act.dpf(40)).setDuration(160).withEndAction { ctxPanel.visibility = View.GONE }.start()
            trayWrap.animate().translationY(0f).alpha(1f).setDuration(220).start()
            nextBtn.visibility = View.VISIBLE
            nextBtn.animate().alpha(1f).setDuration(220).start()
        }
        root.post { updateSafe() }
    }

    private fun cycleView() {
        val presets = listOf("iso" to "3/4 view", "front" to "Front", "side" to "Side", "top" to "Top down", "bench" to "Workbench")
        viewPreset = (viewPreset + 1) % presets.size
        act.game.cmd("camera", presets[viewPreset].first)
        act.toast("Camera: ${presets[viewPreset].second}", C.DIM)
    }

    private fun setRemove(on: Boolean) {
        removeMode = on
        act.game.cmd("removeMode", "", if (on) 1f else 0f)
        removeBtn.active = on
    }

    private fun menu() {
        lateinit var close: () -> Unit
        val box = act.vbox {
            background = act.glass(20f, 0xF0141A22.toInt())
            setPadding(act.dp(22), act.dp(16), act.dp(22), act.dp(16))
            addView(act.text("PAUSED", 22f, C.TEXT, C.LOGO))
            addView(act.text(e.name, 12f, C.DIM), lp(WRAP, WRAP).also { it.bottomMargin = act.dp(10) })
            addView(act.button("RESUME", Btn.PRIMARY, 13f) { close() }, lp(act.dp(300), act.dp(44)))
            addView(act.button("SAVE & EXIT TO GARAGE", Btn.SECONDARY, 13f) {
                close(); act.game.cmd("save"); act.show(GarageScreen(act))
            }, lp(act.dp(300), act.dp(42)).also { it.topMargin = act.dp(8) })
            addView(act.button("SETTINGS", Btn.GHOST, 13f) { close(); settingsDialog(act) }, lp(act.dp(300), act.dp(40)).also { it.topMargin = act.dp(8) })
            addView(act.button(if (repair) "GIVE UP THIS JOB" else "SCRAP THIS BUILD", Btn.DANGER, 12f) {
                close()
                confirmDialog(act, if (repair) "Give up the job?" else "Scrap the build?",
                    if (repair) "The customer leaves unhappy (-1 reputation)." else "The kit is lost. No refund.") {
                    if (repair) { act.profile.rep = (act.profile.rep - 1).coerceAtLeast(0); act.profile.jobs.removeAll { it.id == job!!.id }; Jobs.refill(act.profile, act.catalog) }
                    act.abandonSession()
                    act.show(GarageScreen(act))
                }
            }, lp(act.dp(300), act.dp(40)).also { it.topMargin = act.dp(8) })
        }
        close = act.dialog(box)
    }

    override fun onBack(): Boolean { menu(); return true }

    private fun diagDialog() {
        lateinit var close: () -> Unit
        val box = act.vbox {
            background = act.glass(20f, 0xF0141A22.toInt())
            setPadding(act.dp(22), act.dp(16), act.dp(22), act.dp(16))
            addView(act.text("DIAGNOSTICS", 22f, C.TEXT, C.LOGO))
            addView(act.text("“${job?.complaint ?: ""}”", 13f, C.WARN, C.BODY_B).apply { maxWidth = act.dp(440) }, lp(WRAP, WRAP).also { it.topMargin = act.dp(6) })
            fun row(icon: Icon, label: String, sub: String, ok: Boolean, cmd: () -> Unit) {
                addView(act.hbox {
                    background = roundRect(0x12FFFFFF, act.dpf(12))
                    setPadding(act.dp(10), act.dp(8), act.dp(10), act.dp(8))
                    addView(IconView(act, icon).apply { color = if (ok) C.TEAL else C.FAINT; scaleFactor = 0.7f }, lp(act.dp(28), act.dp(28)))
                    addView(act.vbox {
                        addView(act.text(label, 14f, if (ok) C.TEXT else C.DIM, C.SEMI))
                        addView(act.text(sub, 11f, C.DIM))
                    }, lp(act.dp(330), WRAP).also { it.leftMargin = act.dp(10) })
                    setOnClickListener { act.click(); close(); cmd() }
                }, lp(WRAP, WRAP).also { it.topMargin = act.dp(8) })
            }
            row(Icon.LUBE, "Check the oil", "Pull the dipstick and read the oil.", true) { act.game.cmd("diag", "oil") }
            row(Icon.DIAG, "Compression test", if (act.profile.hasTool(4)) "Cranking pressure per cylinder." else "Needs a Compression Tester (Tool shop).", act.profile.hasTool(4)) { act.game.cmd("diag", "compression") }
            row(Icon.DIAG, "Leak-down test", if (act.profile.hasTool(8)) "Find where the air escapes." else "Needs a Leak-Down Tester (Tool shop).", act.profile.hasTool(8)) { act.game.cmd("diag", "leakdown") }
            row(Icon.PLAY, "Test run", "Start it up and listen. The engine must be complete.", true) { act.game.cmd("run") }
        }
        close = act.dialog(box)
    }

    private fun showDiag(o: JSONObject) {
        lateinit var close: () -> Unit
        val kind = o.optString("kind")
        val box = act.vbox {
            background = act.glass(20f, 0xF0141A22.toInt())
            setPadding(act.dp(22), act.dp(16), act.dp(22), act.dp(16))
            addView(act.text(when (kind) { "compression" -> "COMPRESSION TEST"; "leakdown" -> "LEAK-DOWN TEST"; else -> "OIL CHECK" }, 20f, C.TEXT, C.LOGO))
            if (kind == "oil") addView(act.text(o.optString("text"), 14f, C.TEXT).apply { maxWidth = act.dp(420) }, lp(WRAP, WRAP).also { it.topMargin = act.dp(10) })
            else {
                val v = o.optJSONArray("values")
                val where = o.optJSONArray("where")
                val unit = o.optString("unit")
                val maxV = (0 until (v?.length() ?: 0)).maxOfOrNull { v!!.getDouble(it) }?.toFloat() ?: 1f
                for (i in 0 until (v?.length() ?: 0)) {
                    val x = v!!.getDouble(i).toFloat()
                    val bad = if (kind == "compression") x < maxV * 0.85f else x > 15f
                    addView(act.hbox {
                        addView(act.text("CYL ${i + 1}", 11f, C.DIM, C.SEMI), lp(act.dp(52), WRAP))
                        addView(BarView(act).apply { value = if (kind == "compression") x / (maxV * 1.1f) else x / 100f; color = if (bad) C.BAD else C.GOOD }, lp(act.dp(170), act.dp(8)))
                        addView(act.text("  ${x.toInt()} $unit", 13f, if (bad) C.BAD else C.TEXT, C.MONO), lp(act.dp(84), WRAP))
                        where?.optString(i)?.takeIf { it != "-" }?.let { addView(act.text(it, 11f, C.WARN)) }
                    }, lp(WRAP, WRAP).also { it.topMargin = act.dp(6) })
                }
                addView(act.text(if (kind == "compression") "Healthy cylinders read within 10% of each other." else "Under 10% leakage is healthy.", 11f, C.DIM),
                    lp(WRAP, WRAP).also { it.topMargin = act.dp(10) })
            }
            addView(act.button("GOT IT", Btn.PRIMARY, 12f) { close() }, lp(MATCH, act.dp(40)).also { it.topMargin = act.dp(14) })
        }
        close = act.dialog(box)
    }

    private fun rebuildTray(o: JSONObject) {
        val items = o.optJSONArray("items") ?: return
        removeMode = o.optString("mode") == "remove"
        removeBtn.active = removeMode
        selKind = o.optInt("sel", -1)
        val scroll = tray.scrollX
        trayRow.removeAllViews()
        var shown = 0
        nextKind = -1
        nextName = ""
        nextCount = 0
        for (i in 0 until items.length()) {
            val it = items.getJSONObject(i)
            val n = it.getInt("n")
            val left = it.getInt("left")
            val k = it.getInt("k")
            if (n > 0 && nextKind < 0) { nextKind = k; nextName = it.getString("name"); nextCount = n }
            if (!removeMode && n == 0 && shown > 12) continue
            shown++
            val avail = n > 0
            val cat = it.optString("cat")
            val sel = k == selKind
            val col = catColor(cat)
            val card = act.hbox {
                background = if (sel) gradientRect(0xF0302418.toInt(), 0xF0221A12.toInt(), act.dpf(12), C.ACCENT, act.dp(1))
                else gradientRect(0xE01C232D.toInt(), 0xE0141A22.toInt(), act.dpf(12), 0x22FFFFFF, act.dp(1))
                alpha = if (avail) 1f else 0.4f
                addView(View(act).apply { background = roundRect(col, act.dpf(2)) }, lp(act.dp(3), MATCH).also { l -> l.topMargin = act.dp(8); l.bottomMargin = act.dp(8) })
                addView(act.vbox {
                    addView(act.text(it.getString("name"), 11.5f, C.TEXT, C.SEMI, 1))
                    addView(act.hbox {
                        addView(act.text(if (avail) "×$n" else "$left left", 12f, if (avail) (if (removeMode) C.BAD else C.ACCENT) else C.FAINT, C.MONO),
                            lp(WRAP, WRAP).also { l -> l.rightMargin = act.dp(5) })
                        when (it.optString("fasten")) {
                            "torque" -> addView(act.chip("TORQUE", C.WARN, 8.5f))
                            "ring", "timing" -> addView(act.chip("ALIGN", C.TEAL, 8.5f))
                        }
                        if (it.optBoolean("virt")) addView(act.chip("STEP", C.TEAL, 8.5f))
                        val dmg = it.optInt("dmg")
                        if (dmg > 0) addView(act.chip(if (removeMode) "$dmg BAD" else "$dmg NEW", C.BAD, 8.5f), lp(WRAP, WRAP).also { l -> l.leftMargin = act.dp(4) })
                        addView(View(act), lp(0, 1, 1f))
                        if (avail && n > 1) addView(act.text("ALL", 10f, C.TEAL, C.TITLE).apply {
                            letterSpacing = 0.1f
                            background = roundRect(withAlpha(C.TEAL, 0x22), act.dpf(6))
                            setPadding(act.dp(6), act.dp(1), act.dp(6), act.dp(1))
                            setOnClickListener { act.click(); act.game.cmd("installAll", "", k.toFloat()) }
                        })
                    }, lp(MATCH, WRAP).also { l -> l.topMargin = act.dp(4) })
                }, lp(0, WRAP, 1f).also { l -> l.leftMargin = act.dp(7) })
                setPadding(act.dp(5), act.dp(6), act.dp(8), act.dp(6))
                setOnClickListener {
                    if (!avail) { act.toast("Fit the parts underneath first.", C.DIM); return@setOnClickListener }
                    act.click()
                    act.game.cmd("install", "", k.toFloat())
                }
                setOnLongClickListener { act.game.cmd("select", "", k.toFloat()); true }
            }
            trayRow.addView(card, lp(act.dp(136), MATCH).also { l -> l.rightMargin = act.dp(6) })
        }
        if (shown == 0) trayRow.addView(act.text(if (removeMode) "Nothing can come off right now." else "All parts fitted!", 13f, C.DIM).apply { setPadding(act.dp(12), act.dp(16), 0, 0) })
        tray.post { tray.scrollTo(scroll, 0) }
        updateNext(nextName, nextCount)
    }

    private fun updateNext(name: String, count: Int) {
        nextBtn.visibility = if (ctxOn) View.GONE else View.VISIBLE
        when {
            complete && !removeMode -> {
                nextBtn.background = gradientRect(0xFF5CF0A0.toInt(), 0xFF22B566.toInt(), act.dpf(24))
                nextLabel.text = "FIRE IT UP"
                nextSub.text = if (repair) "TEST RUN" else "START & DYNO"
                nextIcon.icon = Icon.PLAY
            }
            nextKind >= 0 -> {
                nextBtn.background = if (removeMode) gradientRect(0xFFFF8080.toInt(), 0xFFE04848.toInt(), act.dpf(24)) else gradientRect(C.ACCENT_HI, C.ACCENT, act.dpf(24))
                nextLabel.text = (if (removeMode) "REMOVE  " else "FIT  ") + name.uppercase()
                nextSub.text = if (count > 1) "TAP: ONE  ·  HOLD: ALL $count" else "NEXT STEP"
                nextIcon.icon = Icon.NEXT
            }
            else -> {
                nextBtn.background = gradientRect(0xFF3A4350.toInt(), 0xFF2A313B.toInt(), act.dpf(24))
                nextLabel.text = if (removeMode) "NOTHING TO REMOVE" else "TIGHTEN TO CONTINUE"
                nextSub.text = if (removeMode) "TAP STRIP TO STOP" else "FINISH THE ACTIVE STEP"
                nextIcon.icon = Icon.CHECK
            }
        }
        nextLabel.maxWidth = act.dp(240)
        nextIcon.invalidate()
    }

    override fun onEvent(t: String, o: JSONObject) {
        when (t) {
            "tray" -> rebuildTray(o)
            "hint" -> showHint(o.optString("text"))
            "torque" -> {
                if (o.optBoolean("on")) {
                    torqueBox.visibility = View.VISIBLE
                    alignBox.visibility = View.GONE
                    tqName.text = o.optString("name")
                    tqTarget = o.optDouble("target").toFloat()
                    val stages = o.optInt("stages", 1)
                    tqHead.text = buildString {
                        append("TORQUE ${tqTarget.toInt()} N·m")
                        if (stages > 1) append("  ·  STAGE ${o.optInt("stage")}/$stages")
                        if (o.optInt("seqN") > 1) append("  ·  ${o.optInt("seq")}/${o.optInt("seqN")}")
                    }
                    tqGauge.max = (tqTarget * 1.5f).coerceAtLeast(10f)
                    tqGauge.majorStep = niceStep(tqGauge.max)
                    tqGauge.bandLo = tqTarget * 0.96f
                    tqGauge.bandHi = tqTarget * 1.04f
                    tqGauge.redFrom = tqTarget * 1.25f
                    showCtx(true)
                } else if (alignBox.visibility != View.VISIBLE || !ctxOn) {
                    showCtx(false)
                }
            }
            "torqueResult" -> {
                val g = o.optString("grade")
                tqResult.text = when (g) { "perfect" -> "PERFECT!"; "good" -> "GOOD"; "under" -> "UNDER · PULL AGAIN"; "over" -> "OVER-TORQUED"; "snapped" -> "SNAPPED!"; else -> g.uppercase() }
                tqResult.setTextColor(when (g) { "perfect" -> C.GOOD; "good" -> C.TEAL; "under" -> C.WARN; else -> C.BAD })
                tqResult.alpha = 1f; tqResult.scaleX = 1.3f; tqResult.scaleY = 1.3f
                tqResult.animate().scaleX(1f).scaleY(1f).setDuration(220).start()
                tqResult.animate().alpha(0.2f).setStartDelay(1000).setDuration(600).start()
            }
            "align" -> {
                if (o.optBoolean("on")) {
                    alignBox.visibility = View.VISIBLE
                    torqueBox.visibility = View.GONE
                    alignTitle.text = o.optString("name")
                    if (o.optString("kind") == "ring") {
                        ringBox.visibility = View.VISIBLE; timingBox.visibility = View.GONE
                        ringDial.angle = o.optDouble("value").toFloat()
                        ringDial.target = o.optDouble("target").toFloat()
                        ringDial.invalidate()
                        alignInfo.text = "Turn the ring gap onto the green mark"
                        alignInfo.setTextColor(C.DIM)
                    } else {
                        ringBox.visibility = View.GONE; timingBox.visibility = View.VISIBLE
                        val teeth = o.optDouble("teeth").toInt()
                        alignInfo.text = if (o.optBoolean("light")) {
                            if (teeth == 0) "Timing light: ON THE MARK" else "Timing light: ${if (teeth > 0) "+" else ""}$teeth teeth ${if (teeth > 0) "advanced" else "retarded"}"
                        } else "Line up the yellow sprocket marks with the marks above them."
                        alignInfo.setTextColor(if (o.optBoolean("light") && teeth == 0) C.GOOD else C.DIM)
                    }
                    showCtx(true)
                } else if (torqueBox.visibility != View.VISIBLE) showCtx(false)
            }
            "alignResult" -> {
                if (o.has("err")) {
                    val err = o.optDouble("err").toFloat()
                    act.toast(if (err < 15) "Ring gap spot on" else if (err < 45) "Ring gap a bit off (${err.toInt()}°)" else "Ring gaps misaligned: expect blow-by", if (err < 15) C.GOOD else if (err < 45) C.WARN else C.BAD)
                } else {
                    val t2 = o.optDouble("teeth").toInt()
                    act.toast(if (t2 == 0) "Cam timing locked on the marks" else "Locked $t2 teeth off! ${if (kotlin.math.abs(t2) >= 3) "Valves WILL hit pistons." else "Power will suffer."}",
                        if (t2 == 0) C.GOOD else C.BAD)
                }
            }
            "info" -> showInfo(o)
            "complete" -> {
                complete = true
                updateNext("", 0)
                nextBtn.scaleX = 0.85f; nextBtn.scaleY = 0.85f
                nextBtn.animate().scaleX(1f).scaleY(1f).setDuration(320).start()
                act.toast(if (repair) "Reassembled! Test-run it, then deliver." else "Engine complete! Time to fire it up.", C.GOOD)
                act.game.cmd("save")
            }
            "diag" -> showDiag(o)
            "mode" -> if (o.optString("mode") == "run") act.show(RunScreen(act, e, job))
            "report" -> handleReport(act, e, job, o)
        }
    }

    private val hideHint = Runnable { hint.animate().alpha(0f).setDuration(400).start() }

    private fun showHint(s: String) {
        if (s == hint.text.toString() && hint.alpha > 0.5f) return
        hint.text = s
        hint.alpha = 0f
        hint.animate().alpha(1f).setDuration(200).start()
        hint.removeCallbacks(hideHint)
        hint.postDelayed(hideHint, 5500)
    }

    private fun showInfo(o: JSONObject) {
        infoCard.removeAllViews()
        infoCard.addView(act.text(o.optString("name"), 15f, C.TEXT, C.TITLE))
        infoCard.addView(act.hbox {
            addView(act.chip(o.optString("cat").uppercase(), C.TEAL))
            val cond = o.optString("cond")
            addView(act.chip(cond.uppercase(), when (cond) { "DAMAGED" -> C.BAD; "Worn" -> C.WARN; "Good" -> C.GOOD; else -> C.DIM }), lp(WRAP, WRAP).also { it.leftMargin = act.dp(6) })
        }, lp(WRAP, WRAP).also { it.topMargin = act.dp(4) })
        infoCard.addView(act.text(o.optString("desc"), 12f, 0xFFC9D0DB.toInt()), lp(MATCH, WRAP).also { it.topMargin = act.dp(6) })
        val spec = o.optString("spec")
        if (spec.isNotEmpty()) infoCard.addView(act.text(spec, 12f, C.ACCENT, C.MONO), lp(MATCH, WRAP).also { it.topMargin = act.dp(6) })
        infoCard.addView(act.text("Replacement ${fmtMoney(o.optDouble("price").toInt())}  ·  tap to close", 10f, C.FAINT), lp(MATCH, WRAP).also { it.topMargin = act.dp(6) })
        infoCard.visibility = View.VISIBLE
        infoCard.alpha = 0f
        infoCard.animate().alpha(1f).setDuration(160).start()
        infoCard.removeCallbacks(hideInfo)
        infoCard.postDelayed(hideInfo, 6000)
    }

    private val hideInfo = Runnable { infoCard.visibility = View.GONE }

    override fun tick(tel: FloatArray) {
        val inst = tel[Native.T_INSTALLED]; val tot = tel[Native.T_TOTAL].coerceAtLeast(1f)
        progress.value = inst / tot
        progText.text = "${inst.toInt()} / ${tot.toInt()} PARTS  ·  ${(inst / tot * 100).toInt()}%"
        costText.text = "PARTS ${fmtMoney(tel[Native.T_COST].toInt())}"
        if (ctxOn && tel[Native.T_TQ_ACTIVE] > 0.5f) {
            val now = tel[Native.T_TQ_NOW]
            tqGauge.value = now
            tqGauge.digital = "%.1f".format(now)
            val tg = tel[Native.T_TQ_TARGET]
            val col = when {
                now > tg * 1.1f -> C.BAD
                now >= tg * 0.96f -> C.GOOD
                else -> C.ACCENT
            }
            tqGauge.digitalColor = if (col == C.ACCENT) C.TEXT else col
            tqGauge.arcColor = col
            tqGauge.invalidate()
        }
        val c = tel[Native.T_COMPLETE] > 0.5f
        if (c != complete) { complete = c; updateNext(nextName, nextCount) }
    }

    private fun niceStep(max: Float): Float = when {
        max <= 20 -> 5f
        max <= 60 -> 10f
        max <= 150 -> 25f
        max <= 300 -> 50f
        else -> 100f
    }
}

// ====================================================================== run / dyno
class RunScreen(act: MainActivity, private val e: EngineInfo, private val job: Job?) : Screen(act) {
    override val music = 0f
    override val engineGain = 1.1f
    private val tach = GaugeView(act)
    private val readouts = mutableMapOf<String, TextView>()
    private val status = act.text("ENGINE OFF", 11f, C.DIM, C.TITLE)
    private val throttle = ThrottleView(act) { v -> Native.setThrottle(v) }
    private val chart = DynoChartView(act)
    private val pv = PvChartView(act)
    private val strokeText = act.text("", 22f, C.TEXT, C.LOGO)
    private val chemText = act.text("", 11.5f, 0xFFC9D0DB.toInt())
    private val angleText = act.text("", 11f, C.DIM, C.MONO)
    private val cluster = act.vbox(Gravity.CENTER_HORIZONTAL)
    private val xrayBox = act.vbox()
    private val leftPanel = act.vbox()
    private val rightBox = act.hbox(Gravity.BOTTOM)
    private lateinit var topBarView: LinearLayout
    private val slowLabel = act.text("", 9.5f, C.DIM, C.SEMI)
    private var xray = false
    private val curveBuf = FloatArray(96 * 3)
    private var lastCurveN = -1
    private lateinit var xrayBtn: IconButton
    private lateinit var cylBtn: TextView
    private val imperial = act.profile.imperial
    private val strokeNames = arrayOf("INTAKE", "COMPRESSION", "POWER", "EXHAUST")
    private val strokeCols = intArrayOf(0xFF4DA3FF.toInt(), 0xFFE0C64A.toInt(), 0xFFFF7A2E.toInt(), 0xFFA3A9B2.toInt())

    override val root: View = FrameLayout(act).apply {
        topBarView = act.topBar {
            addView(IconButton(act, Icon.BACK, "", 34f) { leave() })
            addView(act.titleBlock(e.name.uppercase(), if (job != null) "TEST RUN · ${job.customer.uppercase()}" else "ENGINE DYNO", C.TEAL),
                lp(0, WRAP, 1f).also { it.leftMargin = act.dp(8) })
            status.setPadding(act.dp(10), act.dp(4), act.dp(10), act.dp(4))
            addView(status, lp(WRAP, WRAP).also { it.rightMargin = act.dp(10) })
            xrayBtn = IconButton(act, Icon.XRAY, "X-ray", 32f) { toggleXray() }
            addView(xrayBtn, lp(WRAP, WRAP).also { it.rightMargin = act.dp(4) })
            addView(IconButton(act, Icon.DYNO, "Dyno", 32f) { act.game.cmd("dyno") }, lp(WRAP, WRAP).also { it.rightMargin = act.dp(4) })
            addView(IconButton(act, Icon.VIEW, "View", 32f) { act.game.cmd("focus") }, lp(WRAP, WRAP).also { it.rightMargin = act.dp(10) })
            addView(act.button(if (job != null) "DELIVER ✓" else "FINISH ✓", Btn.GOOD, 13f) { finish() }, lp(WRAP, act.dp(38)))
        }
        addView(topBarView, flp(MATCH, WRAP, Gravity.TOP))
        // ---- left panel: gauge cluster or x-ray explainer
        leftPanel.apply {
            background = act.glass(18f, 0xCC0D1116.toInt())
            setPadding(act.dp(12), act.dp(10), act.dp(12), act.dp(10))
            cluster.apply {
                tach.max = (kotlin.math.ceil(e.redline / 1000f) + 1) * 1000f
                tach.redFrom = e.redline
                tach.label = "RPM ×1000"
                addView(tach, lp(act.dp(146), act.dp(146)))
                val keys = listOf(listOf("TORQUE", "POWER"), listOf(if (e.turbo) "BOOST" else "MANIFOLD", "OIL"), listOf("COOLANT", "AFR"))
                keys.forEach { row ->
                    addView(act.hbox {
                        row.forEach { k ->
                            addView(act.vbox {
                                addView(act.text(k, 8.5f, C.FAINT, C.SEMI).apply { letterSpacing = 0.14f })
                                val v = act.text("—", 14f, C.TEXT, C.MONO)
                                readouts[k] = v
                                addView(v)
                            }, lp(act.dp(84), WRAP))
                        }
                    }, lp(WRAP, WRAP).also { it.topMargin = act.dp(5) })
                }
            }
            addView(cluster)
            xrayBox.apply {
                visibility = View.GONE
                addView(act.hbox {
                    addView(strokeText, lp(0, WRAP, 1f))
                    cylBtn = act.button("CYL 1 ›", Btn.SECONDARY, 11f) { act.game.cmd("focusCyl", "", -1f) }
                    addView(cylBtn, lp(WRAP, act.dp(30)))
                })
                addView(angleText, lp(WRAP, WRAP).also { it.topMargin = act.dp(3) })
                addView(chemText, lp(act.dp(236), WRAP).also { it.topMargin = act.dp(6) })
                addView(pv, lp(act.dp(236), act.dp(72)).also { it.topMargin = act.dp(8) })
                addView(slowLabel, lp(WRAP, WRAP).also { it.topMargin = act.dp(8) })
                addView(SeekBar(act).apply {
                    max = 100
                    progress = 20
                    setOnSeekBarChangeListener(object : SeekBar.OnSeekBarChangeListener {
                        override fun onProgressChanged(s: SeekBar?, v: Int, user: Boolean) { setSlow(v) }
                        override fun onStartTrackingTouch(s: SeekBar?) {}
                        override fun onStopTrackingTouch(s: SeekBar?) {}
                    })
                }, lp(act.dp(236), WRAP))
            }
            addView(xrayBox)
        }
        addView(leftPanel, flp(WRAP, WRAP, Gravity.START or Gravity.BOTTOM).also { it.leftMargin = act.dp(12); it.bottomMargin = act.dp(12) })
        // ---- right controls
        rightBox.apply {
            addView(act.vbox {
                addView(HoldButton(act, "HOLD TO START", C.GOOD) { down -> act.game.cmd("starter", "", if (down) 1f else 0f) }, lp(act.dp(120), act.dp(58)))
                addView(act.button("STOP", Btn.DANGER, 13f) { act.game.cmd("ignition", "", 0f) }, lp(act.dp(120), act.dp(40)).also { it.topMargin = act.dp(8) })
            }, lp(WRAP, WRAP).also { it.rightMargin = act.dp(10) })
            addView(throttle, lp(act.dp(56), act.dp(200)))
        }
        addView(rightBox, flp(WRAP, WRAP, Gravity.END or Gravity.BOTTOM).also { it.rightMargin = act.dp(14); it.bottomMargin = act.dp(12) })
        // ---- dyno chart
        chart.redline = e.redline
        chart.imperial = imperial
        chart.visibility = View.GONE
        addView(chart, flp(act.dp(300), act.dp(118), Gravity.BOTTOM or Gravity.CENTER_HORIZONTAL).also { it.bottomMargin = act.dp(12) })
        addOnLayoutChangeListener { _, _, _, _, _, _, _, _, _ -> post { updateSafe() } }
    }

    private fun updateSafe() {
        val w = root.width.toFloat(); val h = root.height.toFloat()
        if (w <= 0 || h <= 0) return
        val b = if (chart.visibility == View.VISIBLE) (chart.height + act.dp(16)) / h else 0.04f
        act.setSafe((leftPanel.width + act.dp(20)) / w, topBarView.height * 0.8f / h, (rightBox.width + act.dp(20)) / w, b)
    }

    private fun setSlow(v: Int) {
        val s = 0.004f * Math.pow(250.0, v / 100.0).toFloat()
        act.game.cmd("slowmo", "", s.coerceAtMost(1f))
        slowLabel.text = "SLOW MOTION  ·  ${"%.1f".format(s.coerceAtMost(1f) * 100)}% SPEED"
    }

    override fun onShow() {
        setSlow(20)
        act.toast("Hold START to crank it. Drag the throttle up to rev.", C.TEAL)
    }

    private fun toggleXray() {
        xray = !xray
        act.game.cmd("xray", "", if (xray) 1f else 0f)
        xrayBtn.active = xray
        cluster.visibility = if (xray) View.GONE else View.VISIBLE
        xrayBox.visibility = if (xray) View.VISIBLE else View.GONE
        chart.visibility = if (!xray && lastCurveN > 1) View.VISIBLE else View.GONE
        root.post { updateSafe() }
    }

    private fun leave() {
        Native.setThrottle(0f)
        act.game.cmd("workshop")
        act.show(WorkshopScreen(act, e, job))
    }

    private fun finish() {
        confirmDialog(act, if (job != null) "Deliver to ${job.customer}?" else "Finish this build?",
            if (job != null) "If the fault is still there, they'll bring it back and pay only for diagnosis." else "The engine goes on your shelf, valued by build quality and dyno numbers.", "CONFIRM") {
            Native.setThrottle(0f)
            act.game.cmd("finish")
        }
    }

    override fun onBack(): Boolean { leave(); return true }

    override fun onEvent(t: String, o: JSONObject) {
        when (t) {
            "dyno" -> act.toast("DYNO  ${(o.optDouble("peakKw") * 1.341).toInt()} hp @ ${o.optInt("peakKwRpm")}  ·  ${o.optInt("peakNm")} Nm @ ${o.optInt("peakNmRpm")}", C.GOOD)
            "failure" -> {
                lateinit var close: () -> Unit
                val box = act.vbox {
                    background = act.glass(20f, 0xF0141A22.toInt())
                    setPadding(act.dp(22), act.dp(16), act.dp(22), act.dp(16))
                    addView(act.text("ENGINE FAILURE", 22f, C.BAD, C.LOGO))
                    addView(act.text(o.optString("text"), 14f, C.TEXT).apply { maxWidth = act.dp(440) }, lp(WRAP, WRAP).also { it.topMargin = act.dp(8) })
                    addView(act.button("BACK TO THE WORKSHOP", Btn.PRIMARY, 13f) { close(); leave() }, lp(MATCH, act.dp(42)).also { it.topMargin = act.dp(14) })
                }
                close = act.dialog(box, false)
            }
            "report" -> handleReport(act, e, job, o)
            "mode" -> if (o.optString("mode") != "run") act.show(WorkshopScreen(act, e, job))
        }
    }

    override fun tick(tel: FloatArray) {
        val rpm = tel[Native.T_RPM]
        val running = tel[Native.T_RUNNING] > 0.5f
        val crank = tel[Native.T_CRANKING] > 0.5f
        val dyno = tel[Native.T_DYNO] > 0.5f
        val lim = tel[Native.T_LIMITER] > 0.5f
        if (!xray) {
            tach.value = rpm
            tach.digital = rpm.toInt().toString()
            tach.digitalColor = if (lim) C.BAD else C.TEXT
            tach.arcColor = if (rpm > e.redline * 0.92f) C.BAD else if (dyno) C.TEAL else C.ACCENT
            tach.invalidate()
            val nm = tel[Native.T_TORQUE]; val kw = tel[Native.T_KW]
            readouts["TORQUE"]?.text = if (imperial) "%.0f lb-ft".format(nm * 0.7376f) else "%.0f Nm".format(nm)
            readouts["POWER"]?.text = "%.0f hp".format((kw * 1.341f).coerceAtLeast(0f))
            readouts["BOOST"]?.text = if (imperial) "%.1f psi".format(tel[Native.T_BOOST] * 14.5f) else "%.2f bar".format(tel[Native.T_BOOST])
            readouts["MANIFOLD"]?.text = "%.0f kPa".format(tel[Native.T_MAP] * 100f)
            readouts["OIL"]?.text = "%.0f psi".format(tel[Native.T_OIL])
            val cool = tel[Native.T_COOLANT]
            readouts["COOLANT"]?.text = if (imperial) "%.0f °F".format(cool * 1.8f + 32) else "%.0f °C".format(cool)
            readouts["COOLANT"]?.setTextColor(if (cool > 108) C.BAD else C.TEXT)
            readouts["OIL"]?.setTextColor(if (running && tel[Native.T_OIL] < 12) C.BAD else C.TEXT)
            readouts["AFR"]?.text = if (running) "%.1f:1".format(tel[Native.T_AFR]) else "—"
        }
        status.text = when {
            dyno -> "DYNO PULL ${(tel[Native.T_DYNO_PROG] * 100).toInt()}%"
            lim -> "REV LIMITER"
            running -> "RUNNING · ${rpm.toInt()} RPM"
            crank -> "CRANKING…"
            else -> "ENGINE OFF"
        }
        val sc = when { dyno -> C.TEAL; lim -> C.BAD; running -> C.GOOD; crank -> C.WARN; else -> C.DIM }
        status.setTextColor(sc)
        status.background = roundRect(withAlpha(sc, 0x22), act.dpf(10), withAlpha(sc, 0x88), act.dp(1))
        if (dyno) throttle.setExternal(1f)
        val n = Native.curve(curveBuf)
        if (n != lastCurveN) {
            lastCurveN = n
            chart.set(curveBuf, n)
            val vis = (n > 1 || dyno) && !xray
            if (vis != (chart.visibility == View.VISIBLE)) { chart.visibility = if (vis) View.VISIBLE else View.GONE; root.post { updateSafe() } }
        }
        if (xray) {
            val st = tel[Native.T_FOCUS_STROKE].toInt().coerceIn(0, 3)
            strokeText.text = strokeNames[st]
            strokeText.setTextColor(strokeCols[st])
            cylBtn.text = "CYL ${tel[Native.T_FOCUS_NUM].toInt()} ›"
            angleText.text = "CRANK %3.0f°/720  ·  %.1f BAR".format(tel[Native.T_FOCUS_DEG], tel[Native.T_FOCUS_P])
            chemText.text = chemistry(st, running)
            pv.curV = tel[Native.T_FOCUS_V]
            pv.curP = tel[Native.T_FOCUS_P]
            pv.refresh()
        }
    }

    private fun chemistry(stroke: Int, running: Boolean): String {
        if (!running) return "Start the engine to watch the four strokes. Tap a cylinder in 3D to follow it."
        val diesel = e.diesel
        return when (stroke) {
            0 -> if (diesel) "Intake valve open. The piston falls and pulls in pure air${if (e.turbo) ", rammed in by the turbo" else ""}. No fuel yet."
                 else "Intake valve open. The piston falls, drawing in air and fuel mist at about 14.7 : 1."
            1 -> if (diesel) "Valves shut. Air is squeezed ${"%.1f".format(e.cr)} : 1 and heats past 500 °C, hot enough to light diesel."
                 else "Valves shut. The mixture is squeezed ${"%.1f".format(e.cr)} : 1. The spark fires about 20° before the top."
            2 -> if (diesel) "Fuel sprays in and ignites: C₁₂H₂₃ + 17.75 O₂ → 12 CO₂ + 11.5 H₂O + heat."
                 else "The flame front races out: C₈H₁₈ + 12.5 O₂ → 8 CO₂ + 9 H₂O + heat. Pressure drives the piston down."
            else -> "Exhaust valve open. The piston rises and pushes out CO₂, steam and nitrogen at up to 850 °C."
        }
    }
}
