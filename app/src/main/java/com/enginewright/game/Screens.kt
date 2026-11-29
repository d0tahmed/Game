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

private fun layoutBadge(e: EngineInfo): String = when {
    e.cyl == 1 -> "1"
    e.banks == 2 && e.id.startsWith("boxer") -> "H${e.cyl}"
    e.banks == 2 -> "V${e.cyl}"
    else -> "I${e.cyl}"
}

private fun badgeColor(e: EngineInfo): Int = when {
    e.diesel -> 0xFF3D7BFF.toInt()
    e.cyl >= 12 -> 0xFFE03A3A.toInt()
    e.cyl >= 8 -> 0xFFFF6A1C.toInt()
    e.cyl >= 6 -> 0xFFB46CFF.toInt()
    e.turbo -> 0xFF2EC4B6.toInt()
    else -> C.ACCENT
}

fun MainActivity.badge(label: String, color: Int, sizeDp: Float = 40f): TextView = text(label, sizeDp * 0.42f, 0xFF0D0D0D.toInt(), C.LOGO).apply {
    gravity = Gravity.CENTER
    background = gradientRect(lighten(color, 0.2f), color, dpf(10))
    layoutParams = LinearLayout.LayoutParams(dp(sizeDp), dp(sizeDp))
}

// ====================================================================== title
class TitleScreen(act: MainActivity) : Screen(act) {
    override val music = 1f
    override val engineGain = 0.3f

    override val root: View = FrameLayout(act).apply {
        val side = act.vbox(Gravity.CENTER_VERTICAL) {
            background = GradientDrawable(GradientDrawable.Orientation.LEFT_RIGHT, intArrayOf(0xF2070A0E.toInt(), 0xC0070A0E.toInt(), 0x00070A0E))
            setPadding(act.dp(36), act.dp(20), act.dp(80), act.dp(20))
            addView(act.text("A MECHANIC'S SIMULATOR", 11f, C.TEAL, C.SEMI).apply { letterSpacing = 0.42f })
            addView(act.text("ENGINEWRIGHT", 42f, C.ACCENT, C.LOGO).apply {
                letterSpacing = 0.04f
                setShadowLayer(act.dpf(18), 0f, 0f, withAlpha(C.ACCENT, 0x90))
            }, lp(WRAP, WRAP).also { it.topMargin = act.dp(4) })
            addView(act.text("Build real engines from a bare block.\nEvery bearing, ring, gasket and bolt.", 14f, 0xFFC9D0DB.toInt()),
                lp(WRAP, WRAP).also { it.topMargin = act.dp(10); it.bottomMargin = act.dp(22) })
            addView(act.button("▶  ENTER GARAGE", Btn.PRIMARY, 16f) { act.show(GarageScreen(act)) }, lp(act.dp(270), act.dp(50)))
            act.profile.session?.let { s ->
                val e = act.engine(s.engineId)
                addView(act.button("CONTINUE  ·  ${e.name.uppercase()}", Btn.SECONDARY, 13f) { act.resumeSession() },
                    lp(act.dp(270), act.dp(44)).also { it.topMargin = act.dp(10) })
            }
            addView(act.hbox {
                addView(IconButton(act, Icon.GEAR, "Settings", 40f) { settingsDialog(act) }, lp(WRAP, WRAP).also { it.rightMargin = act.dp(14) })
                addView(IconButton(act, Icon.HELP, "How to", 40f) { tutorialDialog(act) }, lp(WRAP, WRAP).also { it.rightMargin = act.dp(14) })
                val m = IconButton(act, Icon.MUSIC, "Music", 40f) {}
                m.active = act.profile.music
                m.setOnClickListener { act.click(); act.profile.music = !act.profile.music; act.profile.save(); m.active = act.profile.music; act.applyAudioMix(this@TitleScreen) }
                addView(m)
            }, lp(WRAP, WRAP).also { it.topMargin = act.dp(18) })
        }
        addView(side, flp(WRAP, MATCH, Gravity.START))
        addView(act.text("9 engines  ·  procedural engine audio  ·  real thermodynamics", 10.5f, C.FAINT).apply { setPadding(act.dp(12), 0, act.dp(18), act.dp(12)) },
            flp(WRAP, WRAP, Gravity.BOTTOM or Gravity.END))
    }

