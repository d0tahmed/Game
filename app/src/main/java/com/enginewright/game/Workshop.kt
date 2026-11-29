package com.enginewright.game

import android.view.Gravity
import android.view.View
import android.widget.FrameLayout
import android.widget.HorizontalScrollView
import android.widget.LinearLayout
import android.widget.SeekBar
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

// ====================================================================== workshop
class WorkshopScreen(act: MainActivity, private val e: EngineInfo, private val job: Job?) : Screen(act) {
    private val repair = job != null
    private val progress = BarView(act)
    private val progText = act.text("", 12f, C.DIM, C.MONO)
    private val costText = act.text("", 13f, C.WARN, C.MONO)
    private val hint = act.text("", 12f, C.TEXT)
    private val trayRow = act.hbox(Gravity.CENTER_VERTICAL)
    private val tray = HorizontalScrollView(act)
    private val trayModeText = act.text("", 10f, C.ACCENT, C.TITLE)
    private val fireBtn = act.button("FIRE IT UP  ▶", Btn.GOOD, 16f) { act.game.cmd("run") }
    private var removeMode = false
    private var explode = false
    private var xray = false
    private var lube = false
    private var newParts = true
    private var selKind = -1
    private lateinit var removeBtn: TextView
    private lateinit var explodeBtn: TextView
    private lateinit var xrayBtn: TextView
    // torque
    private val torquePanel = act.vbox(Gravity.CENTER_HORIZONTAL)
    private val tqName = act.text("", 13f, C.TEXT, C.TITLE, 2)
    private val tqInfo = act.text("", 11f, C.DIM)
    private val tqGauge = GaugeView(act)
    private val tqResult = act.text("", 16f, C.GOOD, C.TITLE)
    private var tqTarget = 50f
    // align
    private val alignPanel = act.vbox(Gravity.CENTER_HORIZONTAL)
    private val ringDial = RingDialView(act) { a -> act.game.cmd("ringAngle", "", a) }
    private val alignTitle = act.text("", 13f, C.TEXT, C.TITLE, 2)
    private val alignInfo = act.text("", 12f, C.DIM)
    private val ringBox = act.vbox(Gravity.CENTER_HORIZONTAL)
    private val timingBox = act.vbox(Gravity.CENTER_HORIZONTAL)
    private var alignKind = ""
    // info
    private val infoCard = act.vbox()

