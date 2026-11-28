# Counter-Strike: ONE POINT SIX (CS:OPS)

[![Discord](https://img.shields.io/badge/Discord-join%20the%20community-5865F2?logo=discord&logoColor=white)](https://discord.gg/crHBr2Bgfw) [![Download](https://img.shields.io/github/v/release/supakops/cs-ops?label=download&color=E5A32B)](https://github.com/supakops/cs-ops/releases/latest)

> A modernized Counter-Strike 1.6 built on Xash3D FWGS. Free fan project, **not affiliated with Valve**. You must own Counter-Strike on Steam: no Valve file is provided, they are copied from the player's own Steam installation.
>
> Planning document written on 2026-11-26. Project name chosen on 2026-11-28: Counter-Strike: ONE POINT SIX (CS:OPS). A French snapshot of this document is kept in [`docs/README.fr.md`](docs/README.fr.md).

## Play (beta)

1. Download **CSOPS.exe** from the [latest release](https://github.com/supakops/cs-ops/releases/latest) and put it in an empty folder (not inside your Steam folder).
2. Run it. The first time, it copies your Steam Half-Life (with Counter-Strike) into a `game` subfolder (about 4 GB; your Steam folder is never modified), then downloads the CS:OPS client (about 60 MB).
3. Click **PLAY**.

Requirements: Windows, Steam running and signed in, Counter-Strike in your Steam library.

The launcher updates itself and the game every time it starts. If something goes wrong, click **Bug report logs**: a `.zip` file is created on your desktop; post it in the Discord `#bug-reports` channel or attach it to a [GitHub issue](https://github.com/supakops/cs-ops/issues) with a short description. The ranked rules are under **Rules** in the launcher.

💬 **Community Discord**: https://discord.gg/crHBr2Bgfw (announcements, patch notes, support, looking for group).

---

## 1. Goal and rules

Modernize the comfort, interface and matchmaking of CS 1.6 **without changing the gameplay**.

| Rule | Consequence |
|---|---|
| Gameplay untouched | Movement, weapons, recoil, hitboxes and economy identical by default |
| Look preserved | Light improvements, not a remake |
| Authoritative server | Everything that affects fairness is validated or enforced by the server |
| Every option is reversible | A "Classic 1.6" preset restores the original rendering |
| No game file distributed | Each player provides `valve/` and `cstrike/` from their Steam copy |

**Legend**: ✅ checked in the code (commits below) · 🌐 found on the web · 💡 proposal or general knowledge, to be validated. Effort: S (days), M (weeks), L (months), rough estimates for one developer.

## 2. Technical base

| Component | Role | License |
|---|---|---|
| [Xash3D FWGS](https://github.com/FWGS/xash3d-fwgs) | Engine | GPL v3 or later ✅ (header of `host.c`; check the other files) |
| [cs16-client](https://github.com/Velaron/cs16-client) | Client: HUD, weapons, prediction | GPL v2 or later with a linking exception 🌐; derived code is also subject to the Valve SDK |
| `3rdparty/mainui_cpp` | Menus | GPL v2+ headers on the file examined ✅ |
| [ReGameDLL_CS](https://github.com/rehlds/ReGameDLL_CS) | Server logic | MIT ✅ (also read `LICENSE-TRANSITION.md`) |
| `3rdparty/yapb` | Bots | To be checked |

Versions examined: engine `bc1b451` (2026-11-24), client `4120cba` (2026-11-23).

Good to know:
- x86 build, 32-bit by default. 64-bit is possible but requires recompiling the game libraries; Metamod and AMX Mod X remain x86 🌐 ([Xash progress post](https://snmetamorph.github.io/posts/xash3d-fwgs-dec-2025)). **Recommendation 💡: start with 32-bit.**
- Connecting to GoldSrc servers: `connect ip:port gs`, with the [Steam broker](https://github.com/FWGS/steam-broker) and Half-Life bought on Steam. Some servers treat Xash as a fake client and reject it ✅ (`Documentation/goldsrc-protocol-support.md`).
- Trademark and rights: the Half-Life SDK only allows free distribution 🌐. Choose your own name and visuals, without presenting the project as official. Valve raised the trademark issue for [CS:Legacy](https://bo3.gg/news/cslegacy-may-not-be-released-valve-opposes-the-use-of-counter-strike-ip) 🌐. Code coming from reverse engineering remains a grey area.
- GPL: publish the sources of every distributed binary.

### First decision to make

| Option | Advantage | Drawback |
|---|---|---|
| **A. Dedicated ecosystem** (Xash protocol, our servers) | Full control, consistent matchmaking and anti-cheat | Players must be attracted |
| B. Compatible with GoldSrc servers | Existing player base | Steam broker, possible rejections, little control |

💡 Recommendation: **A** as the target, B as "best effort". Access to VAC servers and the effect of a modified client on a Steam account must be checked before any test on public servers.

## 3. Phase 0: foundations (M)

- [~] Fork engine, client, menu and server; pin the versions (submodules) — commits pinned in `tools/build.sh`, git repository and forks to do
- [~] Build on Windows and Linux; GitHub Actions CI — Windows (MinGW cross-compile) ✅, Linux and CI to do
- [~] Run a local game with bots, then a dedicated server — local game ✅ (de_dust2, 9 YaPB bots), dedicated server to do
- [~] Comparison bench against Steam CS 1.6: speed, jump height, distances, recoil, fire rate, damage, reload time — movement bench ✅ (jump, chained jumps, acceleration, braking, running jump, 100→500 FPS); Steam reference, weapons and strafing to do
- [ ] Reproducible demos and test maps to detect regressions
- [ ] Unify or monitor the two copies of `pm_shared` (client and ReGameDLL), which already differ ✅

**Exit criterion**: playable local game and recorded reference measurements.

### Progress (updated 2026-11-26, 9:40 pm)

**Status**: the **recommended first iteration** (section 10) is done. **J1 done** on the code side (section 5: crosshair, HUD, brightness, telemetry; the MSAA/anisotropy/FPS limit/VSync video options come with the J3 menu). **J2 considered done**: fixed-step physics `cl_fixedtick` is the client's base, enabled by default. It is validated from 60 to 500 FPS for movement, shooting (fire rate, recoil) and on a degraded network, with a server-side check (`sv_fixedtick`). Ladders and surf not tested: the principle is validated. Phase 0: the git repository, Linux/CI, the dedicated server, ReGameDLL and the Steam CS 1.6 reference remain.

**Done**
- Project folder: game files copied from Steam into `game/` (excluding demos, downloads, `cstrike_hd`, `platform`); the Steam folder is not modified.
- Windows x86 build with cross MinGW-w64: Xash3D FWGS engine (`bc1b451`), cs16-client (`4120cba`), mainui_cpp menu, YaPB 4.8.1 bots, SDL2 2.32.8. Patches in `patches/`, reproducible script in `tools/build.sh` (not yet replayed end to end).
- Server side: Valve's original `mp.dll` for now (ReGameDLL not built yet).
- Playable local game with full HUD: `Lancer_bots_dust2.bat` (de_dust2, 9 bots).
- **FPS/ping panel** (client, `cl_dll/perf_panel.cpp`): `cl_perfpanel 1` = FPS; `2` = average FPS, 1% low, frame time, ping, loss. Refreshed twice per second, green / yellow (< 60) / red (< 30) based on the 1% low. Position: `cl_perfpanel_x` (negative = from the right edge), `cl_perfpanel_y`.

**Development launchers**
| File | Use |
|---|---|
| `Lancer_bots_dust2.bat` | Play: de_dust2, 9 bots, hitch detector at 50 ms |
| `Mesure_saut.bat` | Measurement bench: flat map `bench_flat`, no bots; F9 / F8 / F6 / F7 (see below) |
| `Debug_crash.bat` | Diagnostics only: detailed log and `-hangdump 20`, which freezes the game ~0.5 s every 20 s |

Each launcher first closes a running instance and installs the DLLs dropped as `.new`.

**Diagnostic and measurement tools**
- Engine, crash: trace written to `engine.log` before the error box, with `module+offset` and a stack scan. Symbolization: `addr2line -e <unstripped dll> <ImageBase + offset>`.
- Engine, `-hangdump <s>`: captures the main thread's stack every `<s>` seconds (10 times max) and records the suspension time.
- Engine, `host_hitchlog <ms>`: every frame longer than the threshold is logged with the input / server (game + bots) / client (rendering) / outside-engine breakdown.
- Client, `cl_jumpstats 1`: on every landing, apex since take-off, flight time, distance, height difference, speeds, frame count.
- Client, `cl_movestats 1`: acceleration time and distance (0 → max speed) and braking (→ 0), on the ground.
- `cstrike/jumptest.cfg` (key **F9**): at 100, 200, 300 and 500 FPS: 4 standing jumps, 2 crouch jumps, chained jumps (press every 2 frames for 4 s, like a mouse wheel), forward then backward acceleration/braking, running jump back and forth. ⚠️ The script replaces F9 in the project config.
- Check after each build: look for `eb fe` patterns (`jmp .`) in the DLL disassembly.
- Engine, `sv_movestats 1`: same measurements on the server side, on the commands actually executed and in command time (sum of `msec`), with the average duration of the received commands. **This is the reference measurement**: client statistics see the displayed state, which includes `cl_fixedtick`'s virtual commands.
- `bench_flat` map (`game/cstrike/maps/`, generated by `tools/maps/make_bench_flat.py`, compiled with SDHLT): closed, flat 6144 × 1024 u room. The T spawn is in the center, facing the axis, with 3000 u of free floor in front and behind. It replaces de_dust2, whose spawn orientation and steps skewed the paths.
- `jumptest.cfg`, generated by `tools/bench_cfg.py`: each step (60, 100, 144, 200, 300, 500 FPS) starts with `sv_restart` (same spawn, same orientation), then: standing and crouch jumps, chained jumps (press every 2 frames), acceleration/braking, running jump, air strafe (keyboard rotation), Glock rapid fire, AK-47 bought then held fire for 2.5 s. **F9** = reference run (`cl_fixedtick 0`), **F8** = `cl_fixedtick 10`, **F7** = network (`fakelag 100`, `fakeloss 2`, `cl_predstats 1`, 144 and 300 FPS), **F2** = server check (`sv_fixedtick 10` in warning mode), **F6** = everything in a row (~15 min), **F4** = short check (144 and 200 FPS), **F3** = purchase diagnostics.
- Engine: `cl_predstats 1` (prediction error summary every 10 s) and `sv_fire` lines (bursts per player: count, duration, average interval, recoil at each shot).
- Client: in developer mode (`-dev 1`), messages displayed in the center of the screen (purchase errors, round events) are also written to the console and the log (`centerprint:`).
- Results: `docs/bench_2026-11-26.md`.
- `tools/bench_table.py engine.log [title]`: table per FPS from the `sv_jump` / `sv_move` lines.

**Fixed bugs**
- Client frozen at startup: the client's CMake defines `-D_strnicmp=strncasecmp` for non-MSVC compilers; under MinGW, `strncasecmp` is an inline function that calls `_strnicmp`, hence an infinite recursion compiled into a `jmp` loop on itself (`Q_buildnum`, `Localize_AddToDictionary`). Fix: no redefinition of `stricmp`/`strnicmp`/`_strnicmp` under MinGW. ⚠️ ReGameDLL contains the same definition: neutralize it before building it.
- Engine: infinite loop in `R_StoreEfrags` (original bug: `continue` without advancing if a model has an invalid type). The other `jmp .` loops of the engine are on error paths (`Con_AddLine` out of bounds, audio decoders on a corrupted file).
- In-game freezes reported: caused by `-hangdump` in `Debug_crash.bat` (300 to 500 ms per capture). In a normal launch: **0 frames above 50 ms** over 3 min 30 with 9 bots, and 0 during the ~8 min of the bench. YaPB's navigation data computation on a map's first launch is split per frame or done on a thread.

**Reference measurements (2026-11-26, `bench_flat` map, server measurement, knife/pistol 250 u/s)**

| fps_max | Standing apex | Chained apex (stabilized) | Acceleration 0→250 | Braking 250→0 | Running jump |
|---|---|---|---|---|---|
| 100 | 44.99 u | 33.30 u | 410 ms / 64.6 u | 550 ms / 48.6 u | 167.5 u |
| 200 | 45.00 u | 33.15 u (−0.5%) | 410 ms / 63.7 u (−1.4%) | 545 ms / 50.8 u (+4.5%) | 166.2 u (−0.8%) |
| 300 | 45.00 u | 33.19 u (−0.3%) | 413 ms / 64.2 u (−0.6%) | 547 ms / 51.4 u (+5.8%) | 166.0 u (−0.9%) |
| 500 | 45.00 u | 33.12 u (−0.5%) | 412 ms / 63.9 u (−1.1%) | 548 ms / 52.2 u (+7.4%) | 166.2 u (−0.8%) |

Reading:
- **Vertical jump**: framerate-independent (theory: 268.3 u/s, apex 45 u, flight 671 ms).
- **Braking**: this is the main difference, up to 7.4% more sliding at 500 FPS.
- **Acceleration, chained jumps, running jump**: differences of 0.3 to 1.4%.
- The first measurements taken on de_dust2 (acceleration −3 to −4%) were skewed by the spawn orientation and the terrain; they are replaced by these.
- Correction by the `cl_fixedtick` prototype: see section 4. Not measured yet: air strafe, ladders, crouching mid-air. Steam CS 1.6 reference to do (measurement from a demo or `cl_showpos`).

**Known issues (to handle)**
- ~~Heavily overexposed image~~: fixed in J1 (brightness defaults, see section 5).
- `sprites/hud.txt`: "unexpected end (215 should be 190)"; the HUD displays correctly (health, money, ammo, radar).
- ~~Weapons can't be bought on `bench_flat`~~: buying worked, but automatic weapon switching is disabled in the config copied from Steam. The bench selects the weapon explicitly (`weapon_ak47`). `bench_flat` has a `func_buyzone` over the whole room and reduced lighting (readable HUD).
- `Debug_crash.bat` / `Lancer_bots_dust2.bat` now also use the fixed step (it is the default).
- Harmless warnings: unknown commands (`vid_scale`, `joy*`, `s_ref*`), `yb_*` cvars requested before YaPB is loaded, 4 unread certificates in `cacert.pem`.

**Next step**: J5 (matchmaking MVP: our own list/master, scoring criteria, server security); on the menu side, finish the modern look (see "J3 — progress").

## 4. FPS above 100 without breaking physics (L, priority)

### Current state of the code ✅
- `engine/common/host.c`: in multiplayer, a cap of **200 FPS**, raised to **1000** with `fps_override 1` (described as "not supported").
- `engine/client/cl_main.c`, `CL_CreateCmd`: the leftover milliseconds are **already accumulated** (`frametime_remainder`), which fixes the truncation of `msec`.
- `pm_shared`: physics is still integrated on each command, with a variable `frametime` step.
- Post-jump penalty (`fuser2`): the slowdown factor is applied on every command, regardless of its duration. More FPS means more applications.
- ReGameDLL offers `mp_stamina_restore_rate` (default 0) to scale it to a reference FPS. **The client's `pm_shared` doesn't have this fix**: enabling it on the server alone risks causing prediction errors.
- `cl_cmdrate` clamped between 10 and 100 (default 30); `cl_updaterate` 20 and `ex_interp` 0.1 by default.

Reports 🌐: movement differences depending on FPS ([speedrun wiki](https://wiki.sourceruns.org/wiki/FPS_Effects)) and, in a [Xash issue](https://github.com/FWGS/xash3d-fwgs/issues/1864), a slowdown above 600 FPS and a risk of an anti-flood kick. That issue may predate the current code: to be reproduced.

### Options

| Option | Principle | Pros | Cons |
|---|---|---|---|
| 1. Simple cap | 200 FPS, then measure | Immediate | Remaining differences |
| 2. Fix each dependency | Port the `fuser2` fix to the client, audit gravity, friction, acceleration, water, ladders | Targeted | Long, side effects |
| **3. Decouple rendering and simulation** 💡 | Fixed-step commands (10 ms = 100 FPS behavior); free rendering with interpolation; aim sampled every frame | Hardware-independent physics | Engine work; shooting, mouse latency and prediction to validate |

**Recommendation**: 1 to measure, then prototype 3. Keep 2 as a fallback.

Watch points for option 3: aim angle at the exact moment of the click, weapon events, spectator view, demos, 144 Hz screens that are not multiples of 100. On the server side, enforce the step and reject inconsistent `msec` values (speedhack).

### Option 3 chosen: fixed step `cl_fixedtick`, the client's default behavior (2026-11-26) ✅

**Decision**: this is the client's base. `cl_fixedtick` is 10 by default and is not saved in the config: an old value cannot disable it. `cl_fixedtick 0` (old mode, one command per frame) stays available for bench comparisons.

**Principle** (engine, `engine/client/cl_main.c`): every movement command sent to the server lasts exactly 10 ms, whatever the FPS. Physics, on the server as in prediction, is therefore 100 FPS physics.
- **Above 100 FPS**: mouse and keyboard are read every frame; camera and aim stay smooth at the real FPS. Between two ticks, a **virtual** command covering the time elapsed since the last tick is predicted for display, but never sent or used for weapon events. Re-predictions triggered by server packets include it too (`cl.fixedtick_pending`).
- **Below 100 FPS**: the frame sends as many 10 ms commands as ticks elapsed (input read once, the following commands repeat it with only the held buttons). At most 10 per frame: beyond that, the time is dropped instead of flooding the server.
- **Buttons**: a tick sends the current state, plus any press that happened since the previous tick. A tap is never lost. A button held at the previous tick and released since is sent released, and the next press goes out on the following tick: jumping and semi-automatic fire retrigger exactly like at 100 FPS (mouse wheel, tapping).
- **Angle at the click**: a shot pressed between two ticks uses the aim angle of the click's frame, not the one of the next tick (up to 10 ms later). The displayed view keeps the current angle.
- Only in active multiplayer, outside demos. Nothing to change on the server: compatible with any GoldSrc server.

**Validation** (flat map `bench_flat`, `sv_movestats` server measurements, full session of 2026-11-26 at 9 pm, details in `docs/bench_2026-11-26.md`):

| | Without (one command per frame), difference vs 100 FPS | With `cl_fixedtick 10`, from 60 to 500 FPS |
|---|---|---|
| Duration of received commands | 16.67 ms (60) → 2.00 ms (500) | **10.00 ms** everywhere |
| Standing jump apex | 45.00 u everywhere | 44.99 u everywhere |
| Braking 250→0 | 45.8 u (60, −5.8%) → 52.2 u (500, +7.4%) | **48.6 u** everywhere (= 100 FPS) |
| Acceleration 0→250 | 67.1 u (60, +3.9%) → 63.7 u (500, −1.4%) | 63.9–65.2 u (±1%, depending on when the key is pressed) |
| Running jump | 166.0–167.5 u | **167.5 u** everywhere |
| Air strafe (speed at landing) | 301.3 (60) → 313.6 u/s (500), i.e. +2.9% at 500 FPS | **304.7–305.8 u/s** from 100 to 500 FPS; 300.5 u/s at 60 FPS |
| Chained jumps (stabilized apex) | 33.12–33.58 u | 33.30 u; 33.59 u at 60 and 144 FPS (see limits) |
| Rapid fire (Glock, press every 2 frames) | 152–167 ms between two shots depending on FPS | 160 ms (= 100 FPS) from 100 to 500 FPS |
| AK-47, 2.5 s held fire (fire rate) | 96.0 ms at 500 FPS (−4%, 27 shots instead of 25) → 100.0 ms at 60–100 FPS | **100.0 ms** everywhere (25 shots) |
| AK-47, recoil at each shot (average–max) | 3.69° (60) → 3.83° (500), max 4.74–4.79° | **3.65–3.73°**, max 4.74° everywhere |
| Network: `fakelag 100`, `fakeloss 2`, 144 and 300 FPS | — | 4 prediction errors over 34,180 server frames, all of 18 u = height change when crouching (one frame); no drift |
| Server check `sv_fixedtick 10` | Old mode at 200 FPS: 802 commands out of 901 out of spec, warning | No warning |

**Known limits**
- **Below 100 FPS**, input is read only once per frame: 2 consecutive ticks share the same angle (air strafe a bit less efficient: 300.5 vs 304.8 u/s at 60 FPS), and a chained jump may go out one tick later (apex 33.59 instead of 33.30 u). This is inherent to a 60 FPS display; the physics itself remains 100 FPS physics.
- **Presses faster than a tick**: at most one retrigger (jump, semi-automatic fire) every 2 ticks (20 ms), like at 100 FPS. With synthetic tapping at 72 Hz (144 FPS), we measure 178 ms between two shots instead of 160 ms. A human click (7–10 Hz) is not affected.
- **Acceleration ±1%**: the client counts a key as 0.5 during the frame it is pressed (`CL_KeyState`, inherited from Quake). Depending on whether that frame is virtual or a tick, the first tick gets 0.5 or 1.0. Possible fix: a time-weighted average of the movement axes over the tick.
- **Input → physics latency**: 0 to 10 ms (5 ms on average), as when playing at 100 FPS.
- **Fire rate**: a weapon's fire rate is rounded to the tick (Glock 150 ms nominal → 160 ms, AK-47 95.5 ms → 100 ms), exactly like at 100 FPS. Without a fixed step, high FPS fired faster (AK-47: 96 ms, Glock: 152 ms at 500 FPS): that advantage is removed. Aim punch (`punchangle`, recovered on each command) is identical too.
- **Not tested yet**: ladders, surf, water (to add to `bench_flat`), spectator, demos, real remote server.
- **Server side** ✅: `sv_fixedtick 10` (default 0, to stay compatible with existing servers and clients) checks that every player sends 10 ms commands. Over a 5 s window, more than 10% of out-of-spec commands trigger a warning; with `sv_fixedtick_kick 1`, the player is kicked ("This server requires 10 ms movement commands"). This blocks old or modified clients that would change the physics with shorter commands. Bots are not affected. To be enabled by default on the project's servers (matchmaking).

**Acceptance tests** (at 60, 100, 144, 240, 360, 500 FPS):
- [~] Jump, crouch jump, strafe, bunny hop, ladder, surf, fall: difference with the reference below a threshold set in advance (e.g. 1%) — jump, chaining, acceleration, braking, running jump, strafe ✅ from 60 to 500 FPS; ladder, surf, fall to do
- [x] Identical fire rate and recoil (Glock rapid fire, AK-47 held fire, from 60 to 500 FPS)
- [x] No visible prediction error at 100 ms latency and 2% loss (`fakelag 100`, `fakeloss 2`, 144 and 300 FPS)
- [ ] No anti-flood kick over 30 minutes

## 5. CS2-inspired options

### Existing ✅
- Crosshair: `xhair_*` variables (color, size, gap, thickness, dot, T shape, movement) and the `menus/Crosshair.cpp` menu
- `cl_righthand`, `cl_bob`, `cl_weaponlag`, `hud_color`
- `hud_scale`, `hud_scale_minimal_width`, `r_adjust_fov` (widescreen), `gl_msaa`, `gl_anisotropy`

### J1 — progress (2026-11-26)
- **Crosshair** ✅ share codes and profiles (`cl_dll/xhair_share.cpp`):
  - `xhair_code` shows a compact crosshair code, for example `XH-049G0-2HJ18-0G007-ZZZZT-Y` (17 bytes since v2: all `xhair_*` settings + RGBA color + outline color + checksum, in base32 without ambiguous characters; old 13-byte codes are still accepted).
  - `xhair_apply <code>` applies a code (dashes, spaces and lowercase accepted; O/I/L read as 0/1/1).
  - `xhair_save <name>` / `xhair_load <name>` manage profiles (`cstrike/xhair_<name>.cfg`).
  - Tested in game: apply, save, go back to the classic crosshair, reload. Original code identical; 1000 random round trips validated outside the game.
  - Existing features kept: shape, gap, thickness, dot, T shape, dynamic crosshair, color, additive, black outline (`xhair_pad`).
- **HUD** ✅ `hud_alpha` (0.2 to 1): global opacity of every element drawn through `DrawUtils::ScaleColors` (health, armor, ammo, money, timer…). Existing: `hud_color`, `hud_scale`.
- **Telemetry** ✅ `cl_perfpanel` panel (see Phase 0).
- **Brightness** ✅ defaults aligned with the current Steam CS 1.6 (25th anniversary update): `gamma 2.2` (new engine default), `brightness 0`, overbright `gl_overbright 1`. The old Steam config copied over (`brightness 2`, `gamma 3`) was interpreted by Xash with the old formula (light ×2 and gamma at maximum), hence the washed-out image. The project's local config was fixed. `Test_visuel.bat` (de_dust2, F1 to F5) is used to compare.
- **Video options**: the existing menu already offers gamma, brightness, overbright, filtering, HUD scale and borderless fullscreen. MSAA, anisotropy, FPS limit and VSync will be added in the menu overhaul (J3).
- **Crosshair outline** ✅ `xhair_pad_color "r g b a"` (default `0 0 0 -1`: black, same opacity as the crosshair), included in the share code. In a key binding, put the command in a `.cfg` (nested quotes don't work).
- **HUD safe zone** ✅ `hud_safezone` (0 to 15, in % of the screen height): margin between the HUD (health, armor, ammo, money, timer, scenario, train) and the edges.
- **Choke** ✅ the `cl_perfpanel 2` panel also shows choke (packets held back by the client) through the engine variable `cl_netchoke`.
- **Remaining**: nothing on the J1 code side.

### J3 — progress (2026-11-26, first part)
- **Configuration > Video > "Performance and interface" menu** ✅ (new, `PerfOptions.cpp`): MSAA anti-aliasing (`gl_msaa_samples`, applied on next start, the menu says so), anisotropic filtering (`gl_anisotropy`), FPS limit (`fps_max`), VSync (`gl_vsync`), HUD opacity (`hud_alpha`), HUD safe zone (`hud_safezone`). Tested in game: values are saved and read back.
- **Crosshair menu** ✅: outline color sliders (with a live preview), "Copy code" (copies the share code to the clipboard, through the new engine command `clipboard_copy`) and "Paste code" (applies the code from the clipboard) buttons. Tested: copy then paste gives "Crosshair applied".
- **Remaining for J3**: the new menu's button reuses the "Options" image (no dedicated artwork); visual overhaul of the main menu (modern style), quick match search (matchmaking), and the crosshair menu can only be reached through Play > player (or the `menu_crosshair` command).
- **"Quick play" button in the main menu** ✅ (first base of the matchmaking, `ServerBrowser.cpp` + `Main.cpp`): one click searches the Internet list (Xash master), waits 4 s for answers, then joins the best server. Criteria: password excluded, full or empty server excluded, known ping, classic maps only (`de_`, `cs_`, `as_`), modified modes excluded by words in the name (zombie, surf, bhop, deathrun, gungame, jail, csdm, hns…). Score: low ping + lively game (up to 16 players), penalty if almost full. Escape cancels; after 15 s without a result, a message offers the list. Tested twice on real public servers: the connection happens within seconds (the first pick was a "Zombie Escape" server, hence the filter added afterwards; the second was a 24/7 classic maps server).
- **Quick play limits**: relies on the public master and server names; no region or skill level; automatic file download (`cl_allowdownload 1`) stays active on public servers (to restrict: sounds/models from third-party servers); bots count as players.
- Testing: `Test_menu_principal.bat` (main menu); `Test_menu.bat` (opens the crosshair menu directly; the Video menu is in Configuration > Video).

### To do

| Feature | Approach | Where | Effort | Fairness |
|---|---|---|---|---|
| Crosshair: profiles, preview, share code | Serialize the `xhair_*` — codes and profiles ✅, preview in the menu in J3 | client + menu | S | Neutral |
| Outline, color on an ally target | Extend the drawing | `ammo.cpp` | S | Ally target: server option |
| Crosshair following recoil | Read the `punchangle` | client | S | **Advantage**: server, disabled in ranked |
| Viewmodel: FOV and X/Y/Z offset, presets | No equivalent variable found in the client; separate projection | `view.cpp`, engine rendering | M | Strict bounds |
| Viewmodel: check that the effects origin follows the weapon | Flash, shells, tracers | `events/` | S | Neutral |
| HUD: scale, color, opacity, position, safe zone | Anchoring system and profiles | `hud/` | M | Neutral |
| Radar: zoom, rotation, size, centering | Extend the radar; map views | `hud/radar.cpp` | M | Only show allowed data |
| Resolutions, ultrawide, black bars or stretched | Extended horizontal FOV on demand, anchored HUD | engine + client | M | Ultrawide: server rule 🌐 [existing debate](https://steamcommunity.com/app/10/discussions/0/4039227870121791931) |
| Interpolation and rates | "LAN / Fiber / Mobile" presets; modern defaults | menu + server | S | Server bounds |
| Hit prediction (CS2-like) | Immediate effects before confirmation ([principle](https://blast.tv/cs/news/damage-prediction-in-cs2) 🌐) | `events/` | M | Disabled by default: risk of false confirmations |
| Telemetry: FPS, ping, loss, choke | Compact panel — ✅ `cl_perfpanel` (choke included) | HUD | S | Neutral |

## 6. Interface, main menu and matchmaking

### Library choice 💡

| Option | Pros | Cons |
|---|---|---|
| **Extend `mainui_cpp`** | Already integrated, light, handles fonts and translations | Modern layouts are more laborious |
| RmlUi (HTML/CSS) | Polished rendering, themes | Rendering integration to write |
| Dear ImGui | Fast prototyping | "Debug tool" look |

Start with `mainui_cpp`; ImGui only for debugging; evaluate RmlUi on one screen before migrating.

### Screens
- [ ] Home: Play, Servers, Training (bots), Profile, Options, Quit
- [ ] Options: Game, Crosshair, Viewmodel, HUD/Radar, Video, Audio, Controls, Network; search; "Reset"
- [ ] Server browser: filters, favorites, history, real population
- [ ] Play: mode, maps, party, queue, estimated time, acceptance
- [ ] After the match: score, statistics, reporting

### Matchmaking (L)

```
Client/menu ── HTTPS + WebSocket ──> API (accounts, parties, queues, ranking)
                                       │
                                       └─> Orchestrator ──> Match server (container)
Match server ── signed results ──> API ──> Database
```

| Step | Content |
|---|---|
| MVP | Nickname/account, 5v5 queue, one region, fixed servers, connection token, competitive config |
| V2 | Parties, map veto, reconnection, abandon penalties |
| V3 | Ranking (Glicko-2 or equivalent), seasons, several regions |

- Identity: Steam login (OpenID) to be studied, or our own accounts. Personal data: GDPR, minimum collected.
- The client never sends a result; only the server does.
- Few players at first: single queue, gathering times, bots outside ranked.

## 7. In-game QoL

| Priority | Feature | Note |
|---|---|---|
| P1 | Quick buy menu, presets, rebuy | `buy_preset*` files exist ✅; check their state |
| P1 | Richer scoreboard (ally money, MVP, damage, ping) | Data filtered by the server |
| P1 | Damage summary at the end of the round | After death or the round only |
| P1 | Settings applied without restart, console with autocompletion | Audit what exists |
| P1 | Separate volumes, device choice, per-player mute | Don't change sound ranges |
| P2 | Communication wheel and team markers | Anti-spam limit; tactical effect to debate |
| P2 | Training: grenade trajectories, impacts, reset | Outside competitive |
| P2 | Spectator: dynamic panels, economy, utility | Anti-ghosting delay |
| P2 | Demo playback: timeline, pause, speed | |
| P3 | Personal statistics and history | Through the API |

**Dynamic panel protocol**: the server (module or plugin) emits versioned messages; the client displays them. Plan a maximum size, strict validation and ignoring unknown messages.

## 8. Graphics (light)

| Action | Approach | Effort |
|---|---|---|
| Native resolutions and refresh rates, borderless fullscreen | Audit the Video menu | S |
| MSAA, anisotropy, VSync, limiter in the menu | Existing variables ✅ | S |
| Sharp HUD, fonts and icons at high resolution | Vector fonts, original HD sprites | M |
| **Optional** HD texture pack | TGA replacements through `materials/`, `host_allow_materials 1` ✅ (`Documentation/hd-textures.md`) | L |
| Gamma correction, sharpness, colors | Subtle post-processing — gamma 2.2 + overbright defaults ✅ (J1) | M |

- HD packs must be made by us or under a clear license. An AI-upscaled version of Valve's textures remains a derivative work.
- Do not change player models, hitboxes, smoke opacity, flashes or the readability of dark areas without a server rule.

## 9. Player complaints and solutions

Collected from a one-off web search: **this is not an exhaustive study of 20 years**. The real frequency of each complaint remains to be measured.

| Complaint | Source | Solutions | Limit |
|---|---|---|---|
| Cheating (aimbot, wallhack, speedhack, fake lag) | 🌐 [overview](https://csdownload.net/the-most-common-cheats-in-counter-strike-1-6/) | Authoritative server; don't send invisible enemies (like [WHBlocker](https://github.com/AMXX4u/BasePack)); command checks; demos; reports and review | Open source client: no complete protection |
| Fake servers, redirects, fake players | 🌐 [Valve issue](https://github.com/ValveSoftware/halflife/issues/2064), [Steam forum](https://steamcommunity.com/app/10/discussions/0/4637113991126095890) | Our own directory with registration; verified population; confirmation before a redirect | Closed list to moderate |
| Slowhacking: config and commands changed by servers | 🌐 [description](https://csdownload.net/are-cs-1-6-servers-safe-exploring-the-security-landscape-of-a-classic-game/) | Whitelist of server commands, protected config, logging; audit Xash's existing filtering | Some mods depend on it |
| Hitboxes and hit registration | 🌐 [Steam thread](https://steamcommunity.com/app/10/discussions/0/1474221865195293036) | Server hitbox display tool; healthy network settings; fixes (like Hitbox Fixer) on identified servers | Fixing can change the feel: to decide |
| Widescreen badly adapted or unfair | 🌐 [Steam thread](https://steamcommunity.com/app/10/discussions/0/4039227870121791931) | 4:3 / stretched / wide choice, server rule | No consensus |
| Trapped downloads, fragmented versions | 🌐 [Xash warning](https://github.com/FWGS/xash3d-fwgs) | Single installer, signed builds, published hashes, automatic updates | Signing cost |
| Abusive admins, paid VIP advantages | 💡 | Official servers without paid advantages, public rules, moderation log | Human moderation |
| Skill gaps, smurfs, unbalanced teams | 💡 | Ranking, placement matches, balancing | Needs a large enough population |
| Abandons and toxic behavior | 💡 | Reconnection, penalties, mute, reporting | False positives |

To complete: a player survey and reading of issues and forums (English, Russian, Polish, Portuguese, French), counted by topic.

## 10. Roadmap

| Milestone | Content | Depends on | Effort |
|---|---|---|---|
| J0 | Foundations and measurement bench | | M |
| J1 | Crosshair, HUD, telemetry, video options | J0 | M |
| J2 | High-FPS physics | J0 | L |
| J3 | Main menu and options | J1 | M to L |
| J4 | Viewmodel, radar, ultrawide, QoL P1 | J1 | M |
| J5 | Matchmaking MVP and server security | J2, J3 | L |
| J6 | Closed beta among friends, then open | J5 | M |
| J7 | Graphics polish, QoL P2/P3 | J4 | ongoing |

**Recommended first iteration**: build, play against bots, add an FPS/ping panel, measure the jump height at 100 and 200 FPS. ✅ Done on 2026-11-26 (see Phase 0, Progress).

## 11. Risks

| Risk | Mitigation |
|---|---|
| Physics different from the original | Reference tests before any change |
| Drift from the upstream repositories | Small commits, upstream contributions, regular syncing |
| Request from Valve about the trademark or the content | Free, no redistributed asset, "not affiliated with Valve" notice, legal advice before a wide release |
| Cheating | Private scope at first |
| Not enough players | Community beta, events |
| Hosting cost | One region, on-demand servers |
| Project too broad | One milestone at a time |

## 12. Open questions

- Dedicated ecosystem or GoldSrc compatibility?
- Platforms: Windows only at first, or Linux too?
- Hosting budget?
- Solo or as a team, and what C++ level?
- Which reference is authoritative for the physics (current Steam build, 100 FPS rules)?

## Further references

- [CSRetro](https://benjarogit.github.io/csretro/components/client): an existing bundle of cs16-client, ReGameDLL and YaPB
- [CS2 settings](https://prosettings.net/guides/cs2-options): a reference list of options
- [Historical fix proposed for `msec`](https://github.com/ValveSoftware/halflife/issues/37)

## Development log

### Modern main menu (CS2 style)
- Fully custom menu in `Main.cpp`: dark background, navigation bar at the top (Play, Training, Crosshair, Settings, Profile, Console, minimize, quit), "PLAY" card on the left with a golden Quick play button, then Server browser, LAN, Create server, Change game. In game: Resume / Disconnect.
- Regenerated patch: `patches/mainui_cpp-mingw.patch`. Test DLL: `menu.dll.j3`.
- Tested: display, navigation (Crosshair click OK). Still to test: Quick play click, in-game state, quit/minimize.

### Unified Settings menu (CS2-like tab bar)
- The main menu only has Play and Settings. Training, Crosshair and Profile are Settings tabs.
- Settings = Controls, Audio, Video, Crosshair, Profile, Training pages with a common tab bar (Controls is the opening page) and a "< Back" button. Switching tabs applies the page you leave; Training is greyed out in game.
- Mechanism: `menus/ModernUI.h` (colors, widgets, `UI_ModernChrome(this, tab)` to call at the start of a page's `_Init`). Image buttons (OK, Done...) become flat buttons; files touched: Controls, AdvancedControls, Gamepad, Touch, Audio, Video, VideoOptions, VideoModes, PerfOptions, Crosshair, PlayerSetup, GameOptions.
- Patch: `patches/mainui_cpp-mingw.patch`. Remaining: sliders, checkboxes and lists still in the 1.6 style, dense Crosshair page, Training to test.

### Settings as scrolling pages (CS2 style)
- Tabs: Video, Audio, Game, Controls, Crosshair, Profile, Training. Settings opens on Video.
- Video, Audio and Game are each a single scrolling screen (`menus/SettingsList.h`): section titles, toggles, sliders and drop-down lists (renderer, window mode, resolution, FPS, MSAA, anisotropy...). Changes stay pending (golden bar) until "Apply changes"; "Discard changes" and "Reset defaults" at the bottom; leaving the page or switching tabs applies.
- Game groups the mouse (sensitivity, invert, filter), `cl_fixedtick`, downloads and network (rate, cmdrate, updaterate). No more Video options / Video modes / Performance / Adv. options sub-menus (files kept but unused).
- Main menu: Change game and LAN game removed (LAN stays reachable through the `menu_langame` console command). Hover help texts at the bottom of the screen are removed everywhere.
- To do: test Apply on resolution/window mode, add an automatic revert, put Controls (key list) and Profile in the same style, add a LAN tab to the Server browser.

### Menus: Controls, Crosshair, FPS, mouse
- Controls and Crosshair use the scrolling list style of Video/Audio/Game (Settings tabs, Reset/Discard/Apply buttons).
- Controls: each action has two key boxes; click then press a key to assign, Escape cancels, Delete/Backspace clears.
- Crosshair: settings on the left, live preview on the right, Copy/Paste share code buttons.
- Video: FPS limit now offers 100 (60/90/100/120/144/165/200/240/300/500/unlimited).
- Game: Raw input option (m_rawinput) in the mouse section.
- Touch and gamepad menus removed (files still compiled but unreachable).
- To do: automatic resolution revert, Profile page as a list, LAN tab in the server browser.
- The "Game options" (user.scr) are no longer in Profile: they are at the bottom of the Game tab, "Game options" section.

### Server browser and Create server (modern art direction)
- Same top bar as the other menus (page title + Back), no more banner or Done button.
- Server browser: table and Direct/Favorites/History tabs recolored (dark background, steel selection, yellow accent).
- Create server: a single page. Left: name, password, max players, then all the rules (formerly "Adv. Options", which disappears); right: map list (mouse wheel, double-click = start); yellow START SERVER button.
- New text line type in SettingsList (keyboard input, masked password).
- FriendlyText.h: translates script keys (#Cstrike_RadarType...) into readable labels (Radar style, Weapon hand: Left/Right...). Add a line to the table for a new text.

### Profile, resolution
- Profile: same list style (name, voice, spray) with a spray preview on the right and a color button; the spray choice is applied with Apply changes.
- Resolution / window mode: after Apply, a box asks whether to keep the settings; without an answer within 15 s, the old mode is restored automatically.
- Tests done: creating a server from Create server OK (settings.scr written), "leave the current game" prompt OK, automatic resolution revert OK.
- Remaining: LAN tab in the server browser, removal of the old menu files (touch, gamepad, etc.).

### LAN and cleanup
- Server browser: LAN tab next to History (list of local network servers; Favorite/Add server/protocol filter hidden on this tab).
- Code removed (unreachable from the menus): touch menus (4 files), button editor, file picker, gamepad, gyroscope, old Video options/modes/performance and Advanced controls menus. The patch contains these deletions.
- Remaining: modern HUD, scoreboard, buy menu, matchmaking.

### HUD and buy menu: 3 styles (Classic / Modern / Custom)
- Settings > Video > Interface > "HUD style": Classic = original CS 1.6 HUD, unchanged. Modern = same CS 1.6 sprites/digits but on dark translucent panels with an orange accent line on the left, soft white digits, reduced idle dimming. Custom = same panels, colors and opacity of your choice.
- Custom options: "HUD color" (digit color, cvar hud_color), "accent color" (line, cvar hud_accent), "panel opacity" (cvar hud_panel, 0-100). "HUD opacity" (hud_alpha) and "safe zone" apply to all 3 styles.
- Code: cvars hud_style / hud_accent / hud_panel (hud.cpp), CHud::DrawHudPanel (hud_redraw.cpp), called by health, battery, ammo, money, timer. ScaleColors softens the dimming outside Classic (draw_util.h).
- Settings > Game > "Buy menu style": Classic / Modern / Custom. Classic = numbered text menus (_vgui_menus 0), Modern = paged buy menus (1), Custom = a new single-page buy menu (2, seen as a VGUI menu by the game). The 3 settings (HUD and buy menu) are independent.
- Custom buy menu (BuyMenu.cpp, CClientCustomBuyMenu): categories on the left (1-8, 0 = cancel), the category's weapons in the center filtered by T/CT team, preview + price + origin on the right, Auto-buy / Re-buy at the bottom. Digits: category then weapon, 0 goes back. "Auto buy ammo" is respected.
- Tested in game (cs_italy): Modern HUD, Custom menu, purchase sent to the server ("insufficient funds" message with $800).
- Patches updated: patches/cs16-client-mingw.patch and patches/mainui_cpp-mingw.patch.
- Remaining: modern scoreboard, matchmaking.

### HUD: alive player counts and bomb
- The accent line on the left of the HUD elements is removed (and the "accent color" option).
- On each side of the timer: number of alive players, red (T) on the left, blue (CT) on the right (no more silhouettes). Valid in all 3 HUD styles.
- Bomb planted: the timer is replaced by a blinking C4 icon (the timer stays drawn and goes back to normal mode on the next round).
- Code: hud/timer.cpp (DrawAliveCounts, DrawBombIcon), hud/radar.cpp (BombDrop message -> m_Timer.m_bBombPlanted).
- To check in game: counts and bomb blinking.

### Buy menu: Steam VGUI-like behavior
- Mouse cursor and clicks as before (the menu keeps "menu" input), but keys bound to a +xxx command (+forward, +moveleft, +duck, +jump...) are forwarded to the game by the window (CClientWindow::ForwardKeyToGame, ClientWindow.h): you can move with the menu open, the view stays frozen. Digits, Escape, Enter and the mouse stay with the menu.
- No opening/closing/transition animation on these menus (CMenuBaseWindow::m_bInstant).
- Keys are no longer reset when a buy menu opens/closes (g_bClientKeepInput, udll_int.cpp).
- Not tested in game at the time: if the player doesn't move, the engine ignores keys in menu mode before they reach the window; it would then have to go through the client.

### Automatic ammo purchase
- Disabled by default (cvar ui_cs_autofill = 0). Setting in Settings > Game > Gameplay: "Auto-buy ammo with weapons" (valid for the Modern and Custom buy menus). The test config.cfg was reset to 0.

- The Training tab is removed from the Settings bar (MM_HasTraining returns false in ModernUI.h).

### "Custom" style of in-game screens (Buy menu style = Custom, _vgui_menus 2)
- In-game menu windows: flat dark panel, title bar with a golden line, uppercase title (CClientWindow::Draw). Buttons as dark rows with the key in a small badge, golden hover (CClientButton, ClientWindow.cpp). Yellow texts and outlines turned light grey (CClientWindow::ApplySkin, reapplied on every opening: switching styles works without restarting).
- Team choice: two large T (red) / CT (blue) cards with an image, then Auto / Spectator, VIP / Cancel, map description at the bottom.
- Class choice: one card per skin (image + name, team color), description below, no more 3D preview.
- Custom buy menu: same style; the sub-menus requested by the game (buy pistol, etc.) open the Custom menu on the right category.
- Scoreboard (client, hud/scoreboard.cpp, DrawScoreboardCustom): server + map header with a golden line, CT block then T block (colored band, round score in big digits, alive / players, average ping), sorted players, alternating rows, local player's row highlighted, dead players greyed out, money in green, BOT, spectators on one line at the bottom.
- Classic and Modern are unchanged.
- Tested in game (de_dust2 with 9 bots): team and class cards, buy menu (prices to the right of the weapons, preview + origin), moving with the menu open, Escape closes the buy menu, full scoreboard (height computed from the number of players, centered), planted bomb icon. Lancer_bots_dust2.bat also applies menu.dll.j3.
- Test note: with the automation tool on an AZERTY keyboard, digits arrive as characters and are not received; real keys work (letters do arrive as keys).

### "Tactical Classic" theme (design feedback, 2026-11-27)
- Palette centralized in menus/ModernUI.h (MM_*): background #0B1119, panel #151F2A, surface #25313D, orange #E5A32B (actions and selection only), CT #477FAF, T #A54A43, green #77C68A, red #D96B61, text #E7EBEF / #B8C2CE / disabled #778492, separators #303C48, borders #465463. States: hover #2D3C4B, selection #36495A + orange line on the left, disabled greyed out.
- Settings: section titles in orange, separators, toggles and sliders (3 px track, 12x12 handle) in the theme colors, keys in "capsules" with a border and short names (LEFT, RIGHT, WHEEL DOWN...). Server browser: colored ping (green < 50 ms, yellow < 100, red above), selection #36495A.
- In-game windows (Custom): panel #101820, title bar #151F2A + orange line. Team choice: T/CT colored cards. Class choice: orange selection.
- Custom buy menu: columns categories 210 / weapons 350 / preview 248 px, active category highlighted, price in green if affordable, in red with a greyed row otherwise (money read from cscl_currentmoney), money shown in the title bar.
- Custom scoreboard: theme colors, 30 px rows (768 reference), alternating rows #131D27 / #192430, local player #2A3541 + orange line, 2 px team separator, colored ping.
- HUD: Modern panels #0B1119 at 65%; new Custom setting "color saturation" (cvar hud_saturation, 0-100%) to soften a bright color.
- Not done (engine constraints): dark outline on HUD digits (additive sprites), Roboto Condensed font (not included), HUD preview in the settings.
- Captures.bat: test game with bots, F7 = screenshot (also works with the buy or team menu open), F6 = show/hide the scoreboard. Screenshots in game\cstrike\scrshots.

### Bots in Create server
- New "Bots" section: number of bots (0-31), difficulty (Newbie to Expert), count rule (fixed / fill up to N players / N bots per human), bot team, weapon buying, knife only, bot chat.
- Values kept in ui_bot_* cvars (saved) and copied into the YaPB cvars (yb_quota, yb_difficulty...) when the server starts.
- The matching lines of game/cstrike/addons/yapb/conf/yapb.cfg (and conf/yapb.cfg) are commented out so they no longer overwrite these settings when the map loads.
- Jouer.bat now loads YaPB (-dll dlls/yapb.dll), otherwise bots aren't available.
- Tested: 4 bots requested, 4 bots in game (de_aztec).
- To do: reduce the menu font sizes (judged a bit big).

- Scoreboard (Classic and Custom): the Bomb label is only shown to Terrorists (and spectators), D. Kit only to CTs (and spectators). Tested as CT: the T's Bomb is no longer visible.

### J3 done (2026-11-27)
- Smaller menu fonts (font/FontRenderer.h: normal 22, small 18, smaller 15, large 36; before 26/20/16/40). The size passed to UI_DrawString is only used for placement: the fonts themselves must be changed.
- Freely typed HUD color: "Custom: exact color (R G B)" line (hud_color), in addition to the predefined colors.
- Keys: reassigning a key already in use removes it from the other action, and the list updates (already in place, checked).

### J4 — game comfort (2026-11-27)
- Weapon (Settings > Video > Weapon view): Classic / Desktop / Couch / Custom presets, weapon FOV (viewmodel_fov, 0 = classic, 50-110), X/Y/Z offsets (viewmodel_offset_x/y/z, ±3). The offset is applied by the client (view.cpp), the weapon FOV by the engine (ref_gl, gl_studio.c: separate projection for the weapon only, the world doesn't change). Tested: Desktop brings the weapon closer to the bottom right.
- Radar (Settings > Video > Interface): zoom 0.5 to 2 (hud_radar_zoom) and "Radar turns with the view" (hud_radar_rotate; disabled = north up, with a white line showing the view direction). Tested.
- Ultrawide: the engine already computes the extended horizontal FOV (Hor+) from a 4:3 FOV; the HUD is anchored to the edges and "HUD safe zone" brings it closer to the center. Nothing to add.
- ref_gl.dll is now also built and deployed: the .bat files apply ref_gl.dll.new. Engine patch updated (patches/xash3d-fwgs-mingw.patch).
- Not done: end-of-round damage summary (the client doesn't know the damage dealt; it needs a server message, so a modified mp.dll/ReGameDLL), radar size (fixed-size sprite).

### Steam CS 1.6 servers (2026-11-28)
The game joins Steam's Counter-Strike 1.6 servers (GoldSrc protocol 48) with a **real Steam ticket**: Steam must be running, signed in to an account that owns the game. No emulated ticket is ever sent.
- **Steam broker** (`tools/steam-broker/steam-broker.c`, binary `game/steam-broker.exe` + `game/steam_api64.dll` from the Steamworks SDK): a Windows implementation of [Xash3D FWGS's broker protocol](https://github.com/FWGS/xash3d-fwgs/blob/master/Documentation/extensions/steam-broker.md). The official FWGS/steam-broker (Rust) only runs on Linux. This one is in C, windowless, restarts after each game session (Steamworks can't be reinitialized in the same process) and stops when `xash3d.exe` closes. Log: `game/steam-broker.log`.
  Build: `x86_64-w64-mingw32-gcc -O2 -mwindows -static -o steam-broker.exe steam-broker.c -lws2_32`.
- **Jouer.bat** (development) starts Steam if it is closed, then the broker, then the game.
- **Engine** (xash3d patch):
  - `cl_ticket_generator` is `steam` by default, instead of `revemu2013` (emulator);
  - if the broker or Steam doesn't answer, or if Steam refuses the ticket, a message is shown instead of a silent connection;
  - the Steam master `hl2master.steampowered.com:27011` is added by default, and its answer is read page by page (20 pages at most, about 4,600 servers);
  - the engine answers the A2S_INFO challenge that Steam servers require, so they do show up in the list.
- **Server browser**: the protocol filter (bottom right) offers `Xash3D` / `Steam` / `All`. Console: `connect ip:port gs`.
- Tested on 2026-11-28 on "OLD SCHOOL CS #Season4" (5.196.165.2:27015, VAC): 206-byte ticket, game as a spectator, clean disconnection.
- Good to know:
  - `cl_advertise_engine_in_name` is 0 by default in our client: the nickname is no longer prefixed with `[Xash3D]` on Steam servers. FWGS uses 1 by default; it can be set back to 1 in the console.
  - FWGS reports that some servers treat Xash3D clients as "fake clients" and kick them.

### J5 — Matchmaking, step 1: hidden lobby and host election (2026-11-28) ✅
Principle: searching players meet in an **invisible Steam lobby**, publish their **Steam network location** (a fingerprint computed by Valve's relay network) and, when the lobby is full, the owner computes the grid of estimated pings between all players, without them exchanging a single packet. It picks the host whose worst ping to the others is the lowest, provided it stays under `mm_maxping`.
- **To avoid a full lobby getting stuck**, you only join a lobby if your estimated ping to its owner is under `mm_maxping`: the owner is therefore always a valid host. If an owner leaves, the new one publishes its location.
- **AppID**: Valve refuses lobby creation under Counter-Strike's AppID 10 (error 15, AccessDenied). Since a Steam process can only have one AppID, the broker (AppID 10, CS server tickets) starts a **helper process** `steam-broker.exe --mm-helper` during the search, and talks to it through stdin and stdout.
  - This process uses **AppID 480 (Spacewar)**, Steamworks' public test app, usable by any Steam account.
  - AppID 70 (Half-Life) also worked, but requires owning Half-Life, which not every CS 1.6 player does (the case of a tester).
  - `STEAM_BROKER_MM_APPID` changes the AppID.
  - Spacewar is meant for testing: during the search, Steam shows "Spacewar" as the game being played. For a public release, we'll need either our own Steam AppID or a small lobby server of our own (Steam network locations remain usable).
- **Console**:
  - `mm_find` starts the search, `mm_cancel` cancels it;
  - `mm_status` (read-only) is `idle`, `searching <players> <size> <ping to the owner>`, `found …` or `error …`;
  - `mm_size` (10), `mm_maxping` (50) and `mm_map` (de_dust2) configure the match.
  When the match is found, the host automatically runs `maxplayers <size>` then `map <mm_map>`. The others get a message, until step 3.
- **Broker protocol** (cstest extension): `sb_mm_find <version> <size> <maxping>` and `sb_mm_cancel` go from the game to the broker; `sb_mm\n<status line>` frames go from the broker to the game.
- **Tested on a single PC**: network location ready in 1 to 4 s, lobby created, "1/2" wait with `mm_size 2`, cancel leaves the lobby, a 1-player match starts de_dust2 on the host. `Test_mm.bat` starts the game with the console; `exec mmone`, `exec mmtwo` and `exec mmten` set the size.
- **Remaining**:
  - test with several players (2 PCs or a friend);
  - step 3, the SDR relay so that others can join the host;
  - step 4, the "Find match" button in the menu;
  - step 5, players and the host leaving.

### Test pack for a friend (2026-11-28)
`dist/cstest-ami.zip` (29 MB, not in git) contains only our files, laid out in `overlay/` like the game folder: engine, renderer, client, menu, YaPB bots, broker and `steam_api64.dll`. No Valve file is included, not even `mp.dll`.
- `Installer.bat` finds the friend's Steam Half-Life (Steam registry, otherwise a path pasted by hand), copies it to `game/` with robocopy, then puts `overlay/` on top.
- `Test_mm.bat` starts the game with the console; `exec mmami` starts a 2-player search with a 150 ms maximum.
- `LISEZMOI.txt` describes the steps; the friend then sends back `game\steam-broker.log`.
(Replaced by the CS:OPS launcher in J6.)

### J5 — Matchmaking, step 3: Steam relay (SDR) (2026-11-28)
The two-player test of step 1 succeeded: estimated ping of 6 ms, host elected, map started on the host. Step 3 routes the game traffic through **Steam's relay network**, via SteamNetworkingMessages in the helper process (AppID 480). No port needs to be opened and IPs stay hidden.
- **Player side**: the helper opens a local UDP port `127.0.0.1:<port>`. It waits for the host to set `ready=1` in the lobby data, then sends the line `relay 127.0.0.1:<port>` to the game; the game then runs `connect` to this address. Packets go to the host on channel 0, unreliable, without batching and with automatic session reconnection.
- **Host side**: as soon as the local server is active (`SV_Active` and client `ca_active`), the game sends `sb_mm_serve <hostport>`. Each remote player gets its own local UDP port to `127.0.0.1:<hostport>`, so the server sees one address per player. Sessions are only accepted for lobby members.
- **Engine** (xash3d patch):
  - `NET_IsLoopbackIP` exempts 127.0.0.0/8 from the rate limit and from `sv_connect_max_per_ip`, since all relayed players arrive from 127.0.0.1;
  - the server first looks for the client whose IP **and** port match, before falling back to an IP-only comparison.
- The broker log shows the relayed volume and the number of players every 30 s.
- **1st two-player test (2026-11-28, 5 pm)**: the players found each other, but no packet went through (player side, 115 bytes sent and 0 received). The session request reached the host before it had enabled session acceptance, and was never accepted. Fixes:
  - the session request callback is installed as soon as the helper starts;
  - the host sends a "hello" packet (channel 1) to every member at `serve` time, which opens the session on its side;
  - the player sends a hello every 2 s until it receives a packet from the host;
  - Steam Networking diagnostic output (`steamnet[...]`), `SendMessageToUser` errors and session failures go to `steam-broker.log`.
- **2nd two-player test**: the relay works, the player joins the host's server. When choosing a team, the tester got `Host_Error: draw stack overflow`. This menu bug had nothing to do with the relay. The 3D model preview (class choice screen, non-Custom menu style) called `ClearScene`, which pushes a scene, then skipped `RenderScene`, which pops it, when the model wasn't loaded ("No preview"). The stack (2 slots) overflowed on the next frame. Fixes:
  - `PlayerModelView.cpp` (mainui) only calls `ClearScene` right before `RenderScene`;
  - `cl_gameui.c` (engine) never pushes twice and always pops, even if rendering is skipped.
  Checked in classic style (`_vgui_menus 1`): team choice, "No preview", class choice, entering the game, no error.
- **3rd two-player test**: the match is played. When both searches start at the same moment, each finds nothing, opens its own lobby and waits alone; `exec mmami` had to be run again. Fix: as long as it is alone in its lobby, the player searches again every 5 s. The owner publishes the lobby's player count (`n` data). The player joins another compatible lobby (same version, ping to its owner under `mm_maxping`) if it already has several players. Between two single-player lobbies, the one whose lobby has the higher id moves, so that the two don't swap and miss each other again. If joining fails, it reopens a lobby.

### J5 — Matchmaking, step 4: RANKED interface, confirmation, locked rules, versions, profile (2026-11-28)
- **RANKED tab** (top bar, between PLAY and SETTINGS; `menus/Ranked.cpp`):
  - main **FIND MATCH** button, which becomes **CANCEL SEARCH** during the search;
  - MATCHMAKING panel: timer, players found out of `mm_size`, ping to the lobby, settings;
  - RULES panel; PROFILE panel (rank, ELO, matches, win rate, W/L/D, K/D, abandons);
  - LAST MATCHES table (last 10: date, map, result, score, K/D, ELO change).
  A "SEARCHING 3/10 01:12", "MATCH READY" or "IN RANKED MATCH" badge is shown in the top bar on every page.
- **Confirmation (20 s)**: when the lobby is full, its owner opens a confirmation round (`phase=confirm`, random id) and the lobby no longer accepts anyone. During this round:
  - every player sees the MATCH FOUND screen (one box per player, time bar, ACCEPT / DECLINE); it is opened automatically, even in game, with a sound (`buttons/bell1.wav`);
  - when everyone has accepted, the host is elected as before;
  - a decline or no answer leaves the search; the others go back to searching in the same lobby;
  - if the owner leaves during the round, the new owner starts a new round.
  Commands: `mm_accept`, `mm_decline`. Broker protocol: `sb_mm_accept` / `sb_mm_decline` and the status line `confirm <s> <accepted> <players> <me>`.
- **Ranked match config**: `cstrike/mm_server.cfg` (source in `tools/ranked/`), run by the host before the map:
  - MR12 (first to 13 rounds, 24 at most; MR15 originally), $800 start money, 15 s freeze time, 1 min 45 rounds, C4 at 35 s;
  - friendly fire enabled, no spectators or bots, `sv_cheats 0`, camera limited to the team.
- **Host lock** (`Cmd_RankedBlocked`, engine): as soon as the ranked server runs, the host's console and configs can no longer change server settings (`FCVAR_SERVER`, `mp_*`, `sv_*`, `yb_*`, `pausable`…) or run admin commands (`map`, `changelevel`, `restart`, `kick`, bans, `pause`, `rcon`, `meta`, `amx_*`, bots). Reading a value is still possible. Tested: `mp_startmoney 16000`, `sv_cheats 1` and `map de_aztec` are refused, and `mp_startmoney` stays at 800. It's a safeguard: a host who modifies their binaries can bypass it (strong protection = dedicated servers).
- **Version check**: the broker computes the CRC32 of `xash.dll`, `client.dll`, `mp.dll`, `mm_server.cfg` and `maps/de_dust2.bsp` and adds it to the lobby key (`cstest1-xxxxxxxx`). Only identical installations meet, so a host necessarily has the right files. The CRCs are written to `steam-broker.log`.
- **Profile and history** (`cl_dll/ranked.cpp`):
  - when `mm_inmatch` is 1 (set by the engine during a ranked match), the client keeps a snapshot in `cstrike/ranked/current.txt`;
  - at the intermission (end of the match), it adds the result to `cstrike/ranked/history.txt` (50 lines kept);
  - leaving before the end counts as an **abandon** (loss, −5 more), recorded on exit (`ranked_flush` command run by the engine) or on the next launch;
  - **local** ELO: starts at 1000, ±16 depending on the result, ±5 depending on the round difference, 5 placement matches;
  - ranks: Bronze < 900, Silver, Gold, Platinum, Diamond (I, II, III), then Elite from 1300;
  - this ELO remains a progress indicator: a ranking server would be needed for it to be authoritative.
- **Tested on the developer's PC** (`mm_size 1`): button, badge, confirmation screen, ACCEPT, election, map with the ranked rules (Spectate option absent), lock, abandon recorded and displayed, rank "UNRANKED 1/5".
- **Remaining at the time**: automatic 5v5 team assignment (each player still chose), warmup and match start when the 10 players are in, host leaving, ELO-based matchmaking, a 10-player test.

### J5 — Matchmaking, step 5: maps, signed ELO, teams, warmup, ELO-based search (2026-11-28)
- **Maps**: the MAPS panel replaces RULES in the RANKED tab. It offers checkboxes for the official competitive pool present in CS 1.6: de_dust2, de_inferno, de_nuke, de_train, de_cbble, de_aztec. The selection is saved in `mm_maps`, at least one map is mandatory, and it is frozen during the search.
  - The engine sends a bit mask to the broker; each player publishes it in the lobby.
  - The owner publishes the intersection of the masks, and you only enter a lobby that shares at least one map with you.
  - At the election, the map is drawn at random among the common maps, then sent in the line `found <host> <ping> <me> <map> <name>`.
  - The 6 maps and `mm_warmup.cfg` are part of the version fingerprint.
- **Signed ELO** (`cl_dll/ranked_sig.h`, identical copy in the menu and the broker):
  - each line of `history.txt` (v2 format: `v2|seq|…|elo before|elo after|signature`) is signed with HMAC-SHA256; the key is rebuilt from constants scattered in the binaries;
  - the sequence number and the ELO continuity (before = after of the previous match) are checked;
  - a modified line invalidates everything after it: the menu shows "edited history ignored" and the broker ignores these lines;
  - tested: an ELO set to 2500 by hand is rejected and the ELO goes back to 1000;
  - **the broker computes the ELO itself from the signed history**, the value sent by the game (`mm_elo`) is only informative;
  - a modified abandon snapshot becomes an abandon without stats.
  Limits: this protection makes editing the file useless, but someone who disassembles the binary can find the key, and deleting the last lines (going back in time) can't be detected locally. The complete solution is a ranking server (ELO per SteamID, results reported by the host and confirmed by the players).
- **ELO-based search**: each player publishes their ELO and the owner publishes the lobby's average. You join a lobby if the gap stays within a window of **150 points, widened by 50 every 20 s** of waiting, up to 1000.
- **Automatic teams**:
  - at the election, players are sorted by ELO and split in a snake pattern (A B B A A B B A A B); the side starting as T is drawn at random; the result is published in the lobby's `teams` data;
  - the host's broker maps each relayed player to its local address and sends `assign 127.0.0.1:<port> <team>`, or `assign self <team>` for the host itself;
  - `sv_ranked.c` (engine) enforces `jointeam N` on the server side, then the automatic class selection (`joinclass 5`);
  - during a ranked match, `jointeam` and `chooseteam` are refused ("Teams are set by the matchmaking");
  - the client no longer shows the team and class menus when `mm_inmatch` is 1.
- **Warmup**: the host runs `mm_server.cfg`, then `mm_warmup.cfg` ($16,000, permanent buying, no freeze time or friendly fire). A message shows the number of ready players every 20 s. When all expected players are in their team, or after 3 minutes with at least 2 players, the engine reapplies `mm_server.cfg`, runs `sv_restart 3` and announces "the match is LIVE".
- **Leaving a ranked match**: the abandon is recorded (`ranked_flush`), the game leaves the lobby, cuts the relay and the state goes back to READY.
- **Tested solo**:
  - map drawn between Nuke and Train → de_train;
  - T team enforced without a menu, warmup then LIVE, `chooseteam` refused;
  - signed and chained abandons (979 then 958), ELO 979 read back by the broker.

### J5 — Matchmaking, step 6: reconnection, host loss, host trust (2026-11-28)
- **Reconnection (5 min)** for a player who isn't hosting:
  - on "match found", the broker writes `cstrike/ranked/active_match.txt`, signed: lobby, host, map, teams, deadline and heartbeat;
  - if the player leaves the game (on purpose, through a lost connection, or by closing the game or the PC), a 300 s window opens; for a closed game, it starts from the last heartbeat (refreshed every 30 s in game, +30 s margin);
  - the RANKED tab shows **RECONNECT** with the remaining time (button, panel, badge); `mm_reconnect` restarts the helper if needed and contacts the host directly through the relay, without going through the lobby again;
  - the host accepts the players of the match list even if they left the lobby; a returning player gets the same local port, hence the same address, and their team is reapplied (new client id);
  - at the deadline, the broker sends `abandon` and the client records the abandon from the snapshot; a search is refused while a match is in progress or waiting for a reconnection;
  - the abandon is no longer recorded automatically on exit or on startup: the broker decides.
- **Host loss (collective check)**:
  - the engine spots a disconnection coming from the server (`svc_disconnect` or timeout) during a ranked match;
  - the helper, which stayed in the lobby during the whole match, then publishes `lost=1`;
  - if the host has left the lobby, or if the majority of the other players also lost the server (at least 2), it's the **host's fault**; otherwise, after 15 s, it's our own connection and the reconnection window applies;
  - when the host is at fault, the match is **cancelled** for the players: an `X` line (CANCELLED), outside the statistics, with no penalty, and **+3 ELO** only for the host's opposing team. The host's teammates therefore gain nothing from a voluntary host departure.
- **A host who leaves before the end** takes a normal abandon (−21).
- **Normal end**: the client reports the end at the intermission (`mm_matchdone`), the host closes its server 10 s later, and nobody is penalized.
- **Host trust** (`cstrike/ranked/hosts.txt`, signed, kept by each **witness**, never by the host itself):
  - **+10 ms** per broken match, **−5 ms** per match hosted to the end;
  - during the search, each player publishes what they know about the lobby members (`rep` data);
  - at the election, the penalty used for a candidate is the highest reported; it only breaks ties between candidates under the ping limit;
  - from 30 ms (3 unredeemed incidents), the candidate only becomes host if there is nobody else.
- **Tested solo**, with signed match files made for the occasion:
  - RECONNECT with a countdown, then an abandon at the deadline (snapshot stats reused);
  - `ranked_void` → CANCELLED +0, outside the statistics;
  - game closed during a match for more than 5 min → abandon right at startup.
  To validate with two players: real reconnection, collective check, and host trust.
- **MR12 format (2026-11-28)**: `mm_server.cfg` switches to `mp_maxrounds 24` and `mp_winlimit 13` (first to 13). The MATCHMAKING panel shows "MR12". The config is part of the version fingerprint, so both players must have the same one.

### J5 — Matchmaking, step 7: RANKED sub-menus and parties (2026-11-28)
- **Tabs in RANKED**: MATCHMAKING (search button, status, maps, PARTY panel), PROFILE (rank, ELO, 10 statistics, recent form, ELO bars of the last matches) and HISTORY (last 10 matches: date, map, side, result, score, K/D, ELO, change). The ranking stays stored locally (signed history).
- **Party** through an invisible Steam lobby (AppID 480, Spacewar, 5 slots):
  - the broker's helper starts as soon as the RANKED page opens (`mm_presence`) and stays running; it publishes the Steam presence `cstest`;
  - the FRIENDS IN GAME list shows online Steam friends who have the game open; INVITE creates the party if needed and marks the invite in the lobby (`inv_<steamid>`);
  - the invited player gets it within 4 s (sound, "PARTY INVITE" badge in the top bar, JOIN / IGNORE banner in the panel);
  - the leader starts the search with their maps and settings and the party's average ELO; members automatically follow the leader into the match lobby; the leader cancels for the whole party;
  - at the election, the members of a party are put in the same team (parties placed first in the team with the lower ELO total, then the solo players).
- Console commands: `mm_presence`, `mm_party_invite <steamid64>`, `mm_party_accept`, `mm_party_decline`, `mm_party_leave`; read-only cvars `mm_party`, `mm_friends`, `mm_invite`.
- Tested solo: tabs, PARTY panel, search then cancel (the helper stays running). Inviting between two accounts remains to be tested.

### J6 — Beta: CS:OPS launcher and automatic updates (2026-11-28)
The `CSOPS.exe` launcher ("Counter-Strike: ONE POINT SIX") (source: `tools/launcher/launcher.c`, C/Win32 without dependencies) replaces `Installer.bat` and `Jouer.bat` for players:
- **Installation**: finds the Steam Half-Life (Steam registry + `libraryfolders.vdf`, otherwise the player picks the folder) and copies it to `game\` next to the launcher; the Steam folder is never modified. Tested: 4.2 GB copied in 28 s.
- **Updates**: reads a manifest (default URL built in, or `update_url=` in `launcher.cfg`), compares the SHA-256 of every client file and only downloads what changed; each file is checked before it replaces the old one (download as `.dl`, then replace). A deleted or damaged file is repaired on the next launch. If the game is open, it asks to close it.
- **Self-update**: the launcher replaces itself (`CSOPS.exe.old`) and restarts. Tested: 1.0.0 → 1.0.1; current version 1.3.0 (English interface, Discord button).
- **PLAY**: starts Steam if needed, the broker and the game (`-log`), then closes.
- **Join our Discord**: opens the community server (https://discord.gg/crHBr2Bgfw).
- **Bug report logs**: creates `csops-logs-<date>.zip` on the desktop (launcher.log, steam-broker.log, engine.log, ranked files, Windows/version info) and opens it in Explorer.
- **Rules**: beta rules (fair play, MR12 format, maps, confirmation, party, reconnection and abandons, signed local ranking).
- **What's new**: the manifest's `note` lines are shown in the launcher.

Publishing a version (`tools/release/make_release.py`, file list in `tools/release/files.txt`, only our files, no Valve file):
```
python3 tools/release/make_release.py --game game --out release --version 0.6.6 --notes tools/release/notes.txt --launcher tools/launcher/CSOPS.exe
python3 tools/release/verify_release.py release   # every file must match the manifest before the push
```
The `release/` folder (manifest.txt, files/, CSOPS.exe, ~60 MB) is what gets published. It lives in this public repository: the launcher reads `https://raw.githubusercontent.com/supakops/cs-ops/main/release/manifest.txt`. Publishing an update = regenerating `release/`, then `git commit` + `git push`. The repository only contains our sources, patches, tools and `release/`; `game/` stays ignored. `launcher.cfg` can still point elsewhere (local folder, another server). The launcher is also offered in the GitHub Releases.

Tested online (2026-11-28): two files removed from an installation were downloaded again from this repository, checked, and the launcher reported "Ready to play".

**ELO signing key not published**: in this repository, `tools/steam-broker/ranked_sig.h` and the copies in `patches/` contain a dummy key (`PUBLIC PLACEHOLDER`). The real key stays with the maintainer and in the compiled DLLs. To build a compatible version, replace the two arrays `a` and `b` of `rsig_key` with the private values.

### Scoreboard on busy servers (2026-11-28)
- **Custom scoreboard** (`hud/scoreboard.cpp`): the row height starts at the comfortable size and shrinks (down to the text height) together with the header, the team bands and the gaps, so that both teams always fit on screen.
- When even the tightest rows can't fit (e.g. 32 players at 720p), the panel widens and **CT and T are drawn side by side**, each half with its own column titles.
- **Classic scoreboard**: the row spacing adapts the same way (15 px, tighter when many players are listed).
- Fix: the status column (Dead / Bomb / Defuse kit / VIP) was sized from the raw `#Cstrike_DEFUSE_KIT` key instead of the translated text, which left no room for names on narrow tables.
- Tested at 1280×720 with 31 bots: all 15 CT and 16 T visible. `Test_scoreboard.bat` (development) starts that test (F6 = scoreboard).
- Shipped in release 0.6.5.

### Release fix 0.6.6 (2026-11-28)
- 0.6.5 failed to install on a tester's PC: `cstrike/addons/yapb/data/train/de_dust2.prc` didn't match its manifest fingerprint. These YaPB training files are rewritten by the game while bots play; the manifest had been regenerated after a bot test, but only `client.dll` had been sent to the repository.
- The bots' training data (`data/train/`) is no longer published (YaPB rebuilds it, and it must not overwrite each player's learning).
- The whole `release/` folder is now published at once, and `tools/release/verify_release.py` checks every file against the manifest before the push.
