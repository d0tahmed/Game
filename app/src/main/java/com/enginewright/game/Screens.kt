package com.enginewright.game

import android.graphics.drawable.GradientDrawable
import android.view.Gravity
import android.view.View
import android.widget.FrameLayout
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.SeekBar
import android.widget.TextView
import org.json.JSONObject

// ====================================================================== title
class TitleScreen(act: MainActivity) : Screen(act) {
    override val root: View = FrameLayout(act).apply {
        val side = act.vbox(Gravity.CENTER_VERTICAL) {
            background = GradientDrawable(GradientDrawable.Orientation.LEFT_RIGHT, intArrayOf(0xF0080A0D.toInt(), 0xB0080A0D.toInt(), 0x00080A0D))
            setPadding(act.dp(40), act.dp(24), act.dp(90), act.dp(24))
            addView(act.text("ENGINEWRIGHT", 46f, C.ACCENT, C.TITLE).apply { letterSpacing = 0.1f })
            addView(act.text("BUILD  ·  TORQUE  ·  FIRE IT UP", 13f, C.TEAL, C.TITLE).apply { letterSpacing = 0.3f }, lp(WRAP, WRAP).also { it.topMargin = act.dp(4) })
            addView(act.text("Assemble real engines from a bare block: every bearing, ring, gasket and bolt.\nTorque to spec, time the cams, then hear it breathe on the dyno.",
                14f, C.TEXT, C.BODY), lp(WRAP, WRAP).also { it.topMargin = act.dp(18); it.bottomMargin = act.dp(22) })
            addView(act.button("ENTER GARAGE", Btn.PRIMARY, 17f) { act.show(GarageScreen(act)) }, lp(act.dp(280), act.dp(54)))
            act.profile.session?.let { s ->
                val e = act.engine(s.engineId)
                addView(act.button("CONTINUE: ${e.name.uppercase()} (${s.mode.uppercase()})", Btn.SECONDARY, 13f) { act.resumeSession() },
                    lp(act.dp(280), act.dp(46)).also { it.topMargin = act.dp(10) })
            }
            addView(act.button("SETTINGS", Btn.GHOST, 13f) { settingsDialog(act) }, lp(act.dp(280), act.dp(44)).also { it.topMargin = act.dp(10) })
        }
        addView(side, flp(WRAP, MATCH, Gravity.START))
        addView(act.text("9 engines · procedural engine audio · real thermodynamics", 11f, C.DIM).apply { setPadding(act.dp(12), 0, act.dp(16), act.dp(12)) },
            flp(WRAP, WRAP, Gravity.BOTTOM or Gravity.END))
    }

    override fun onShow() { act.game.cmd("showcase", "v8_62") }
}

// ====================================================================== garage
class GarageScreen(act: MainActivity) : Screen(act) {
    private var tab = 0
    private val content = act.vbox()
    private val moneyText = act.text("", 16f, C.GOOD, C.MONO)
    private val repText = act.text("", 16f, C.WARN, C.TITLE)
    private val tabs = mutableListOf<TextView>()

    override val root: View = FrameLayout(act).apply {
        setBackgroundColor(0xD80A0D11.toInt())
        val col = act.vbox {
            setPadding(act.dp(18), act.dp(10), act.dp(18), 0)
            addView(act.hbox {
                addView(act.button("◀", Btn.GHOST, 16f) { act.show(TitleScreen(act)) }, lp(act.dp(48), act.dp(40)))
                addView(act.text("GARAGE", 24f, C.TEXT, C.TITLE).apply { letterSpacing = 0.12f; setPadding(act.dp(14), 0, 0, 0) }, lp(0, WRAP, 1f))
                addView(moneyText, lp(WRAP, WRAP).also { it.rightMargin = act.dp(18) })
                addView(repText, lp(WRAP, WRAP).also { it.rightMargin = act.dp(14) })
                addView(act.button("⚙", Btn.GHOST, 16f) { settingsDialog(act) }, lp(act.dp(48), act.dp(40)))
            })
            addView(act.hbox {
                listOf("ENGINE KITS", "REPAIR JOBS", "MY ENGINES", "TOOL SHOP").forEachIndexed { i, s ->
                    val t = act.text(s, 13f, C.DIM, C.TITLE).apply {
                        letterSpacing = 0.1f
                        gravity = Gravity.CENTER
                        setPadding(act.dp(16), act.dp(8), act.dp(16), act.dp(8))
                        setOnClickListener { act.click(); tab = i; refresh() }
                    }
                    tabs.add(t)
                    addView(t, lp(WRAP, WRAP).also { it.rightMargin = act.dp(8) })
                }
            }, lp(MATCH, WRAP).also { it.topMargin = act.dp(8); it.bottomMargin = act.dp(8) })
            addView(ScrollView(act).apply { isVerticalScrollBarEnabled = false; addView(content) }, lp(MATCH, 0, 1f))
        }
        addView(col, FrameLayout.LayoutParams(MATCH, MATCH))
    }