    override val root: View = FrameLayout(act).apply {
        // ---- top bar
        val top = act.hbox {
            background = roundRect(0xC0101318.toInt(), 0f)
            setPadding(act.dp(8), act.dp(4), act.dp(12), act.dp(4))
            addView(act.button("◀", Btn.GHOST, 15f) { menu() }, lp(act.dp(46), act.dp(36)))
            addView(act.vbox {
                addView(act.text(e.name.uppercase(), 15f, C.TEXT, C.TITLE))
                addView(act.text(if (repair) "REPAIR · ${job!!.customer}" else "BUILD FROM SCRATCH", 10f, if (repair) C.WARN else C.TEAL, C.TITLE))
            }, lp(WRAP, WRAP).also { it.leftMargin = act.dp(8); it.rightMargin = act.dp(14) })
            addView(progress, lp(0, act.dp(8), 1f))
            addView(progText, lp(WRAP, WRAP).also { it.leftMargin = act.dp(10) })
            addView(costText, lp(WRAP, WRAP).also { it.leftMargin = act.dp(16) })
            addView(act.button("?", Btn.GHOST, 14f) { tutorialDialog(act) }, lp(act.dp(40), act.dp(36)).also { it.leftMargin = act.dp(10) })
        }
        addView(top, flp(MATCH, WRAP, Gravity.TOP))
        // ---- hint
        hint.background = roundRect(0xA0101318.toInt(), act.dpf(10))
        hint.setPadding(act.dp(12), act.dp(6), act.dp(12), act.dp(6))
        hint.maxWidth = act.dp(520)
        addView(hint, flp(WRAP, WRAP, Gravity.TOP or Gravity.CENTER_HORIZONTAL).also { it.topMargin = act.dp(52) })
        // ---- left tools
        val tools = act.vbox {
            fun tool(label: String, f: (TextView) -> Unit): TextView {
                lateinit var b: TextView
                b = act.button(label, Btn.SECONDARY, 10f) { f(b) }
                b.setPadding(act.dp(6), act.dp(6), act.dp(6), act.dp(6))
                addView(b, lp(act.dp(84), act.dp(36)).also { it.bottomMargin = act.dp(6) })
                return b
            }
            explodeBtn = tool("EXPLODE") { explode = !explode; act.game.cmd("explode", "", if (explode) 1f else 0f); styleToggle(it, explode) }
            xrayBtn = tool("X-RAY") { xray = !xray; act.game.cmd("xray", "", if (xray) 1f else 0f); styleToggle(it, xray) }
            tool("FLIP STAND") { act.game.cmd("flip") }
            tool("RESET VIEW") { act.game.cmd("focus") }
            tool("BENCH") { act.game.cmd("camera", "bench") }
            removeBtn = tool(if (repair) "TEARDOWN" else "REMOVE") { setRemove(!removeMode) }
            if (act.profile.hasTool(32)) tool("LUBE: OFF") { lube = !lube; act.game.cmd("lube", "", if (lube) 1f else 0f); it.text = if (lube) "LUBE: ON" else "LUBE: OFF"; styleToggle(it, lube) }
            if (repair) {
                tool("NEW PARTS") { newParts = !newParts; act.game.cmd("newParts", "", if (newParts) 1f else 0f); it.text = if (newParts) "NEW PARTS" else "REUSE OLD"; styleToggle(it, newParts) }
                    .also { styleToggle(it, true) }
                tool("DIAGNOSE") { diagDialog() }
            }
        }
        addView(tools, flp(WRAP, WRAP, Gravity.START or Gravity.CENTER_VERTICAL).also { it.leftMargin = act.dp(8); it.topMargin = act.dp(8) })
        // ---- fire button
        fireBtn.visibility = View.GONE
        addView(fireBtn, flp(act.dp(200), act.dp(52), Gravity.END or Gravity.CENTER_VERTICAL).also { it.rightMargin = act.dp(14) })
        // ---- tray
        val trayWrap = act.vbox {
            background = roundRect(0xB00C0F13.toInt(), 0f)
            setPadding(act.dp(8), act.dp(4), act.dp(8), act.dp(6))
            addView(trayModeText, lp(WRAP, WRAP).also { it.bottomMargin = act.dp(3); it.leftMargin = act.dp(4) })
            tray.isHorizontalScrollBarEnabled = false
            tray.addView(trayRow)
            addView(tray, lp(MATCH, act.dp(84)))
        }
        addView(trayWrap, flp(MATCH, WRAP, Gravity.BOTTOM))
        // ---- torque panel
        torquePanel.apply {
            background = act.panel(0xE8121720.toInt(), 16f)
            setPadding(act.dp(12), act.dp(10), act.dp(12), act.dp(12))
            visibility = View.GONE
            addView(act.text("TORQUE WRENCH", 10f, C.ACCENT, C.TITLE).apply { letterSpacing = 0.2f })
            addView(tqName, lp(act.dp(200), WRAP).also { it.topMargin = act.dp(2) })
            tqName.gravity = Gravity.CENTER
            addView(tqInfo)
            tqGauge.label = "N·m"
            tqGauge.unitScale = 1f
            addView(tqGauge, lp(act.dp(150), act.dp(150)))
            addView(tqResult, lp(WRAP, act.dp(22)))
            addView(HoldButton(act, "HOLD TO TIGHTEN", C.ACCENT) { down -> Native.setTorqueHold(down) }, lp(act.dp(190), act.dp(58)))
            addView(act.button("NEXT BOLT", Btn.GHOST, 10f) { act.game.cmd("torqueNext") }, lp(act.dp(190), act.dp(32)).also { it.topMargin = act.dp(6) })
        }
        addView(torquePanel, flp(WRAP, WRAP, Gravity.END or Gravity.CENTER_VERTICAL).also { it.rightMargin = act.dp(12); it.topMargin = act.dp(10) })
        // ---- align panel
        alignPanel.apply {
            background = act.panel(0xE8121720.toInt(), 16f)
            setPadding(act.dp(12), act.dp(10), act.dp(12), act.dp(12))
            visibility = View.GONE
            addView(alignTitle, lp(act.dp(210), WRAP))
            alignTitle.gravity = Gravity.CENTER
            addView(alignInfo, lp(WRAP, WRAP).also { it.topMargin = act.dp(2) })
            ringBox.addView(ringDial, lp(act.dp(170), act.dp(170)))
            ringBox.addView(act.button("SET RING", Btn.PRIMARY, 13f) { act.game.cmd("ringSet") }, lp(act.dp(190), act.dp(44)))
            addView(ringBox)
            timingBox.addView(act.hbox {
                addView(act.button("◀ 1 TOOTH", Btn.SECONDARY, 12f) { act.game.cmd("timingShift", "", -1f) }, lp(act.dp(100), act.dp(44)).also { it.rightMargin = act.dp(8) })
                addView(act.button("1 TOOTH ▶", Btn.SECONDARY, 12f) { act.game.cmd("timingShift", "", 1f) }, lp(act.dp(100), act.dp(44)))
            }, lp(WRAP, WRAP).also { it.topMargin = act.dp(10) })
            timingBox.addView(act.button("LOCK TIMING", Btn.PRIMARY, 13f) { act.game.cmd("timingSet") }, lp(act.dp(208), act.dp(44)).also { it.topMargin = act.dp(8) })
            addView(timingBox)
        }
        addView(alignPanel, flp(WRAP, WRAP, Gravity.END or Gravity.CENTER_VERTICAL).also { it.rightMargin = act.dp(12); it.topMargin = act.dp(10) })
        // ---- info card
        infoCard.apply {
            background = act.panel(0xEE121720.toInt(), 14f)
            setPadding(act.dp(14), act.dp(10), act.dp(14), act.dp(12))
            visibility = View.GONE
            setOnClickListener { visibility = View.GONE }
        }
        addView(infoCard, flp(act.dp(300), WRAP, Gravity.START or Gravity.TOP).also { it.leftMargin = act.dp(104); it.topMargin = act.dp(96) })
    }

