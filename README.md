# Enginewright

A 3D Android game about building real engines from a bare block: every bearing shell, piston ring,
gasket and bolt. Torque to spec, set the ring gaps, time the cams, then fire it up on the dyno and
watch the four strokes happen inside the cylinders.

## What's in the game

- **9 engines**: 450cc single, I3 turbo, I4, flat-4 boxer, 60° V6, straight-six, I4 turbo-diesel,
  cross-plane OHV V8 and a 60° V12. Each one is generated from its real geometry (bore, stroke, rod
  length, bank angle, firing order), so crankshaft throws, cam lobes and valve events are correct
  for that layout.
- **150 to 790 parts per engine**: block, main shells, crank, caps, main bolts, pistons, wrist pins,
  circlips, three rings per piston, rods, rod shells and caps, head gasket, head, valves, springs,
  retainers, keepers, buckets or lifters/pushrods/rockers, cams, cam caps, sprockets, chain,
  tensioner, covers, gaskets, plugs, coils, injectors, manifolds, turbo, water pump, alternator,
  starter, flywheel and every bolt that holds them.
- **Workshop mini-games**:
  - a torque wrench you hold and release inside the spec band, with two-stage spiral head-bolt
    sequences;
  - ring-gap orientation;
  - cam timing marks;
  - piston insertion with the crank rotated to BDC;
  - an engine stand that flips for bottom-end work;
  - a workbench for sub-assemblies.
- **Repair jobs**: customers describe symptoms such as misfires, blue smoke, rod knock or a blown
  head gasket. You diagnose with an oil check and compression and leak-down tests, tear down only
  what you have to, replace the faulty parts and test-run the engine before delivering it.
- **Physics**: a mean-value thermodynamic model with volumetric efficiency, throttle and
  manifold pressure, turbo spool, friction, idle control, rev limiter, crank inertia, starter and
  compression torque. Faults and assembly quality change compression, misfires, knock, oil
  pressure and smoke colour. A loose rod bolt can spin a bearing, and bad cam timing bends valves.
- **Procedural audio** (no samples): per-cylinder exhaust pulses in firing order go through
  header delays, pipe waveguides, body resonance and a muffler model. Intake roar, valvetrain
  ticks, diesel clatter, turbo whistle, blow-off and overrun pops are synthesised the same way.
  Workshop sounds use modal synthesis: ratchets, the torque-wrench click, an impact gun, metal
  clinks and ring pings, all through a garage reverb.
- **X-ray dyno view**: a slow-motion cutaway shows the intake charge, compression heating, spark,
  flame front and exhaust. It also shows the live P–V diagram and the chemistry of each stroke.
  Exhaust headers glow red-hot under load.

## UI, camera & audio (v1.1)

- **Camera**: safe-area-aware framing, so the engine is centred in the part of the screen that isn't
  covered by the HUD. The projection is lens-shifted rather than letterboxed. Build mode frames the
  parts actually on the stand; run mode uses a low hero angle. Orbit has fling inertia, and
  selecting a part swings the camera round to the side it goes in from. X-ray frames the focused
  cylinder, and the view button cycles 3/4, front, side, top and workbench.
- **UI**: responsive scaling for short landscape phones, bundled Barlow / Russo One / Share Tech Mono
  fonts (OFL), vector icon toolbar and glass panels.
  - **Workshop**: a slim parts tray plus a **NEXT** button that fits the recommended part (hold it
    to fit all). Torque and alignment panels slide in while the 3D view re-frames around them.
  - **Garage**: split layout with a live 3D preview of the selected engine.
  - **Dyno**: compact gauge cluster and a filled power/torque chart.
- **Audio**:
  - **Engine**: shaped blowdown pulses, header resonance, a lighter tailpipe comb, bass body and a
    firing-order harmonic layer for the V8 and boxer burble. Banks are panned left/right and a
    short Haas delay widens the sound.
  - **Room and menus**: true-stereo garage reverb, and generative ambient music in the menus.
  - **Output**: the AAudio buffer is larger to prevent crackles.

## Tech

| Layer | Implementation |
| --- | --- |
| Native core | C++17 (NDK): procedural geometry, assembly graph, physics, audio, renderer |
| Rendering | OpenGL ES 3.0, instanced PBR (GGX), studio environment reflections, 2048² PCF shadow map, MSAA 4x, x-ray / glow / particle passes |
| Audio | AAudio low-latency float stream, lock-free event queue |
| UI | Kotlin, framework widgets only (no AndroidX), custom gauges and charts |
| Performance | instancing (~150 draw calls for a 790-part V12), frustum and sub-pixel culling, adaptive render scale, 16 KB page-aligned `.so` |

Min SDK 28 (Android 9). ABIs: arm64-v8a, armeabi-v7a, x86_64.

## Get the APK

Every push runs the **Android APK** GitHub Action. Open the run under the repository's
**Actions** tab and download the `Enginewright-apk` artifact. It's a zip that contains
`app-release.apk`. The APK is signed with a debug key so you can sideload it.

## Build locally

```bash
./gradlew assembleRelease        # needs Android SDK 35, NDK 27.2.12479018, CMake 3.22.1
```

`tools/host/` holds a desktop harness that renders frames offscreen (EGL surfaceless + Mesa) and
runs a robot-player test that builds, torques, times, starts and dynos whole engines:

```bash
cd tools/host && cmake -B build -G Ninja && ninja -C build
EGL_PLATFORM=surfaceless ./build/ew_host v8_62 showcase out.ppm
```

## Project layout

```
app/src/main/cpp/
  engine_spec.*   engine catalogue + crank/bank/firing-order layout
  assembly.*      parts catalogue, dependency graph, procedural part meshes
  mesh.*          geometry builders (lathe, threads, gears, springs, swept tubes, plates)
  renderer.*      GLES3 renderer
  sim.*           engine physics and dyno
  synth.*         procedural audio engine
  game.*          sessions, interaction, mini-games, camera, effects, diagnostics
  jni_bridge.cpp, audio_android.cpp
app/src/main/java/com/enginewright/game/
  MainActivity, GameView, Screens (title/garage/settings/results), Workshop (build + run HUDs),
  Widgets (gauges, dyno chart, ring dial, P–V chart), Profile, Jobs
```