    override fun onShow() {
        act.game.cmd("showcase", "v8_62")
        act.setSafe(0.42f, 0.04f, 0.02f, 0.06f)
    }
}

// ====================================================================== garage
class GarageScreen(act: MainActivity, private var tab: Int = 0) : Screen(act) {
    override val music = 0.75f
    override val engineGain = 0.35f
    private val list = act.vbox()
    private val detail = act.vbox()
    private val wallet = act.text("", 15f, C.GOOD, C.MONO)
    private val rep = act.text("", 15f, C.WARN, C.SEMI)
    private val tabViews = mutableListOf<LinearLayout>()
    private var selected: Any? = null
    private var previewId = ""

    override val root: View = FrameLayout(act).apply {
        background = GradientDrawable(GradientDrawable.Orientation.LEFT_RIGHT, intArrayOf(0xE6070A0E.toInt(), 0x99070A0E.toInt(), 0x22070A0E))
        val left = act.vbox {
            background = act.glass(18f, 0xD0101419.toInt())
            setPadding(act.dp(12), act.dp(10), act.dp(12), act.dp(6))
            addView(act.hbox {
                addView(IconButton(act, Icon.BACK, "", 34f) { act.show(TitleScreen(act)) })
                addView(act.text("GARAGE", 22f, C.TEXT, C.LOGO).apply { letterSpacing = 0.06f; setPadding(act.dp(10), 0, 0, 0) }, lp(0, WRAP, 1f))
                addView(wallet, lp(WRAP, WRAP).also { it.rightMargin = act.dp(12) })
                addView(rep)
            })
            addView(act.hbox {
                listOf(Icon.ENGINE to "KITS", Icon.JOB to "JOBS", Icon.PARTS to "SHELF", Icon.TOOLBOX to "TOOLS").forEachIndexed { i, (ic, s) ->
                    val tv = act.hbox(Gravity.CENTER) {
                        setPadding(act.dp(8), act.dp(6), act.dp(10), act.dp(6))
                        addView(IconView(act, ic).apply { scaleFactor = 0.8f }, lp(act.dp(18), act.dp(18)))
                        addView(act.text(s, 12f, C.DIM, C.SEMI).apply { letterSpacing = 0.12f; setPadding(act.dp(5), 0, 0, 0) })
                        setOnClickListener { act.click(); tab = i; selected = null; refresh() }
                    }
                    tabViews.add(tv)
                    addView(tv, lp(0, WRAP, 1f).also { it.rightMargin = act.dp(4) })
                }
            }, lp(MATCH, WRAP).also { it.topMargin = act.dp(8); it.bottomMargin = act.dp(6) })
            addView(ScrollView(act).apply { isVerticalScrollBarEnabled = false; addView(list) }, lp(MATCH, 0, 1f))
        }
        val dm = act.resources.displayMetrics
        val sw = maxOf(dm.widthPixels, dm.heightPixels)
        addView(left, FrameLayout.LayoutParams((sw * 0.47f).toInt(), MATCH).also { it.leftMargin = act.dp(10); it.topMargin = act.dp(10); it.bottomMargin = act.dp(10) })
        addView(detail.apply {
            background = act.glass(18f, 0xD8101419.toInt())
            setPadding(act.dp(16), act.dp(12), act.dp(16), act.dp(12))
        }, flp((sw * 0.44f).toInt(), WRAP, Gravity.END or Gravity.BOTTOM).also { it.rightMargin = act.dp(12); it.bottomMargin = act.dp(12) })
    }

    override fun onShow() {
        act.setSafe(0.48f, 0.02f, 0.02f, 0.42f)
        refresh()
    }

    override fun onBack(): Boolean { act.show(TitleScreen(act)); return true }