    override fun onShow() {
        act.game.cmd("tools", "", act.profile.tools.toFloat())
        act.game.cmd("newParts", "", 1f)
        if (!act.profile.tutorialSeen) tutorialDialog(act)
        costText.visibility = if (repair) View.VISIBLE else View.GONE
        if (repair) act.toast("Customer says: “${job!!.complaint}”", C.WARN)
    }

    private fun styleToggle(b: TextView, on: Boolean) {
        b.setTextColor(if (on) 0xFF1A0E02.toInt() else C.TEXT)
        b.background = roundRect(if (on) C.TEAL else 0xFF262E3A.toInt(), act.dpf(10), 0x40FFFFFF, act.dp(1))
    }

    private fun setRemove(on: Boolean) {
        removeMode = on
        act.game.cmd("removeMode", "", if (on) 1f else 0f)
        removeBtn.text = if (on) "DONE" else if (repair) "TEARDOWN" else "REMOVE"
        styleToggle(removeBtn, on)
    }

    private fun menu() {
        lateinit var close: () -> Unit
        val box = act.vbox {
            background = act.panel(C.PANEL2, 16f)
            setPadding(act.dp(20), act.dp(16), act.dp(20), act.dp(16))
            addView(act.text("WORKSHOP", 18f, C.TEXT, C.TITLE))
            addView(act.button("SAVE & EXIT TO GARAGE", Btn.PRIMARY, 13f) {
                close(); act.game.cmd("save"); act.show(GarageScreen(act))
            }, lp(act.dp(300), act.dp(44)).also { it.topMargin = act.dp(12) })
            addView(act.button("SETTINGS", Btn.SECONDARY, 13f) { close(); settingsDialog(act) }, lp(act.dp(300), act.dp(44)).also { it.topMargin = act.dp(8) })
            addView(act.button(if (repair) "GIVE UP THIS JOB" else "SCRAP THIS BUILD", Btn.DANGER, 13f) {
                close()
                confirmDialog(act, if (repair) "Give up the job?" else "Scrap the build?",
                    if (repair) "The customer leaves unhappy (-1 reputation)." else "The kit is lost. No refund.") {
                    if (repair) { act.profile.rep = (act.profile.rep - 1).coerceAtLeast(0); act.profile.jobs.removeAll { it.id == job!!.id }; Jobs.refill(act.profile, act.catalog) }
                    act.abandonSession()
                    act.show(GarageScreen(act))
                }
            }, lp(act.dp(300), act.dp(44)).also { it.topMargin = act.dp(8) })
            addView(act.button("RESUME", Btn.GHOST, 13f) { close() }, lp(act.dp(300), act.dp(40)).also { it.topMargin = act.dp(8) })
        }
        close = act.dialog(box)
    }

    override fun onBack(): Boolean { menu(); return true }

    private fun diagDialog() {
        lateinit var close: () -> Unit
        val box = act.vbox {
            background = act.panel(C.PANEL2, 16f)
            setPadding(act.dp(20), act.dp(16), act.dp(20), act.dp(16))
            addView(act.text("DIAGNOSTICS", 18f, C.TEXT, C.TITLE))
            addView(act.text("“${job?.complaint ?: ""}”", 13f, C.WARN).apply { maxWidth = act.dp(440) }, lp(WRAP, WRAP).also { it.topMargin = act.dp(6) })
            fun row(label: String, sub: String, cmd: () -> Unit) {
                addView(act.hbox {
                    addView(act.text(sub, 12f, C.DIM).apply { maxWidth = act.dp(260) }, lp(act.dp(270), WRAP))
                    addView(act.button(label, Btn.SECONDARY, 12f) { cmd() }, lp(act.dp(170), act.dp(40)))
                }, lp(WRAP, WRAP).also { it.topMargin = act.dp(10) })
            }
            row("CHECK OIL", "Pull the dipstick and look at the oil.") { close(); act.game.cmd("diag", "oil") }
            row("COMPRESSION", if (act.profile.hasTool(4)) "Cranking pressure per cylinder." else "Needs a Compression Tester.") { close(); act.game.cmd("diag", "compression") }
            row("LEAK-DOWN", if (act.profile.hasTool(8)) "Find where the air escapes." else "Needs a Leak-Down Tester.") { close(); act.game.cmd("diag", "leakdown") }
            row("TEST RUN", "Start it up and listen (engine must be complete).") { close(); act.game.cmd("run") }
            addView(act.button("CLOSE", Btn.GHOST, 12f) { close() }, lp(MATCH, act.dp(40)).also { it.topMargin = act.dp(14) })
        }
        close = act.dialog(box)
    }