    override fun onShow() { refresh() }
    override fun onBack(): Boolean { act.show(TitleScreen(act)); return true }

    private fun refresh() {
        val p = act.profile
        moneyText.text = fmtMoney(p.money)
        repText.text = "★ ${p.rep}"
        tabs.forEachIndexed { i, t ->
            t.setTextColor(if (i == tab) 0xFF1A0E02.toInt() else C.DIM)
            t.background = if (i == tab) roundRect(C.ACCENT, act.dpf(9)) else roundRect(0x1AFFFFFF, act.dpf(9))
        }
        content.removeAllViews()
        when (tab) {
            0 -> kits()
            1 -> jobs()
            2 -> myEngines()
            3 -> toolShop()
        }
    }

    private fun grid(items: List<View>) {
        var row: LinearLayout? = null
        items.forEachIndexed { i, v ->
            if (i % 2 == 0) {
                row = act.hbox(Gravity.TOP)
                content.addView(row, lp(MATCH, WRAP).also { it.bottomMargin = act.dp(10) })
            }
            row!!.addView(v, lp(0, WRAP, 1f).also { if (i % 2 == 0) it.rightMargin = act.dp(10) })
        }
        if (items.size % 2 == 1) row?.addView(View(act), lp(0, 1, 1f))
        content.addView(act.spacer(h = act.dp(24)))
    }

    private fun card(block: LinearLayout.() -> Unit) = act.vbox {
        background = act.panel(C.CARD, 14f)
        setPadding(act.dp(14), act.dp(12), act.dp(14), act.dp(12))
        block()
    }

    private fun kits() {
        val p = act.profile
        if (p.session != null) {
            content.addView(act.text("You have a build in progress. Finish or scrap it before starting another.", 13f, C.WARN), lp(MATCH, WRAP).also { it.bottomMargin = act.dp(10) })
        }
        grid(act.catalog.map { e ->
            val locked = e.rep > p.rep
            card {
                addView(act.hbox {
                    addView(act.text(e.name.uppercase(), 17f, if (locked) C.DIM else C.TEXT, C.TITLE), lp(0, WRAP, 1f))
                    addView(act.chip("★".repeat(e.diff), C.WARN))
                })
                addView(act.text(e.tag, 12f, C.TEAL, C.BODY_B), lp(WRAP, WRAP).also { it.topMargin = act.dp(2) })
                val hp = e.hp.toInt()
                val spec = "${e.cc.toInt()} cc  ·  ${"%.0f".format(e.bore)}×${"%.1f".format(e.stroke)} mm  ·  ${"%.1f".format(e.cr)}:1\n$hp hp @ ${e.kwRpm.toInt()}  ·  ${e.nm.toInt()} Nm @ ${e.nmRpm.toInt()}  ·  redline ${e.redline.toInt()}"
                addView(act.text(spec, 11f, C.DIM, C.MONO), lp(WRAP, WRAP).also { it.topMargin = act.dp(6) })
                addView(act.text(e.desc, 12f, C.TEXT, lines = 2), lp(MATCH, WRAP).also { it.topMargin = act.dp(6) })
                val parts = try { JSONObject(Native.planSummary(e.id)).optInt("parts") } catch (_: Exception) { 0 }
                addView(act.hbox {
                    addView(act.text("$parts parts  ·  sells ~${fmtMoney(e.sell)}", 11f, C.DIM), lp(0, WRAP, 1f))
                    val label = when {
                        locked -> "UNLOCK ★${e.rep}"
                        e.price == 0 -> "BUILD FREE"
                        else -> "BUY ${fmtMoney(e.price)}"
                    }
                    val b = act.button(label, if (locked) Btn.SECONDARY else Btn.PRIMARY, 12f) {
                        when {
                            locked -> act.toast("Earn reputation from builds and repairs to unlock this kit.", C.WARN)
                            p.session != null -> act.toast("Finish your current job first (Continue on the title screen).", C.WARN)
                            p.money < e.price -> act.toast("Not enough money. Take some repair jobs!", C.BAD)
                            else -> { act.cash(); act.startBuild(e) }
                        }
                    }
                    addView(b, lp(WRAP, act.dp(38)))
                }, lp(MATCH, WRAP).also { it.topMargin = act.dp(10) })
            }
        })
    }