    private fun refresh() {
        val p = act.profile
        p.applyAdmin()
        wallet.text = if (p.admin) "∞" else fmtMoney(p.money)
        rep.text = if (p.admin) "★ ADMIN" else "★ ${p.rep}"
        tabViews.forEachIndexed { i, t ->
            val on = i == tab
            t.background = if (on) gradientRect(lighten(C.ACCENT, 0.1f), C.ACCENT, act.dpf(10)) else roundRect(0x12FFFFFF, act.dpf(10))
            (t.getChildAt(0) as IconView).apply { color = if (on) C.INK else C.DIM; invalidate() }
            (t.getChildAt(1) as TextView).setTextColor(if (on) C.INK else C.DIM)
        }
        list.removeAllViews()
        when (tab) {
            0 -> kits()
            1 -> jobs()
            2 -> shelf()
            3 -> tools()
        }
    }

    private fun row(title: String, sub: String, badge: View, right: String, rightColor: Int, sel: Boolean, dim: Boolean = false, onClick: () -> Unit): View =
        act.hbox {
            background = if (sel) gradientRect(0xFF2A2218.toInt(), 0xFF201A13.toInt(), act.dpf(12), C.ACCENT, act.dp(1))
            else roundRect(0x14FFFFFF, act.dpf(12), 0x14FFFFFF, act.dp(1))
            setPadding(act.dp(8), act.dp(7), act.dp(12), act.dp(7))
            alpha = if (dim) 0.55f else 1f
            addView(badge)
            addView(act.vbox {
                addView(act.text(title, 15f, C.TEXT, C.SEMI, 1))
                addView(act.text(sub, 11.5f, C.DIM, C.BODY, 1), lp(MATCH, WRAP).also { it.topMargin = act.dp(2) })
            }, lp(0, WRAP, 1f).also { it.leftMargin = act.dp(10) })
            addView(act.text(right, 13f, rightColor, C.MONO))
            setOnClickListener { act.click(); onClick() }
        }.also { it.layoutParams = lp(MATCH, WRAP).also { l -> l.bottomMargin = act.dp(6) } }

    private fun preview(id: String) {
        if (id != previewId) { previewId = id; act.game.cmd("showcase", id) }
    }

    private fun statBar(label: String, v: Float, color: Int): View = act.hbox {
        addView(act.text(label, 10f, C.DIM, C.SEMI).apply { letterSpacing = 0.1f }, lp(act.dp(64), WRAP))
        addView(BarView(act).apply { value = v; this.color = color }, lp(0, act.dp(6), 1f))
    }.also { it.layoutParams = lp(MATCH, WRAP).also { l -> l.topMargin = act.dp(5) } }

    private fun detailHeader(title: String, sub: String, badge: View?) {
        detail.removeAllViews()
        detail.addView(act.hbox {
            badge?.let { addView(it) }
            addView(act.vbox {
                addView(act.text(title, 20f, C.TEXT, C.TITLE, 1))
                addView(act.text(sub, 12f, C.TEAL, C.BODY_B, 1))
            }, lp(0, WRAP, 1f).also { it.leftMargin = act.dp(if (badge != null) 10 else 0) })
        })
    }

