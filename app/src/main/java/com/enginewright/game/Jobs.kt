package com.enginewright.game

import kotlin.random.Random

/** Generates repair jobs: a customer, a car, a symptom and the hidden faults behind it. */
object Jobs {
    private class Template(
        val key: String, val complaint: String, val base: Int, val diff: Int, val petrol: Boolean = true,
        val diesel: Boolean = true, val minRep: Int = 0, val faults: (Int, Int, Int) -> String,
    )

    private val templates = listOf(
        Template("plug", "Runs rough and shakes at idle. Check-engine light flashing.", 240, 1, diesel = false) { c, _, _ -> "plug:$c" },
        Template("coil", "Stumbles and misfires when accelerating hard.", 300, 1, diesel = false) { c, _, _ -> "coil:$c" },
        Template("glow", "Very hard to start on cold mornings, clatters and smokes white for a minute.", 260, 1, petrol = false) { c, _, _ -> "glow:$c" },
        Template("vcgasket", "Oil dripping onto the exhaust. Burning smell from the engine bay.", 280, 1) { _, b, _ -> "vcgasket:$b" },
        Template("pangasket", "Oil spots on the driveway every morning.", 320, 1) { _, _, _ -> "pangasket" },
        Template("injector", "Poor fuel economy, smells of fuel, lumpy idle.", 360, 2) { c, _, _ -> "injector:$c" },
        Template("exhgasket", "Ticking noise from the engine that speeds up with the revs.", 380, 2) { _, b, _ -> "exhgasket:$b" },
        Template("waterpump", "Overheats in traffic. Puddle of coolant under the front.", 460, 2) { _, _, _ -> "waterpump" },
        Template("oilpump", "Oil pressure light flickers at idle once warm.", 900, 3, minRep = 4) { _, _, _ -> "oilpump" },
        Template("chain", "Rattles on cold start, rough running, cam timing fault code.", 820, 3, minRep = 3) { _, b, _ -> "chain:$b" },
        Template("headgasket", "White smoke from the exhaust, overheating, milky oil.", 1300, 3, minRep = 5) { c, b, _ -> "headgasket:$b:$c" },
        Template("valves", "Timing chain jumped on the motorway. Now it cranks but won't run.", 1650, 4, minRep = 8) { c, b, _ -> "chain:$b,valves:$c" },
        Template("rodbearing", "Deep knock that gets louder with revs. Oil light flickers.", 1750, 4, minRep = 8) { c, _, _ -> "rodbearing:$c" },
        Template("rings", "Blue smoke, burns a litre of oil every 1000 km, down on power.", 1950, 4, minRep = 10) { c, _, _ -> "rings:$c" },
        Template("mainbearings", "Low oil pressure everywhere and a rumble from the bottom end.", 2800, 5, minRep = 16) { _, _, _ -> "mainbearings" },
    )

    private val firstNames = listOf("Ayesha", "Bilal", "Carmen", "Dmitri", "Elena", "Farhan", "Grace", "Hamza", "Ines", "Jamal", "Kenji",
        "Laila", "Marco", "Nadia", "Omar", "Priya", "Quinn", "Rafael", "Sara", "Tomas", "Usman", "Valeria", "Wei", "Yusuf", "Zara")
    private val lastNames = listOf("Khan", "Silva", "Novak", "Okafor", "Haddad", "Tanaka", "Moreau", "Rossi", "Iqbal", "Petrov", "Larsen", "Mendes")
    private val cars = listOf("hatchback", "family sedan", "estate", "pickup", "coupe", "roadster", "delivery van", "SUV", "track car", "taxi")

    fun refill(p: Profile, catalog: List<EngineInfo>, count: Int = 6) {
        val r = Random(System.nanoTime())
        val engines = catalog.filter { it.rep <= p.rep + 1 }
        while (p.jobs.size < count && engines.isNotEmpty()) {
            val e = engines[r.nextInt(engines.size)]
            val pool = templates.filter { t -> t.minRep <= p.rep && (if (e.diesel) t.diesel else t.petrol) }
            if (pool.isEmpty()) break
            val t = pool[r.nextInt(pool.size)]
            val c = r.nextInt(e.cyl)
            val b = if (e.banks > 1) r.nextInt(2) else 0
            val faults = t.faults(c, b, 0)
            val scale = 0.75f + 0.11f * e.cyl + 0.06f * e.diff
            val payout = ((t.base * scale * (0.9f + 0.25f * r.nextFloat())) / 10).toInt() * 10
            val year = 1996 + r.nextInt(29)
            val car = "$year ${cars[r.nextInt(cars.size)]}"
            val cust = "${firstNames[r.nextInt(firstNames.size)]} ${lastNames[r.nextInt(lastNames.size)]}"
            val diff = (t.diff + if (e.cyl >= 8) 1 else 0).coerceAtMost(5)
            p.jobs.add(Job(p.newId(), cust, car, e.id, faults, t.complaint, payout, diff, 240 + 120 * diff))
        }
    }
}