    private fun jobs() {
        val p = act.profile
        content.addView(act.hbox {
            addView(act.text("Customers bring broken engines. Diagnose, tear down only what you must, fix it, test it, deliver it. Parts you replace come out of your pocket.",
                12f, C.DIM), lp(0, WRAP, 1f))
            addView(act.button("NEW JOBS  $50", Btn.SECONDARY, 11f) {
                if (p.money < 50) act.toast("Not enough money", C.BAD)
                else { p.money -= 50; p.jobs.removeAll { it.id != p.session?.jobId }; Jobs.refill(p, act.catalog); p.save(); refresh() }
            }, lp(WRAP, act.dp(36)).also { it.leftMargin = act.dp(10) })
        }, lp(MATCH, WRAP).also { it.bottomMargin = act.dp(10) })
        grid(p.jobs.map { j ->
            val e = act.engine(j.engineId)
            val active = p.session?.jobId == j.id
            card {
                addView(act.hbox {
                    addView(act.text(j.customer, 16f, C.TEXT, C.TITLE), lp(0, WRAP, 1f))
                    addView(act.chip("★".repeat(j.difficulty), C.WARN))
                })
                addView(act.text("${j.vehicle} · ${e.name}", 12f, C.TEAL, C.BODY_B), lp(WRAP, WRAP).also { it.topMargin = act.dp(2) })
                addView(act.text("“${j.complaint}”", 13f, C.TEXT), lp(MATCH, WRAP).also { it.topMargin = act.dp(8) })
                addView(act.hbox {
                    addView(act.text("Pays ${fmtMoney(j.payout)}", 15f, C.GOOD, C.MONO), lp(0, WRAP, 1f))
                    val b = act.button(if (active) "CONTINUE" else "ACCEPT", if (active) Btn.GOOD else Btn.PRIMARY, 12f) {
                        when {
                            active -> act.resumeSession()
                            p.session != null -> act.toast("Finish your current job first.", C.WARN)
                            else -> act.startRepair(j)
                        }
                    }
                    addView(b, lp(WRAP, act.dp(38)))
                }, lp(MATCH, WRAP).also { it.topMargin = act.dp(10) })
            }
        })
    }

    private fun myEngines() {
        val p = act.profile
        if (p.engines.isEmpty()) {
            content.addView(act.text("No engines yet. Buy a kit, build it, dyno it, and it lands here ready to sell.", 13f, C.DIM))
            return
        }
        grid(p.engines.map { b ->
            card {
                addView(act.hbox {
                    addView(act.text(b.name.uppercase(), 16f, C.TEXT, C.TITLE), lp(0, WRAP, 1f))
                    addView(act.text(gradeLetter(b.quality), 22f, gradeColor(b.quality), C.TITLE))
                })
                addView(act.text("Build quality ${(b.quality * 100).toInt()}%  ·  ${(b.kw * 1.341f).toInt()} hp  ·  ${b.nm.toInt()} Nm", 12f, C.DIM, C.MONO),
                    lp(WRAP, WRAP).also { it.topMargin = act.dp(6) })
                addView(act.hbox {
                    addView(act.text("Worth ${fmtMoney(b.value)}", 15f, C.GOOD, C.MONO), lp(0, WRAP, 1f))
                    addView(act.button("SELL", Btn.GOOD, 12f) {
                        p.money += b.value
                        p.engines.remove(b)
                        p.save()
                        act.cash()
                        act.toast("Sold for ${fmtMoney(b.value)}", C.GOOD)
                        refresh()
                    }, lp(WRAP, act.dp(38)))
                }, lp(MATCH, WRAP).also { it.topMargin = act.dp(10) })
            }
        })
    }