    private fun kits() {
        val p = act.profile
        val maxKw = act.catalog.maxOf { it.kw }
        val maxNm = act.catalog.maxOf { it.nm }
        if (selected == null) selected = act.catalog.firstOrNull { it.rep <= p.rep && it.id == p.session?.engineId } ?: act.catalog.first()
        act.catalog.forEach { e ->
            val locked = e.rep > p.rep
            list.addView(row(e.name, e.tag, act.badge(layoutBadge(e), badgeColor(e)),
                if (locked) "★${e.rep}" else if (e.price == 0) "FREE" else fmtMoney(e.price),
                if (locked) C.FAINT else if (p.money >= e.price) C.GOOD else C.BAD, selected === e, locked) { selected = e; refresh() })
        }
        val e = selected as? EngineInfo ?: return
        preview(e.id)
        val locked = e.rep > p.rep
        detailHeader(e.name.uppercase(), e.tag, act.badge(layoutBadge(e), badgeColor(e), 44f))
        detail.addView(act.text(e.desc, 12.5f, 0xFFC9D0DB.toInt(), lines = 3), lp(MATCH, WRAP).also { it.topMargin = act.dp(8) })
        detail.addView(statBar("POWER", e.kw / maxKw, C.TEAL))
        detail.addView(statBar("TORQUE", e.nm / maxNm, C.ACCENT))
        detail.addView(statBar("DIFFICULTY", e.diff / 5f, C.WARN))
        val parts = try { JSONObject(Native.planSummary(e.id)).optInt("parts") } catch (_: Exception) { 0 }
        detail.addView(act.text("${e.cc.toInt()} cc · ${"%.0f".format(e.hp)} hp @ ${e.kwRpm.toInt()} · ${e.nm.toInt()} Nm · $parts parts", 11f, C.DIM, C.MONO),
            lp(MATCH, WRAP).also { it.topMargin = act.dp(8) })
        detail.addView(act.hbox {
            addView(act.text("Sells for ~${fmtMoney(e.sell)}", 12f, C.DIM), lp(0, WRAP, 1f))
            val label = when {
                locked -> "UNLOCKS AT ★${e.rep}"
                e.price == 0 -> "BUILD  FREE"
                else -> "BUY & BUILD  ${fmtMoney(e.price)}"
            }
            addView(act.button(label, if (locked) Btn.SECONDARY else Btn.PRIMARY, 13f) {
                when {
                    locked -> act.toast("Earn reputation from builds and repairs to unlock this kit.", C.WARN)
                    p.session != null -> act.toast("Finish your current job first (Continue on the title screen).", C.WARN)
                    p.money < e.price -> act.toast("Not enough money. Take some repair jobs!", C.BAD)
                    else -> { act.cash(); act.startBuild(e) }
                }
            }, lp(WRAP, act.dp(42)))
        }, lp(MATCH, WRAP).also { it.topMargin = act.dp(10) })
    }

    private fun jobs() {
        val p = act.profile
        if (selected == null) selected = p.jobs.firstOrNull()
        p.jobs.forEach { j ->
            val e = act.engine(j.engineId)
            list.addView(row(j.customer, "${j.vehicle} · ${e.name}", act.badge(layoutBadge(e), badgeColor(e)), fmtMoney(j.payout), C.GOOD, selected === j) {
                selected = j; refresh()
            })
        }
        list.addView(act.button("NEW CUSTOMERS  ·  $50", Btn.GHOST, 12f) {
            if (p.money < 50) act.toast("Not enough money", C.BAD)
            else { p.money -= 50; p.jobs.removeAll { it.id != p.session?.jobId }; Jobs.refill(p, act.catalog); p.save(); selected = null; refresh() }
        }, lp(MATCH, act.dp(38)).also { it.topMargin = act.dp(4); it.bottomMargin = act.dp(8) })
        val j = selected as? Job ?: run { detail.removeAllViews(); return }
        val e = act.engine(j.engineId)
        preview(e.id)
        val active = p.session?.jobId == j.id
        detailHeader(j.customer, "${j.vehicle} · ${e.name}", act.badge(layoutBadge(e), badgeColor(e), 44f))
        detail.addView(act.text("“${j.complaint}”", 14f, C.TEXT, C.BODY_B), lp(MATCH, WRAP).also { it.topMargin = act.dp(10) })
        detail.addView(statBar("DIFFICULTY", j.difficulty / 5f, C.WARN))
        detail.addView(act.text("Diagnose it, tear down only what you must, fix, test and deliver. You pay for the parts you replace.", 11f, C.DIM),
            lp(MATCH, WRAP).also { it.topMargin = act.dp(8) })
        detail.addView(act.hbox {
            addView(act.text("Pays ${fmtMoney(j.payout)}", 16f, C.GOOD, C.MONO), lp(0, WRAP, 1f))
            addView(act.button(if (active) "CONTINUE JOB" else "ACCEPT JOB", if (active) Btn.GOOD else Btn.PRIMARY, 13f) {
                when {
                    active -> act.resumeSession()
                    p.session != null -> act.toast("Finish your current job first.", C.WARN)
                    else -> act.startRepair(j)
                }
            }, lp(WRAP, act.dp(42)))
        }, lp(MATCH, WRAP).also { it.topMargin = act.dp(10) })
    }

