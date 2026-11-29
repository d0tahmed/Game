package com.enginewright.game

import android.content.Context
import org.json.JSONArray
import org.json.JSONObject

data class EngineInfo(
    val id: String, val name: String, val tag: String, val desc: String, val cyl: Int, val cc: Float,
    val bore: Float, val stroke: Float, val cr: Float, val redline: Float, val kw: Float, val kwRpm: Float,
    val nm: Float, val nmRpm: Float, val price: Int, val sell: Int, val rep: Int, val diff: Int,
    val diesel: Boolean, val turbo: Boolean, val ohv: Boolean, val banks: Int,
) {
    val hp get() = kw * 1.341f

    companion object {
        fun parse(json: String): List<EngineInfo> {
            val a = JSONArray(json)
            return (0 until a.length()).map { i ->
                val o = a.getJSONObject(i)
                EngineInfo(
                    o.getString("id"), o.getString("name"), o.getString("tag"), o.getString("desc"), o.getInt("cyl"),
                    o.getDouble("cc").toFloat(), o.getDouble("bore").toFloat(), o.getDouble("stroke").toFloat(),
                    o.getDouble("cr").toFloat(), o.getDouble("redline").toFloat(), o.getDouble("kw").toFloat(),
                    o.getDouble("kwRpm").toFloat(), o.getDouble("nm").toFloat(), o.getDouble("nmRpm").toFloat(),
                    o.getDouble("price").toInt(), o.getDouble("sell").toInt(), o.getInt("rep"), o.getInt("diff"),
                    o.getBoolean("diesel"), o.getBoolean("turbo"), o.getBoolean("ohv"), o.getInt("banks"),
                )
            }
        }
    }
}

data class Job(
    val id: String, val customer: String, val vehicle: String, val engineId: String, val faults: String,
    val complaint: String, val payout: Int, val difficulty: Int, val timeTarget: Int,
) {
    fun toJson(): JSONObject = JSONObject().put("id", id).put("customer", customer).put("vehicle", vehicle)
        .put("engineId", engineId).put("faults", faults).put("complaint", complaint).put("payout", payout)
        .put("difficulty", difficulty).put("timeTarget", timeTarget)

    companion object {
        fun from(o: JSONObject) = Job(
            o.getString("id"), o.getString("customer"), o.getString("vehicle"), o.getString("engineId"),
            o.getString("faults"), o.getString("complaint"), o.getInt("payout"), o.getInt("difficulty"), o.optInt("timeTarget", 600),
        )
    }
}

data class BuiltEngine(
    val uid: String, val engineId: String, val name: String, val quality: Float, val kw: Float, val nm: Float, val value: Int,
) {
    fun toJson(): JSONObject = JSONObject().put("uid", uid).put("engineId", engineId).put("name", name)
        .put("quality", quality.toDouble()).put("kw", kw.toDouble()).put("nm", nm.toDouble()).put("value", value)

    companion object {
        fun from(o: JSONObject) = BuiltEngine(
            o.getString("uid"), o.getString("engineId"), o.getString("name"), o.getDouble("quality").toFloat(),
            o.getDouble("kw").toFloat(), o.getDouble("nm").toFloat(), o.getInt("value"),
        )
    }
}

data class Session(val engineId: String, val mode: String, var data: String, val jobId: String?)

data class Tool(val bit: Int, val name: String, val price: Int, val desc: String)

object Tools {
    val all = listOf(
        Tool(1, "Click Torque Wrench", 650, "Clicks and stops at the exact spec. Perfect torque, every bolt."),
        Tool(2, "Impact Wrench", 900, "Air-powered rattle gun. Snugs and breaks loose bolts in a blink."),
        Tool(4, "Compression Tester", 250, "Screws into a plug hole and reads cranking pressure per cylinder."),
        Tool(8, "Leak-Down Tester", 450, "Pressurises a cylinder at TDC and tells you where the air escapes."),
        Tool(16, "Timing Light", 300, "Reads the exact cam timing offset while you set the chain."),
        Tool(32, "Assembly Lube", 120, "Protects bearings on first fire-up. Better builds sell for more."),
    )
}