    private fun toolShop() {
        val p = act.profile
        grid(Tools.all.map { t ->
            val owned = p.hasTool(t.bit)
            card {
                addView(act.text(t.name.uppercase(), 16f, C.TEXT, C.TITLE))
                addView(act.text(t.desc, 12f, C.DIM), lp(MATCH, WRAP).also { it.topMargin = act.dp(6) })
                addView(act.hbox {
                    addView(act.text(if (owned) "OWNED" else fmtMoney(t.price), 15f, if (owned) C.GOOD else C.TEXT, C.MONO), lp(0, WRAP, 1f))
                    if (!owned) addView(act.button("BUY", Btn.PRIMARY, 12f) {
                        if (p.money < t.price) act.toast("Not enough money", C.BAD)
                        else {
                            p.money -= t.price
                            p.tools = p.tools or t.bit
                            p.save()
                            act.applySettings()
                            act.cash()
                            refresh()
                        }
                    }, lp(WRAP, act.dp(38)))
                }, lp(MATCH, WRAP).also { it.topMargin = act.dp(10) })
            }
        })
    }
}

// ====================================================================== settings
fun settingsDialog(act: MainActivity) {
    val p = act.profile
    lateinit var close: () -> Unit
    val box = act.vbox {
        background = act.panel(C.PANEL2, 16f)
        setPadding(act.dp(20), act.dp(16), act.dp(20), act.dp(16))
        addView(act.text("SETTINGS", 20f, C.TEXT, C.TITLE))
        addView(act.text("Graphics", 12f, C.DIM), lp(WRAP, WRAP).also { it.topMargin = act.dp(14) })
        val q = act.hbox()
        val names = listOf("PERFORMANCE", "BALANCED", "QUALITY")
        val qb = names.mapIndexed { i, n ->
            act.button(n, if (p.quality == i) Btn.PRIMARY else Btn.SECONDARY, 11f) {
                p.quality = i; p.save(); act.applySettings(); close(); settingsDialog(act)
            }
        }
        qb.forEach { q.addView(it, lp(WRAP, act.dp(38)).also { l -> l.rightMargin = act.dp(8) }) }
        addView(q, lp(WRAP, WRAP).also { it.topMargin = act.dp(6) })
        addView(act.text("Volume", 12f, C.DIM), lp(WRAP, WRAP).also { it.topMargin = act.dp(14) })
        addView(SeekBar(act).apply {
            max = 100
            progress = (p.volume / 1.2f * 100).toInt()
            setOnSeekBarChangeListener(object : SeekBar.OnSeekBarChangeListener {
                override fun onProgressChanged(s: SeekBar?, v: Int, user: Boolean) { p.volume = v / 100f * 1.2f; act.game.cmd("volume", "", p.volume) }
                override fun onStartTrackingTouch(s: SeekBar?) {}
                override fun onStopTrackingTouch(s: SeekBar?) { p.save() }
            })
        }, lp(act.dp(320), WRAP))
        addView(act.hbox {
            addView(act.button(if (p.imperial) "UNITS: IMPERIAL" else "UNITS: METRIC", Btn.SECONDARY, 11f) {
                p.imperial = !p.imperial; p.save(); close(); settingsDialog(act)
            }, lp(WRAP, act.dp(38)).also { it.rightMargin = act.dp(8) })
            addView(act.button(if (p.autoFlip) "AUTO-FLIP STAND: ON" else "AUTO-FLIP STAND: OFF", Btn.SECONDARY, 11f) {
                p.autoFlip = !p.autoFlip; p.save(); act.applySettings(); close(); settingsDialog(act)
            }, lp(WRAP, act.dp(38)))
        }, lp(WRAP, WRAP).also { it.topMargin = act.dp(14) })
        addView(act.hbox {
            addView(act.button("HOW TO PLAY", Btn.GHOST, 11f) { close(); tutorialDialog(act) }, lp(WRAP, act.dp(38)).also { it.rightMargin = act.dp(8) })
            addView(act.button("RESET PROGRESS", Btn.DANGER, 11f) {
                close()
                confirmDialog(act, "Reset everything?", "Money, reputation, tools, engines and jobs will be wiped.") {
                    p.reset(); Jobs.refill(p, act.catalog); p.save(); act.applySettings(); act.show(TitleScreen(act))
                }
            }, lp(WRAP, act.dp(38)))
        }, lp(WRAP, WRAP).also { it.topMargin = act.dp(16) })
        addView(act.button("CLOSE", Btn.PRIMARY, 13f) { close() }, lp(MATCH, act.dp(42)).also { it.topMargin = act.dp(16) })
    }
    close = act.dialog(box)
}