    private fun shelf() {
        val p = act.profile
        if (p.engines.isEmpty()) {
            list.addView(act.text("Your shelf is empty. Buy a kit, build it, dyno it, and it lands here ready to sell.", 13f, C.DIM).apply { setPadding(act.dp(6), act.dp(10), act.dp(6), 0) })
            detail.removeAllViews()
            detail.addView(act.text("Built engines are valued by build quality and dyno numbers.", 12f, C.DIM))
            return
        }
        if (selected == null) selected = p.engines.first()
        p.engines.forEach { b ->
            val e = act.engine(b.engineId)
            list.addView(row(b.name, "Grade ${gradeLetter(b.quality)} · ${(b.kw * 1.341f).toInt()} hp", act.badge(gradeLetter(b.quality), gradeColor(b.quality)),
                fmtMoney(b.value), C.GOOD, selected === b) { selected = b; refresh() }.also { it.tag = e.id })
        }
        val b = selected as? BuiltEngine ?: return
        preview(b.engineId)
        detailHeader(b.name.uppercase(), "Built by you", act.badge(gradeLetter(b.quality), gradeColor(b.quality), 44f))
        detail.addView(statBar("QUALITY", b.quality, gradeColor(b.quality)))
        detail.addView(act.text("${(b.kw * 1.341f).toInt()} hp · ${b.nm.toInt()} Nm on the dyno", 12f, C.DIM, C.MONO), lp(MATCH, WRAP).also { it.topMargin = act.dp(8) })
        detail.addView(act.hbox {
            addView(act.text("Worth ${fmtMoney(b.value)}", 16f, C.GOOD, C.MONO), lp(0, WRAP, 1f))
            addView(act.button("SELL", Btn.GOOD, 13f) {
                p.money += b.value
                p.engines.remove(b)
                p.save()
                act.cash()
                act.toast("Sold for ${fmtMoney(b.value)}", C.GOOD)
                selected = null
                refresh()
            }, lp(act.dp(110), act.dp(42)))
        }, lp(MATCH, WRAP).also { it.topMargin = act.dp(10) })
    }

    private fun tools() {
        val p = act.profile
        if (selected == null) selected = Tools.all.first()
        Tools.all.forEach { t ->
            val owned = p.hasTool(t.bit)
            val icon = IconView(act, when (t.bit) { 1, 2 -> Icon.WRENCH; 4, 8 -> Icon.DIAG; 16 -> Icon.VIEW; else -> Icon.LUBE }).apply {
                color = C.INK; scaleFactor = 0.62f
                background = gradientRect(lighten(C.TEAL, 0.2f), C.TEAL, act.dpf(10))
                layoutParams = LinearLayout.LayoutParams(act.dp(40), act.dp(40))
            }
            list.addView(row(t.name, t.desc, icon, if (owned) "OWNED" else fmtMoney(t.price), if (owned) C.GOOD else C.TEXT, selected === t) { selected = t; refresh() })
        }
        val t = selected as? Tool ?: return
        val owned = p.hasTool(t.bit)
        detailHeader(t.name.uppercase(), if (owned) "In your toolbox" else "Tool shop", null)
        detail.addView(act.text(t.desc, 13f, 0xFFC9D0DB.toInt()), lp(MATCH, WRAP).also { it.topMargin = act.dp(8) })
        detail.addView(act.hbox {
            addView(act.text(if (owned) "OWNED" else fmtMoney(t.price), 16f, if (owned) C.GOOD else C.TEXT, C.MONO), lp(0, WRAP, 1f))
            if (!owned) addView(act.button("BUY", Btn.PRIMARY, 13f) {
                if (p.money < t.price) act.toast("Not enough money", C.BAD)
                else {
                    p.money -= t.price
                    p.tools = p.tools or t.bit
                    p.save()
                    act.applySettings()
                    act.cash()
                    refresh()
                }
            }, lp(act.dp(110), act.dp(42)))
        }, lp(MATCH, WRAP).also { it.topMargin = act.dp(12) })
    }
}