/** Persistent player state (money, reputation, tools, jobs, built engines, settings, in-progress session). */
class Profile(ctx: Context) {
    private val sp = ctx.getSharedPreferences("enginewright_profile", Context.MODE_PRIVATE)
    var money = 1500
    var rep = 0
    var tools = 0
    var quality = 1
    var volume = 0.9f
    var imperial = false
    var autoFlip = true
    var music = true
    var builds = 0
    var repairs = 0
    var tutorialSeen = false
    /** Admin mode: unlimited money, every kit and job unlocked, every tool owned. Real values are kept and restored when switched off. */
    var admin = false
        private set
    private var backupMoney = 1500
    private var backupRep = 0
    private var backupTools = 0
    val engines = mutableListOf<BuiltEngine>()
    val jobs = mutableListOf<Job>()
    var session: Session? = null
    var nextId = 1

    fun renderScale() = when (quality) { 0 -> 0.62f; 1 -> 0.8f; else -> 1.0f }

    fun load() {
        val s = sp.getString("p", null) ?: return
        try {
            val o = JSONObject(s)
            money = o.optInt("money", 1500)
            rep = o.optInt("rep", 0)
            tools = o.optInt("tools", 0)
            quality = o.optInt("quality", 1)
            volume = o.optDouble("volume", 0.9).toFloat()
            imperial = o.optBoolean("imperial", false)
            autoFlip = o.optBoolean("autoFlip", true)
            music = o.optBoolean("music", true)
            builds = o.optInt("builds", 0)
            repairs = o.optInt("repairs", 0)
            tutorialSeen = o.optBoolean("tutorialSeen", false)
            backupMoney = o.optInt("backupMoney", money)
            backupRep = o.optInt("backupRep", rep)
            backupTools = o.optInt("backupTools", tools)
            if (o.has("admin")) admin = o.getBoolean("admin") else if (ADMIN_DEFAULT) setAdmin(true)
            nextId = o.optInt("nextId", 1)
            engines.clear()
            o.optJSONArray("engines")?.let { a -> for (i in 0 until a.length()) engines.add(BuiltEngine.from(a.getJSONObject(i))) }
            jobs.clear()
            o.optJSONArray("jobs")?.let { a -> for (i in 0 until a.length()) jobs.add(Job.from(a.getJSONObject(i))) }
            session = o.optJSONObject("session")?.let {
                Session(it.getString("engineId"), it.getString("mode"), it.optString("data", ""), if (it.has("jobId")) it.getString("jobId") else null)
            }
        } catch (_: Exception) {
        }
        if (!sp.contains("p") && ADMIN_DEFAULT) setAdmin(true)
        applyAdmin()
    }

    fun save() {
        applyAdmin()
        val o = JSONObject()
            .put("money", money).put("rep", rep).put("tools", tools).put("quality", quality)
            .put("volume", volume.toDouble()).put("imperial", imperial).put("autoFlip", autoFlip).put("music", music)
            .put("builds", builds).put("repairs", repairs).put("tutorialSeen", tutorialSeen).put("nextId", nextId)
            .put("admin", admin).put("backupMoney", backupMoney).put("backupRep", backupRep).put("backupTools", backupTools)
        o.put("engines", JSONArray().apply { engines.forEach { put(it.toJson()) } })
        o.put("jobs", JSONArray().apply { jobs.forEach { put(it.toJson()) } })
        session?.let { s ->
            val so = JSONObject().put("engineId", s.engineId).put("mode", s.mode).put("data", s.data)
            s.jobId?.let { so.put("jobId", it) }
            o.put("session", so)
        }
        sp.edit().putString("p", o.toString()).apply()
    }

    fun reset() {
        money = 1500; rep = 0; tools = 0; builds = 0; repairs = 0; tutorialSeen = false
        backupMoney = 1500; backupRep = 0; backupTools = 0
        engines.clear(); jobs.clear(); session = null
        save()
    }

    fun newId(): String = "e${nextId++}"
    fun hasTool(bit: Int) = tools and bit != 0

    fun setAdmin(on: Boolean) {
        if (on == admin) return
        if (on) { backupMoney = money; backupRep = rep; backupTools = tools }
        else { money = backupMoney; rep = backupRep; tools = backupTools }
        admin = on
        applyAdmin()
    }

    /** Keeps the admin wallet topped up and everything unlocked. */
    fun applyAdmin() {
        if (!admin) return
        money = ADMIN_MONEY
        rep = maxOf(rep, 99)
        tools = 63
    }

    companion object {
        const val ADMIN_MONEY = 999_999_999
        /** Admin mode is switched on for new installs of this build. Set to false before a public release. */
        const val ADMIN_DEFAULT = true
        /** Shows the Admin Mode switch in Settings. Set to false before a public release. */
        const val ADMIN_AVAILABLE = true
    }
}