fun confirmDialog(act: MainActivity, title: String, msg: String, yes: String = "YES", onYes: () -> Unit) {
    lateinit var close: () -> Unit
    val box = act.vbox {
        background = act.panel(C.PANEL2, 16f)
        setPadding(act.dp(20), act.dp(16), act.dp(20), act.dp(16))
        addView(act.text(title, 18f, C.TEXT, C.TITLE))
        addView(act.text(msg, 13f, C.DIM).apply { maxWidth = act.dp(420) }, lp(WRAP, WRAP).also { it.topMargin = act.dp(8) })
        addView(act.hbox(Gravity.END) {
            addView(act.button("CANCEL", Btn.GHOST, 12f) { close() }, lp(WRAP, act.dp(40)).also { it.rightMargin = act.dp(10) })
            addView(act.button(yes, Btn.PRIMARY, 12f) { close(); onYes() }, lp(WRAP, act.dp(40)))
        }, lp(MATCH, WRAP).also { it.topMargin = act.dp(16) })
    }
    close = act.dialog(box)
}

fun tutorialDialog(act: MainActivity) {
    lateinit var close: () -> Unit
    val steps = listOf(
        "TRAY" to "The bottom tray lists parts that can go on right now, in a sensible order. Tap a card to fit one, ALL to fit every one.",
        "3D VIEW" to "Drag to orbit, pinch to zoom, two fingers to pan, double-tap to reset. Glowing outlines show where a part goes: tap them too.",
        "TORQUE" to "Critical bolts need a torque wrench. HOLD to pull, watch the needle accelerate and RELEASE inside the green band. Over-torque snaps bolts.",
        "SEQUENCE" to "Head and main bolts follow a numbered sequence, head bolts in two stages. Out-of-order tightening warps parts.",
        "RINGS & TIMING" to "Rotate each piston-ring gap to its mark. Line up the timing marks before locking the chain: 3 teeth off and the valves hit the pistons.",
        "FIRE IT UP" to "When every part is fitted, start it, rev it, run a dyno pull and flip on X-RAY to watch intake, compression, combustion and exhaust.",
    )
    val box = act.vbox {
        background = act.panel(C.PANEL2, 16f)
        setPadding(act.dp(22), act.dp(16), act.dp(22), act.dp(16))
        addView(act.text("HOW TO BUILD AN ENGINE", 20f, C.ACCENT, C.TITLE))
        steps.forEach { (h, b) ->
            addView(act.hbox(Gravity.TOP) {
                addView(act.text(h, 12f, C.TEAL, C.TITLE).apply { minWidth = act.dp(120) })
                addView(act.text(b, 13f, C.TEXT).apply { maxWidth = act.dp(460) })
            }, lp(WRAP, WRAP).also { it.topMargin = act.dp(9) })
        }
        addView(act.button("LET'S BUILD", Btn.PRIMARY, 13f) { act.profile.tutorialSeen = true; act.profile.save(); close() },
            lp(MATCH, act.dp(42)).also { it.topMargin = act.dp(14) })
    }
    close = act.dialog(box)
}

// ====================================================================== results
class ResultScreen(act: MainActivity, private val title: String, private val lines: List<Pair<String, String>>, private val grade: Float,
                   private val good: Boolean) : Screen(act) {
    override val root: View = FrameLayout(act).apply {
        setBackgroundColor(0xB0080A0D.toInt())
        val box = act.vbox(Gravity.CENTER_HORIZONTAL) {
            background = act.panel(C.PANEL2, 18f)
            setPadding(act.dp(28), act.dp(20), act.dp(28), act.dp(20))
            addView(act.text(title, 24f, if (good) C.ACCENT else C.BAD, C.TITLE).apply { letterSpacing = 0.08f })
            addView(act.text(gradeLetter(grade), 64f, gradeColor(grade), C.TITLE), lp(WRAP, WRAP).also { it.topMargin = act.dp(4) })
            lines.forEach { (k, v) ->
                addView(act.hbox {
                    addView(act.text(k, 14f, C.DIM), lp(act.dp(200), WRAP))
                    addView(act.text(v, 14f, C.TEXT, C.MONO), lp(act.dp(170), WRAP))
                }, lp(WRAP, WRAP).also { it.topMargin = act.dp(5) })
            }
            addView(act.button("BACK TO GARAGE", Btn.PRIMARY, 14f) { act.show(GarageScreen(act)) }, lp(act.dp(320), act.dp(46)).also { it.topMargin = act.dp(18) })
        }
        addView(box, flp(WRAP, WRAP, Gravity.CENTER))
    }

    override fun onShow() { if (good) act.cash() }
    override fun onBack(): Boolean { act.show(GarageScreen(act)); return true }
}