// ====================================================================== dialogs
private fun MainActivity.dialogBox(block: LinearLayout.() -> Unit): LinearLayout = vbox {
    background = glass(20f, 0xF0141A22.toInt())
    elevation = dpf(16)
    setPadding(dp(22), dp(16), dp(22), dp(16))
    block()
}

fun settingsDialog(act: MainActivity) {
    val p = act.profile
    lateinit var close: () -> Unit
    fun toggle(label: String, on: Boolean, f: () -> Unit) = act.button("$label: ${if (on) "ON" else "OFF"}", if (on) Btn.TEAL else Btn.SECONDARY, 11.5f) { f() }
    val box = act.dialogBox {
        addView(act.text("SETTINGS", 22f, C.TEXT, C.LOGO))
        addView(act.text("GRAPHICS", 10f, C.DIM, C.SEMI).apply { letterSpacing = 0.2f }, lp(WRAP, WRAP).also { it.topMargin = act.dp(14) })
        val q = act.hbox()
        listOf("SMOOTH", "BALANCED", "SHARP").forEachIndexed { i, n ->
            q.addView(act.button(n, if (p.quality == i) Btn.PRIMARY else Btn.SECONDARY, 11.5f) {
                p.quality = i; p.save(); act.applySettings(); close(); settingsDialog(act)
            }, lp(act.dp(104), act.dp(38)).also { l -> l.rightMargin = act.dp(8) })
        }
        addView(q, lp(WRAP, WRAP).also { it.topMargin = act.dp(6) })
        addView(act.text("VOLUME", 10f, C.DIM, C.SEMI).apply { letterSpacing = 0.2f }, lp(WRAP, WRAP).also { it.topMargin = act.dp(14) })
        addView(SeekBar(act).apply {
            max = 100
            progress = (p.volume / 1.2f * 100).toInt()
            setOnSeekBarChangeListener(object : SeekBar.OnSeekBarChangeListener {
                override fun onProgressChanged(s: SeekBar?, v: Int, user: Boolean) { p.volume = v / 100f * 1.2f; act.game.cmd("volume", "", p.volume) }
                override fun onStartTrackingTouch(s: SeekBar?) {}
                override fun onStopTrackingTouch(s: SeekBar?) { p.save() }
            })
        }, lp(act.dp(330), WRAP))
        addView(act.hbox {
            addView(toggle("MUSIC", p.music) { p.music = !p.music; p.save(); act.applySettings(); close(); settingsDialog(act) }, lp(WRAP, act.dp(38)).also { it.rightMargin = act.dp(8) })
            addView(toggle("AUTO-FLIP", p.autoFlip) { p.autoFlip = !p.autoFlip; p.save(); act.applySettings(); close(); settingsDialog(act) }, lp(WRAP, act.dp(38)).also { it.rightMargin = act.dp(8) })
            addView(act.button(if (p.imperial) "UNITS: IMPERIAL" else "UNITS: METRIC", Btn.SECONDARY, 11.5f) {
                p.imperial = !p.imperial; p.save(); close(); settingsDialog(act)
            }, lp(WRAP, act.dp(38)))
        }, lp(WRAP, WRAP).also { it.topMargin = act.dp(14) })
        if (Profile.ADMIN_AVAILABLE) addView(act.hbox {
            addView(toggle("ADMIN MODE", p.admin) {
                p.setAdmin(!p.admin); p.save(); act.applySettings()
                act.toast(if (p.admin) "Admin mode: unlimited money, everything unlocked" else "Admin mode off: your real progress is back", if (p.admin) C.GOOD else C.DIM)
                close(); settingsDialog(act)
            }, lp(WRAP, act.dp(38)).also { it.rightMargin = act.dp(8) })
            addView(act.text(if (p.admin) "∞ money · all kits, jobs & tools" else "Unlimited money, all kits, jobs & tools", 11f, C.DIM))
        }, lp(WRAP, WRAP).also { it.topMargin = act.dp(10) })
        addView(act.hbox {
            addView(act.button("HOW TO PLAY", Btn.GHOST, 11.5f) { close(); tutorialDialog(act) }, lp(WRAP, act.dp(38)).also { it.rightMargin = act.dp(8) })
            addView(act.button("RESET PROGRESS", Btn.DANGER, 11.5f) {
                close()
                confirmDialog(act, "Reset everything?", "Money, reputation, tools, engines and jobs will be wiped.") {
                    p.reset(); Jobs.refill(p, act.catalog); p.save(); act.applySettings(); act.show(TitleScreen(act))
                }
            }, lp(WRAP, act.dp(38)))
        }, lp(WRAP, WRAP).also { it.topMargin = act.dp(10) })
        addView(act.button("DONE", Btn.PRIMARY, 13f) { close() }, lp(MATCH, act.dp(42)).also { it.topMargin = act.dp(16) })
    }
    close = act.dialog(box)
}