    private fun showDiag(o: JSONObject) {
        lateinit var close: () -> Unit
        val kind = o.optString("kind")
        val box = act.vbox {
            background = act.panel(C.PANEL2, 16f)
            setPadding(act.dp(20), act.dp(16), act.dp(20), act.dp(16))
            addView(act.text(when (kind) { "compression" -> "COMPRESSION TEST"; "leakdown" -> "LEAK-DOWN TEST"; else -> "OIL CHECK" }, 18f, C.TEXT, C.TITLE))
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
                        addView(act.text("CYL ${i + 1}", 12f, C.DIM, C.TITLE), lp(act.dp(56), WRAP))
                        val bar = BarView(act).apply { value = if (kind == "compression") x / (maxV * 1.1f) else x / 100f; color = if (bad) C.BAD else C.GOOD }
                        addView(bar, lp(act.dp(180), act.dp(10)))
                        addView(act.text("  ${x.toInt()} $unit", 13f, if (bad) C.BAD else C.TEXT, C.MONO), lp(act.dp(90), WRAP))
                        where?.optString(i)?.takeIf { it != "-" }?.let { addView(act.text(it, 11f, C.WARN)) }
                    }, lp(WRAP, WRAP).also { it.topMargin = act.dp(6) })
                }
                addView(act.text(if (kind == "compression") "Healthy cylinders read within 10% of each other." else "Under 10% leakage is healthy.", 11f, C.DIM),
                    lp(WRAP, WRAP).also { it.topMargin = act.dp(10) })
            }
            addView(act.button("OK", Btn.PRIMARY, 12f) { close() }, lp(MATCH, act.dp(40)).also { it.topMargin = act.dp(14) })
        }
        close = act.dialog(box)
    }

    private fun rebuildTray(o: JSONObject) {
        val items = o.optJSONArray("items") ?: return
        removeMode = o.optString("mode") == "remove"
        selKind = o.optInt("sel", -1)
        trayModeText.text = if (removeMode) "TEARDOWN · TAP A PART TO REMOVE IT (OR TAP GLOWING RED PARTS IN 3D)" else "PARTS TRAY · TAP TO FIT · GLOWING OUTLINES SHOW WHERE"
        trayModeText.setTextColor(if (removeMode) C.BAD else C.ACCENT)
        val scroll = tray.scrollX
        trayRow.removeAllViews()
        var shown = 0
        for (i in 0 until items.length()) {
            val it = items.getJSONObject(i)
            val n = it.getInt("n")
            val left = it.getInt("left")
            if (!removeMode && n == 0 && shown > 14) continue
            shown++
            val k = it.getInt("k")
            val avail = n > 0
            val cat = it.optString("cat")
            val card = act.vbox {
                val sel = k == selKind
                background = roundRect(if (sel) 0xF0262F3B.toInt() else 0xE0181D25.toInt(), act.dpf(10), if (sel) C.ACCENT else catColor(cat) and 0x00FFFFFF or 0x55000000, act.dp(if (sel) 2 else 1))
                setPadding(act.dp(8), act.dp(6), act.dp(8), act.dp(6))
                alpha = if (avail) 1f else 0.38f
                addView(act.text(it.getString("name"), 11f, C.TEXT, C.BODY_B, 2), lp(MATCH, act.dp(28)))
                addView(act.hbox {
                    val cnt = if (removeMode) "×$n" else if (avail) "×$n" else "0/$left"
                    addView(act.text(cnt, 13f, if (avail) C.ACCENT else C.DIM, C.MONO), lp(WRAP, WRAP).also { l -> l.rightMargin = act.dp(5) })
                    when (it.optString("fasten")) {
                        "torque" -> addView(act.chip("TORQUE", C.WARN))
                        "snug" -> addView(act.chip("BOLT", C.DIM))
                        "ring", "timing" -> addView(act.chip("ALIGN", C.TEAL))
                    }
                    if (it.optBoolean("virt")) addView(act.chip("STEP", C.TEAL))
                    val dmg = it.optInt("dmg")
                    if (dmg > 0) addView(act.chip(if (removeMode) "$dmg BAD" else "$dmg NEW", C.BAD), lp(WRAP, WRAP).also { l -> l.leftMargin = act.dp(4) })
                })
                if (avail && n > 1) {
                    addView(act.text(if (removeMode) "REMOVE ALL ›" else "FIT ALL ›", 10f, C.TEAL, C.TITLE).apply {
                        setPadding(0, act.dp(3), 0, 0)
                        setOnClickListener { act.click(); act.game.cmd("installAll", "", k.toFloat()) }
                    })
                }
                setOnClickListener {
                    if (!avail) { act.toast("Fit the parts underneath first.", C.DIM); return@setOnClickListener }
                    act.click()
                    act.game.cmd("install", "", k.toFloat())
                }
                setOnLongClickListener { act.game.cmd("select", "", k.toFloat()); true }
            }
            trayRow.addView(card, lp(act.dp(128), MATCH).also { l -> l.rightMargin = act.dp(6) })
        }
        if (shown == 0) trayRow.addView(act.text(if (removeMode) "Nothing can come off right now." else "All parts fitted!", 13f, C.DIM).apply { setPadding(act.dp(12), act.dp(20), 0, 0) })
        tray.post { tray.scrollTo(scroll, 0) }
    }

    override fun onEvent(t: String, o: JSONObject) {
        when (t) {
            "tray" -> rebuildTray(o)
            "hint" -> hint.text = o.optString("text")
            "torque" -> {
                if (o.optBoolean("on")) {
                    torquePanel.visibility = View.VISIBLE
                    alignPanel.visibility = View.GONE
                    tqName.text = o.optString("name")
                    tqTarget = o.optDouble("target").toFloat()
                    val stages = o.optInt("stages", 1)
                    tqInfo.text = buildString {
                        append("Spec ${tqTarget.toInt()} N·m")
                        if (stages > 1) append(" · stage ${o.optInt("stage")}/$stages")
                        if (o.optInt("seqN") > 1) append(" · bolt ${o.optInt("seq")}/${o.optInt("seqN")}")
                        if (o.optBoolean("click")) append(" · click wrench")
                    }
                    tqGauge.max = (tqTarget * 1.5f).coerceAtLeast(10f)
                    tqGauge.majorStep = niceStep(tqGauge.max)
                    tqGauge.bandLo = tqTarget * 0.96f
                    tqGauge.bandHi = tqTarget * 1.04f
                    tqGauge.redFrom = tqTarget * 1.25f
                } else {
                    torquePanel.visibility = View.GONE
                    Native.setTorqueHold(false)
                }
            }
            "torqueResult" -> {
                val g = o.optString("grade")
                tqResult.text = when (g) { "perfect" -> "PERFECT"; "good" -> "GOOD"; "under" -> "UNDER - PULL AGAIN"; "over" -> "OVER-TORQUED"; "snapped" -> "SNAPPED!"; else -> g.uppercase() }
                tqResult.setTextColor(when (g) { "perfect" -> C.GOOD; "good" -> C.TEAL; "under" -> C.WARN; else -> C.BAD })
                tqResult.alpha = 1f
                tqResult.animate().alpha(0.25f).setStartDelay(900).setDuration(600).start()
            }
            "align" -> {
                if (o.optBoolean("on")) {
                    alignPanel.visibility = View.VISIBLE
                    torquePanel.visibility = View.GONE
                    alignKind = o.optString("kind")
                    alignTitle.text = o.optString("name")
                    if (alignKind == "ring") {
                        ringBox.visibility = View.VISIBLE; timingBox.visibility = View.GONE
                        ringDial.angle = o.optDouble("value").toFloat()
                        ringDial.target = o.optDouble("target").toFloat()
                        ringDial.invalidate()
                        alignInfo.text = "Drag the gap onto the green mark"
                    } else {
                        ringBox.visibility = View.GONE; timingBox.visibility = View.VISIBLE
                        val teeth = o.optDouble("teeth").toInt()
                        alignInfo.text = if (o.optBoolean("light")) {
                            if (teeth == 0) "Timing light: ON THE MARK" else "Timing light: ${if (teeth > 0) "+" else ""}$teeth teeth ${if (teeth > 0) "advanced" else "retarded"}"
                        } else "Line up the yellow sprocket mark\nwith the mark above it. (A timing light reads it for you.)"
                        alignInfo.setTextColor(if (o.optBoolean("light") && teeth == 0) C.GOOD else C.DIM)
                    }
                } else alignPanel.visibility = View.GONE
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
                fireBtn.visibility = View.VISIBLE
                fireBtn.scaleX = 0.8f; fireBtn.scaleY = 0.8f
                fireBtn.animate().scaleX(1f).scaleY(1f).setDuration(300).start()
                act.toast(if (repair) "Reassembled! Test run it, then deliver." else "Engine complete! Time to fire it up.", C.GOOD)
                act.game.cmd("save")
            }
            "diag" -> showDiag(o)
            "mode" -> if (o.optString("mode") == "run") act.show(RunScreen(act, e, job))
            "report" -> handleReport(act, e, job, o)
        }
    }

    private fun showInfo(o: JSONObject) {
        infoCard.removeAllViews()
        infoCard.addView(act.text(o.optString("name"), 15f, C.TEXT, C.TITLE))
        infoCard.addView(act.hbox {
            addView(act.chip(o.optString("cat").uppercase(), C.TEAL))
            val cond = o.optString("cond")
            addView(act.chip(cond.uppercase(), when (cond) { "DAMAGED" -> C.BAD; "Worn" -> C.WARN; "Good" -> C.GOOD; else -> C.DIM }), lp(WRAP, WRAP).also { it.leftMargin = act.dp(6) })
        }, lp(WRAP, WRAP).also { it.topMargin = act.dp(4) })
        infoCard.addView(act.text(o.optString("desc"), 12f, C.TEXT), lp(MATCH, WRAP).also { it.topMargin = act.dp(6) })
        val spec = o.optString("spec")
        if (spec.isNotEmpty()) infoCard.addView(act.text(spec, 12f, C.ACCENT, C.MONO), lp(MATCH, WRAP).also { it.topMargin = act.dp(6) })
        infoCard.addView(act.text("Replacement ${fmtMoney(o.optDouble("price").toInt())} · tap to close", 10f, C.DIM), lp(MATCH, WRAP).also { it.topMargin = act.dp(6) })
        infoCard.visibility = View.VISIBLE
        infoCard.removeCallbacks(hideInfo)
        infoCard.postDelayed(hideInfo, 6000)
    }

    private val hideInfo = Runnable { infoCard.visibility = View.GONE }

    override fun tick(tel: FloatArray) {
        val inst = tel[Native.T_INSTALLED]; val tot = tel[Native.T_TOTAL].coerceAtLeast(1f)
        progress.value = inst / tot
        progText.text = "${inst.toInt()}/${tot.toInt()}"
        costText.text = "PARTS ${fmtMoney(tel[Native.T_COST].toInt())}"
        if (torquePanel.visibility == View.VISIBLE && tel[Native.T_TQ_ACTIVE] > 0.5f) {
            val now = tel[Native.T_TQ_NOW]
            tqGauge.value = now
            tqGauge.digital = "%.1f".format(now)
            val tg = tel[Native.T_TQ_TARGET]
            tqGauge.digitalColor = when {
                now > tg * 1.1f -> C.BAD
                now >= tg * 0.96f -> C.GOOD
                else -> C.TEXT
            }
            tqGauge.invalidate()
        }
        if (fireBtn.visibility == View.VISIBLE && tel[Native.T_COMPLETE] < 0.5f) fireBtn.visibility = View.GONE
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
    private val tach = GaugeView(act)
    private val readouts = mutableMapOf<String, TextView>()
    private val status = act.text("OFF", 12f, C.DIM, C.TITLE)
    private val throttle = ThrottleView(act) { v -> Native.setThrottle(v) }
    private val chart = DynoChartView(act)
    private val pv = PvChartView(act)
    private val strokeText = act.text("", 20f, C.TEXT, C.TITLE)
    private val chemText = act.text("", 12f, C.TEXT)
    private val angleText = act.text("", 12f, C.DIM, C.MONO)
    private val xrayPanel = act.vbox()
    private val slowLabel = act.text("", 10f, C.DIM, C.TITLE)
    private var xray = false
    private val curveBuf = FloatArray(96 * 3)
    private var lastCurveN = -1
    private var ign = false
    private lateinit var xrayBtn: TextView
    private lateinit var cylBtn: TextView
    private val imperial = act.profile.imperial
    private val strokeNames = arrayOf("INTAKE", "COMPRESSION", "POWER", "EXHAUST")
    private val strokeCols = intArrayOf(0xFF4DA3FF.toInt(), 0xFFE0C64A.toInt(), 0xFFFF7A2E.toInt(), 0xFF9AA0A8.toInt())

    override val root: View = FrameLayout(act).apply {
        val top = act.hbox {
            background = roundRect(0xC0101318.toInt(), 0f)
            setPadding(act.dp(8), act.dp(4), act.dp(12), act.dp(4))
            addView(act.button("◀ WORKSHOP", Btn.GHOST, 12f) { leave() }, lp(WRAP, act.dp(36)))
            addView(act.text(e.name.uppercase() + if (job != null) "  ·  TEST RUN" else "  ·  ENGINE DYNO", 15f, C.TEXT, C.TITLE),
                lp(0, WRAP, 1f).also { it.leftMargin = act.dp(12) })
            status.setPadding(act.dp(10), act.dp(4), act.dp(10), act.dp(4))
            addView(status, lp(WRAP, WRAP).also { it.rightMargin = act.dp(12) })
            addView(act.button(if (job != null) "DELIVER ✓" else "FINISH BUILD ✓", Btn.GOOD, 12f) { finish() }, lp(WRAP, act.dp(36)))
        }
        addView(top, flp(MATCH, WRAP, Gravity.TOP))
        // left: tach + readouts
        val left = act.vbox(Gravity.CENTER_HORIZONTAL) {
            background = act.panel(0xC8101318.toInt(), 16f)
            setPadding(act.dp(10), act.dp(8), act.dp(10), act.dp(10))
            tach.max = (kotlin.math.ceil(e.redline / 1000f) + 1) * 1000f
            tach.redFrom = e.redline
            tach.label = "RPM ×1000"
            addView(tach, lp(act.dp(170), act.dp(170)))
            val grid = act.vbox()
            listOf(listOf("TORQUE", "POWER"), listOf("BOOST", "OIL"), listOf("COOLANT", "AFR")).forEach { row ->
                grid.addView(act.hbox {
                    row.forEach { k ->
                        addView(act.vbox {
                            addView(act.text(k, 9f, C.DIM, C.TITLE).apply { letterSpacing = 0.12f })
                            val v = act.text("-", 14f, C.TEXT, C.MONO)
                            readouts[k] = v
                            addView(v)
                        }, lp(act.dp(86), WRAP))
                    }
                }, lp(WRAP, WRAP).also { it.topMargin = act.dp(5) })
            }
            addView(grid)
        }
        addView(left, flp(WRAP, WRAP, Gravity.START or Gravity.CENTER_VERTICAL).also { it.leftMargin = act.dp(10); it.topMargin = act.dp(24) })
        // right: controls
        val right = act.hbox(Gravity.BOTTOM) {
            addView(act.vbox {
                addView(HoldButton(act, "START", C.GOOD) { down ->
                    act.game.cmd("starter", "", if (down) 1f else 0f)
                    if (down) ign = true
                }, lp(act.dp(118), act.dp(60)))
                addView(act.button("STOP", Btn.DANGER, 13f) { ign = false; act.game.cmd("ignition", "", 0f) }, lp(act.dp(118), act.dp(42)).also { it.topMargin = act.dp(8) })
                addView(act.button("DYNO PULL", Btn.PRIMARY, 13f) { act.game.cmd("dyno") }, lp(act.dp(118), act.dp(42)).also { it.topMargin = act.dp(8) })
                xrayBtn = act.button("X-RAY", Btn.SECONDARY, 13f) { toggleXray() }
                addView(xrayBtn, lp(act.dp(118), act.dp(42)).also { it.topMargin = act.dp(8) })
            }, lp(WRAP, WRAP).also { it.rightMargin = act.dp(10) })
            addView(throttle, lp(act.dp(70), act.dp(230)))
        }
        addView(right, flp(WRAP, WRAP, Gravity.END or Gravity.BOTTOM).also { it.rightMargin = act.dp(12); it.bottomMargin = act.dp(12) })
        // bottom center: chart
        chart.redline = e.redline
        chart.imperial = imperial
        addView(chart, flp(act.dp(330), act.dp(150), Gravity.BOTTOM or Gravity.CENTER_HORIZONTAL).also { it.bottomMargin = act.dp(10) })
        // xray panel
        xrayPanel.apply {
            background = act.panel(0xD0101318.toInt(), 14f)
            setPadding(act.dp(12), act.dp(8), act.dp(12), act.dp(10))
            visibility = View.GONE
            addView(act.hbox {
                addView(strokeText, lp(0, WRAP, 1f))
                cylBtn = act.button("CYL 1 ▸", Btn.SECONDARY, 11f) { act.game.cmd("focusCyl", "", -1f) }
                addView(cylBtn, lp(WRAP, act.dp(32)))
            })
            addView(angleText, lp(WRAP, WRAP).also { it.topMargin = act.dp(2) })
            addView(chemText.apply { maxWidth = act.dp(300) }, lp(act.dp(300), WRAP).also { it.topMargin = act.dp(4) })
            addView(pv, lp(act.dp(300), act.dp(92)).also { it.topMargin = act.dp(6) })
            addView(slowLabel, lp(WRAP, WRAP).also { it.topMargin = act.dp(6) })
            addView(SeekBar(act).apply {
                max = 100
                progress = 20
                setOnSeekBarChangeListener(object : SeekBar.OnSeekBarChangeListener {
                    override fun onProgressChanged(s: SeekBar?, v: Int, user: Boolean) { setSlow(v) }
                    override fun onStartTrackingTouch(s: SeekBar?) {}
                    override fun onStopTrackingTouch(s: SeekBar?) {}
                })
            }, lp(act.dp(300), WRAP))
        }
        addView(xrayPanel, flp(WRAP, WRAP, Gravity.TOP or Gravity.CENTER_HORIZONTAL).also { it.topMargin = act.dp(50) })
    }

    private fun setSlow(v: Int) {
        val s = 0.004f * Math.pow(250.0, v / 100.0).toFloat()
        act.game.cmd("slowmo", "", s.coerceAtMost(1f))
        slowLabel.text = "SLOW-MOTION  ${"%.1f".format(s.coerceAtMost(1f) * 100)}% of real speed"
    }

    override fun onShow() {
        setSlow(20)
        act.toast("Hold START to crank. Drag the throttle to rev it.", C.TEAL)
    }

    private fun toggleXray() {
        xray = !xray
        act.game.cmd("xray", "", if (xray) 1f else 0f)
        xrayPanel.visibility = if (xray) View.VISIBLE else View.GONE
        chart.visibility = if (xray) View.GONE else View.VISIBLE
        xrayBtn.setTextColor(if (xray) 0xFF1A0E02.toInt() else C.TEXT)
        xrayBtn.background = roundRect(if (xray) C.TEAL else 0xFF262E3A.toInt(), act.dpf(10))
    }

    private fun leave() {
        Native.setThrottle(0f)
        act.game.cmd("workshop")
        act.show(WorkshopScreen(act, e, job))
    }

    private fun finish() {
        confirmDialog(act, if (job != null) "Deliver to ${job.customer}?" else "Finish this build?",
            if (job != null) "If the fault is still there, they'll bring it back and pay only for diagnosis." else "The engine goes to your shelf, valued by build quality and dyno numbers.", "CONFIRM") {
            Native.setThrottle(0f)
            act.game.cmd("finish")
        }
    }

    override fun onBack(): Boolean { leave(); return true }

    override fun onEvent(t: String, o: JSONObject) {
        when (t) {
            "dyno" -> act.toast("Dyno: ${(o.optDouble("peakKw") * 1.341).toInt()} hp @ ${o.optInt("peakKwRpm")} · ${o.optInt("peakNm")} Nm @ ${o.optInt("peakNmRpm")}", C.GOOD)
            "failure" -> {
                lateinit var close: () -> Unit
                val box = act.vbox {
                    background = act.panel(C.PANEL2, 16f)
                    setPadding(act.dp(20), act.dp(16), act.dp(20), act.dp(16))
                    addView(act.text("ENGINE FAILURE", 20f, C.BAD, C.TITLE))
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
        tach.value = rpm
        tach.digital = rpm.toInt().toString()
        tach.digitalColor = if (tel[Native.T_LIMITER] > 0.5f) C.BAD else C.TEXT
        tach.invalidate()
        val nm = tel[Native.T_TORQUE]; val kw = tel[Native.T_KW]
        readouts["TORQUE"]?.text = if (imperial) "%.0f lb-ft".format(nm * 0.7376f) else "%.0f Nm".format(nm)
        readouts["POWER"]?.text = if (imperial) "%.0f hp".format(kw * 1.341f) else "%.0f kW".format(kw)
        readouts["BOOST"]?.text = if (e.turbo) (if (imperial) "%.1f psi".format(tel[Native.T_BOOST] * 14.5f) else "%.2f bar".format(tel[Native.T_BOOST]))
            else "%.2f bar".format(tel[Native.T_MAP])
        readouts["OIL"]?.text = "%.0f psi".format(tel[Native.T_OIL])
        val cool = tel[Native.T_COOLANT]
        readouts["COOLANT"]?.text = if (imperial) "%.0f °F".format(cool * 1.8f + 32) else "%.0f °C".format(cool)
        readouts["COOLANT"]?.setTextColor(if (cool > 108) C.BAD else C.TEXT)
        readouts["OIL"]?.setTextColor(if (tel[Native.T_RUNNING] > 0.5f && tel[Native.T_OIL] < 12) C.BAD else C.TEXT)
        readouts["AFR"]?.text = if (tel[Native.T_RUNNING] > 0.5f) "%.1f:1".format(tel[Native.T_AFR]) else "-"
        val running = tel[Native.T_RUNNING] > 0.5f
        val crank = tel[Native.T_CRANKING] > 0.5f
        val dyno = tel[Native.T_DYNO] > 0.5f
        status.text = when {
            dyno -> "DYNO ${(tel[Native.T_DYNO_PROG] * 100).toInt()}%"
            tel[Native.T_LIMITER] > 0.5f -> "REV LIMITER"
            running -> "RUNNING"
            crank -> "CRANKING"
            else -> "OFF"
        }
        val sc = when { dyno -> C.ACCENT; running -> C.GOOD; crank -> C.WARN; else -> C.DIM }
        status.setTextColor(sc)
        status.background = roundRect((sc and 0x00FFFFFF) or 0x22000000, act.dpf(8), (sc and 0x00FFFFFF) or 0x77000000, act.dp(1))
        if (dyno) throttle.setExternal(1f)
        val n = Native.curve(curveBuf)
        if (n != lastCurveN) { lastCurveN = n; chart.set(curveBuf, n) }
        if (xray) {
            val st = tel[Native.T_FOCUS_STROKE].toInt().coerceIn(0, 3)
            strokeText.text = strokeNames[st]
            strokeText.setTextColor(strokeCols[st])
            val num = tel[Native.T_FOCUS_NUM].toInt()
            cylBtn.text = "CYL $num ▸"
            angleText.text = "Crank %3.0f° of 720°   Cylinder %.1f bar".format(tel[Native.T_FOCUS_DEG], tel[Native.T_FOCUS_P])
            chemText.text = chemistry(st)
            pv.curV = tel[Native.T_FOCUS_V]
            pv.curP = tel[Native.T_FOCUS_P]
            pv.refresh()
        }
    }

    private fun chemistry(stroke: Int): String {
        val diesel = e.diesel
        return when (stroke) {
            0 -> if (diesel) "Intake valve open: piston falls, pulling in pure air (21% O₂, 78% N₂)${if (e.turbo) " rammed in by the turbo" else ""}. No fuel yet."
                 else "Intake valve open: piston falls, drawing in air + atomised fuel at ~14.7 : 1 by mass."
            1 -> if (diesel) "Both valves shut: air squeezed ${"%.1f".format(e.cr)} : 1. It heats past 500 °C, hot enough to ignite diesel on contact."
                 else "Both valves shut: mixture squeezed ${"%.1f".format(e.cr)} : 1, warming to ~400 °C. Spark fires ~20° before TDC."
            2 -> if (diesel) "Injector sprays fuel: C₁₂H₂₃ + 17.75 O₂ → 12 CO₂ + 11.5 H₂O + heat. Pressure shoves the piston down."
                 else "Flame front races across: C₈H₁₈ + 12.5 O₂ → 8 CO₂ + 9 H₂O + heat. ~60 bar drives the piston down."
            else -> "Exhaust valve open: piston rises, pushing out CO₂, H₂O vapour and N₂ at up to 850 °C."
        }
    }
}