fun confirmDialog(act: MainActivity, title: String, msg: String, yes: String = "YES", onYes: () -> Unit) {
    lateinit var close: () -> Unit
    val box = act.dialogBox {
        addView(act.text(title, 19f, C.TEXT, C.TITLE))
        addView(act.text(msg, 13f, 0xFFC9D0DB.toInt()).apply { maxWidth = act.dp(400) }, lp(WRAP, WRAP).also { it.topMargin = act.dp(8) })
        addView(act.hbox(Gravity.END) {
            addView(act.button("CANCEL", Btn.GHOST, 12f) { close() }, lp(WRAP, act.dp(40)).also { it.rightMargin = act.dp(10) })
            addView(act.button(yes, Btn.PRIMARY, 12f) { close(); onYes() }, lp(WRAP, act.dp(40)))
        }, lp(MATCH, WRAP).also { it.topMargin = act.dp(16) })
    }
    close = act.dialog(box)
}

fun tutorialDialog(act: MainActivity) {
    val pages = listOf(
        Triple(Icon.PARTS, "FIT PARTS", "The tray lists parts that can go on now, in a sensible order. Tap a card, or just hit the big NEXT button to fit the next part."),
        Triple(Icon.VIEW, "LOOK AROUND", "Drag to orbit, pinch to zoom, two fingers to pan, double-tap to re-centre. Glowing outlines show exactly where a part goes."),
        Triple(Icon.BOLT, "TORQUE TO SPEC", "Critical bolts need the torque wrench. HOLD to pull, watch the needle speed up, RELEASE in the green band. Too much snaps the bolt."),
        Triple(Icon.PISTON, "RINGS & TIMING", "Turn each ring gap onto its mark. Line up the cam timing marks before locking the chain: three teeth off and valves hit pistons."),
        Triple(Icon.PLAY, "FIRE IT UP", "Hold START, rev with the throttle, run a DYNO pull, then switch on X-RAY to watch intake, compression, combustion and exhaust."),
    )
    var page = 0
    lateinit var close: () -> Unit
    val icon = IconView(act, pages[0].first).apply {
        color = C.INK; scaleFactor = 0.6f
        background = gradientRect(lighten(C.ACCENT, 0.2f), C.ACCENT, act.dpf(16))
    }
    val title = act.text("", 22f, C.TEXT, C.TITLE)
    val body = act.text("", 14f, 0xFFC9D0DB.toInt()).apply { maxWidth = act.dp(360) }
    val dots = act.hbox()
    lateinit var next: TextView
    fun render() {
        icon.icon = pages[page].first; icon.invalidate()
        title.text = pages[page].second
        body.text = pages[page].third
        dots.removeAllViews()
        pages.indices.forEach { i ->
            dots.addView(View(act).apply { background = roundRect(if (i == page) C.ACCENT else 0x40FFFFFF, act.dpf(4)) },
                lp(act.dp(if (i == page) 18 else 7), act.dp(7)).also { it.rightMargin = act.dp(5) })
        }
        next.text = if (page == pages.size - 1) "LET'S BUILD" else "NEXT  ›"
    }
    val box = act.dialogBox {
        addView(act.hbox(Gravity.TOP) {
            addView(icon, lp(act.dp(64), act.dp(64)))
            addView(act.vbox {
                addView(title)
                addView(body, lp(WRAP, WRAP).also { it.topMargin = act.dp(6) })
            }, lp(act.dp(370), WRAP).also { it.leftMargin = act.dp(16) })
        })
        next = act.button("NEXT  ›", Btn.PRIMARY, 13f) {
            if (page < pages.size - 1) { page++; render() } else { act.profile.tutorialSeen = true; act.profile.save(); close() }
        }
        addView(act.hbox {
            addView(dots, lp(0, WRAP, 1f))
            addView(act.button("SKIP", Btn.GHOST, 12f) { act.profile.tutorialSeen = true; act.profile.save(); close() }, lp(WRAP, act.dp(40)).also { it.rightMargin = act.dp(8) })
            addView(next, lp(act.dp(140), act.dp(40)))
        }, lp(MATCH, WRAP).also { it.topMargin = act.dp(16) })
    }
    render()
    close = act.dialog(box)
}

// ====================================================================== results
class ResultScreen(act: MainActivity, private val title: String, private val lines: List<Pair<String, String>>, private val grade: Float,
                   private val good: Boolean) : Screen(act) {
    override val music = 0.9f
    override val engineGain = 0.25f

    override val root: View = FrameLayout(act).apply {
        setBackgroundColor(0xA0070A0E.toInt())
        val box = act.hbox(Gravity.CENTER_VERTICAL) {
            background = act.glass(22f, 0xF0141A22.toInt())
            elevation = act.dpf(18)
            setPadding(act.dp(26), act.dp(18), act.dp(26), act.dp(18))
            addView(act.vbox(Gravity.CENTER_HORIZONTAL) {
                addView(act.text(gradeLetter(grade), 76f, gradeColor(grade), C.LOGO).apply { setShadowLayer(act.dpf(22), 0f, 0f, withAlpha(gradeColor(grade), 0xA0)) })
                addView(act.text("GRADE", 10f, C.DIM, C.SEMI).apply { letterSpacing = 0.3f })
            }, lp(act.dp(120), WRAP))
            addView(act.vbox {
                addView(act.text(title, 24f, if (good) C.ACCENT else C.BAD, C.LOGO))
                lines.forEach { (k, v) ->
                    addView(act.hbox {
                        addView(act.text(k, 13f, C.DIM), lp(act.dp(190), WRAP))
                        addView(act.text(v, 14f, C.TEXT, C.MONO))
                    }, lp(WRAP, WRAP).also { it.topMargin = act.dp(5) })
                }
                addView(act.button("BACK TO GARAGE", Btn.PRIMARY, 14f) { act.show(GarageScreen(act)) }, lp(act.dp(300), act.dp(46)).also { it.topMargin = act.dp(16) })
            }, lp(WRAP, WRAP).also { it.leftMargin = act.dp(16) })
        }
        addView(box, flp(WRAP, WRAP, Gravity.CENTER))
        box.scaleX = 0.9f; box.scaleY = 0.9f
        box.animate().scaleX(1f).scaleY(1f).setDuration(300).start()
    }

    override fun onShow() {
        if (good) act.cash()
        act.setSafe(0.02f, 0.02f, 0.02f, 0.02f)
    }

    override fun onBack(): Boolean { act.show(GarageScreen(act)); return true }
}
