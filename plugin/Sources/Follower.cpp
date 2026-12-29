// Stars Deluxe: following Pokémon, first a research probe.
//
// Our own build. It drives the game's own scripted battle-model loader
// (Field::FieldScript::ScriptTrialModel, the object behind the BtlPokeMdl* script natives) from
// the game thread: Load a species into a slot, tick its loader, show it, and read where it is.
// Addresses: Ultra Sun v1.2 code.bin.
#include "Follower.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <cstdarg>
#include <algorithm>

#include <3ds.h>
#include <CTRPluginFramework.hpp>

#include "Where.hpp"
#include "Party.hpp"

// Refuse a model load whose heap can't come out of its parent (else the game
// waits on it forever). 0: load as before.
#ifndef SD_FOLLOWER_HEAP_GUARD
#define SD_FOLLOWER_HEAP_GUARD 1
#endif
#include "SpeciesHeight.hpp"
#include "Buttons.hpp"
#include "CutsceneSkip.hpp"
#include "Screens/FestivalPlaza.hpp"
#include "FollowerRules.hpp"
#include "Encounters.hpp"
#include "QuickSave.hpp"

namespace OneScreen
{
    using namespace CTRPluginFramework;

    namespace
    {
        // Profiling ("follow prof"): system ticks spent per part, per game frame.
        struct ProfAcc { u64 t; u32 n; };
        ProfAcc s_prof[9] = {};
        struct ProfScope { u32 k; u64 t0; ProfScope(u32 kk) : k(kk), t0(svcGetSystemTick()) {} ~ProfScope() { s_prof[k].t += svcGetSystemTick() - t0; s_prof[k].n++; } };

        // FieldScriptSystem (GetInstance's pointer) +0x34: the ScriptTrialModel. Its update
        // (0x38D44C) runs from the script system's per-script update (0x38FCD8), so with no
        // script running we tick it ourselves. +0x14 the loader state (0 idle), +0x15 system
        // ready, +0x48 the slot being loaded; slot k at +k*0x18: +0x18 file (arc 0xA9), +0x1C
        // species, +0x20 a script value, +0x24 the file's buffer, +0x28 the model object.
        const u32 ScriptSystemPtr = 0x6713DC, SysTrial = 0x34;
        const u32 TrialState = 0x14, TrialSlots = 0x18, SlotSize = 0x18, SlotModel = 0x28 - 0x18;
        const u32 FnLoad = 0x38D388, FnUpdate = 0x38D44C, FnDisp = 0x38D324, FnDel = 0x38D2E8, FnUnLoad = 0x38D404;
        const u32 FnPlayAnim = 0x38D9B4, FnShadow = 0x38D288;

        bool Readable(u32 a, u32 n = 4) { return a >= 0x100000 && a + n < 0x40000000 && Process::CheckAddress(a, MEMPERM_READ) && (a >> 12 == (a + n - 1) >> 12 || Process::CheckAddress(a + n - 1, MEMPERM_READ)); }   // one page: one question
        u32 Read32(u32 a) { u32 v = 0; if (Readable(a)) std::memcpy(&v, (const void *)a, 4); return v; }

        enum class Op { None, Load, Disp, Hide, Del, UnLoad, Anim, Shadow, Place, Heaps };
        // gfl2::heap::Manager's table (GetHeapByHeapId 0x107374 reads it): +0 entries {heap, flags}
        // (bit 0 in use), +4 their count. Heap vtable +0x28 total free, +0x2C largest allocatable.
        const u32 HeapTable = 0x670D4C;
        const u32 SizeLiteral = 0x38D84C;
        // The heap the follower was tested with (14 Dec): event heap 11. Also the
        // default, not only set when the setting switches it on: "follow life N" with the setting
        // off (its default since 17 Dec) loaded with 2 MB, too little for Onix, and the game
        // waited on the load forever (Mac, 17 Dec).
        volatile s32 s_lendId = 11;
        // What we lend the model loader. A loaded model takes about 3490 KB of it, whatever the species (12 of them down
        // to 3520 KB on the Thor, 23 Dec), and the game goes on using heap 11 (4424 KB) while the follower is out: with
        // 4400 lent, a file of 58 KB found 20 KB, and the game stopped for good (its panic loop at 0x3FD518).
        const u32 LendSize = 3600 * 1024;
        volatile u32 s_lendSize = LendSize;
        volatile bool s_lent = false;
        bool s_ownFromPool = false;   // our model's memory came from heap 11 (not from the game's own event heap)
        u32 s_poolNow = ~0u;          // heap 11's largest piece this frame, bytes (WatchPool; ~0: can't be read)
        u32 s_lentParent = 0;   // the heap we put at GameManager +0x2C -> +0x68 (RestoreLend clears only that)
        volatile bool s_auto = false;
        // Placing: poke_3d::model::BaseModel::SetPosition(this, const Vector3 &) 0x42B4B0 and
        // SetRotation(this, const Vector3 &radians, order) 0x42B4F8; the PokeModel is FieldTrialModel +0x20.
        const u32 FnSetPos = 0x42B4B0, FnSetRot = 0x42B4F8;
        // BaseModel::SetScale(this, const Vector3 &) 0x42C9A0: the node's scale (+0x2C), next to
        // its translation (+0x20) and rotation (+0x38). Scale 1 draws a Pokemon at its real height.
        const u32 FnSetScale = 0x42C9A0;
        volatile float s_scale = 1.0f, s_sizeForce = 0.0f;
        // Going back and coming out (owner, 13 Dec: where it can't fit, it goes back into its ball
        // with an obvious animation, never just pops out of existence; a hold-off stops flicker).
        // The battle's red return tint: PokeModel SetupColorShader(this) 0x44A6BC adds a colour
        // slot to every mesh, SetShaderColor(this, const float rgba[4], int) 0x3324D4 sets it,
        // CleanColorShader(this) 0x44A2FC removes them. BaseModel::SetVisible(this, bool) 0x42B430.
        const u32 FnSetupColor = 0x44A6BC, FnShaderColor = 0x3324D4, FnCleanColor = 0x44A2FC, FnSetVisible = 0x42B430;
        enum class Rec { Out, Going, Away, Coming };
        // QA per run (follow qa / qa reset): frames seen, by recall state, by animation, moving.
        u32 s_qaRestless = 0, s_qaWall = 0; float s_qaWallMax = 0;   // frames the follower still moved while the player had stood still over a second
        u32 s_qaCalls = 0, s_qaRec[4] = {}, s_qaAnim[9] = {}, s_qaMoving = 0, s_qaPlayerMoving = 0;
        Rec s_rec = Rec::Out;
        float s_recT = 0, s_blockT = 0, s_recallScale = 1.0f;
        // When it may go into its ball and when it may come out again (FollowerRules::Calm; stepped in Life).
        FollowerRules::Calm s_calm; FollowerRules::Ride s_ride;
        bool s_noRoom = false;   // in its ball, and this frame there is no room for it behind them
        u64 s_calmTick = 0; volatile u32 s_calmStays = 0;   // frames a tight place had to wait (CalmMinOut)
        float s_goodX = 0, s_goodY = 0, s_goodZ = 0, s_goodYaw = 0;
        bool s_haveGood = false;
        float s_tolX = 0, s_tolY = 0, s_tolZ = 0, s_tolYaw = 0, s_tolHold = 0;   // last tolerated graze spot (on their trail)
        bool s_haveTol = false;
        bool s_tinted = false;
        // Colour-shader value that means "no tint" (the game itself resets with 0,0,0,0 or 0,0,0,1;
        // 1,1,1,0 left the model black). `follow tint R G B A` sets it and applies it now.
        volatile float s_tintNone[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
        volatile bool s_tintReq = false;
        // The red recall tint: off. SetupColorShader alone turns a field Pokémon model black (14 Dec,
        // Solgaleo, with every colour tried) and CleanColorShader doesn't bring it back, so the
        // recall is the shrink/grow only until the right shader path is found (`follow tintfx 1`).
        volatile bool s_tintFx = false;
        volatile float s_recallTime = 0.40f, s_comeTime = 0.35f, s_holdOff = 1.0f, s_blockHold = 0.20f;
        // follower_ball: a fresh appearance waits this long in its ball, not s_holdOff (the
        // flicker guard after a recall), before it comes out. s_swapWait: frames the lead change waited.
        bool s_showAway = false; volatile float s_showHold = 0.25f; u32 s_swapWait = 0;
        // On their trail a blocked follower stands on their path instead (see FollowFrame); only this
        // long a block there sends it into the ball. "follow tune trailhold S".
        u32 s_passAge = 0; bool s_passLast = false;
        float s_aheadMb = -1; volatile float s_passMb = 0.45f;   // "follow tune passmb M"   // the least a spot ahead on their trail was blocked by (last back-off check)
        FollowerRules::LogRing s_log;      // for the log file (FollowerFrameLog)
        FollowerRules::Held s_heldNear; bool s_nearSet = false; float s_nearX = 0, s_nearZ = 0; volatile u32 s_nearBacks = 0;
        float s_offPlace = 0, s_offMost = 0;   // how far its body is from its place on their trail, when that is no detour any more
        u32 s_cutWait = 0;   // the shortcut's line was blocked: not asked again before this frame
        FollowerRules::Held s_heldBack; volatile u32 s_heldBacks = 0; volatile bool s_fixHeld = true;   // "follow held 0|1"
        u32 s_backAge = 0; float s_backAt = 0;   // the spot the last search back found, and for how many frames it has held
        volatile bool s_qaMap = false;   // the wall statistics of "follow qa", from "follow qa reset" on
        volatile u32 s_passes = 0, s_fBack[5] = { 0, 0, 0, 0, 0 };   // s_f pulled back by: aside, cap, their body, stop gap, map back-off   // frames a big body walked on past a prop instead of backing off
        volatile float s_stopGap = 0.20f;   // metres clear of them where it stops on their trail ("follow tune stopgap M")
        volatile float s_trailBlockHold = 3.0f; float s_trailBlockT = 0; volatile u32 s_trailFalls = 0;
        volatile u32 s_recalls = 0;
        volatile bool s_track = false;
        volatile s32 s_trackSlot = 0;
        volatile float s_dx = 0, s_dz = 0, s_dy = 0;
        volatile s32 s_rotOrder = 0;

        // Follow mode, as its movement plan says (§2). Everything is in
        // metres and seconds; s_upm converts game units (calibrated: player walk = 1.9 m/s).
        // The follower rides a breadcrumb trail of the player's own past positions (known
        // walkable). Its arc-length position s_f is driven by a speed controller (feed-forward
        // player speed + error term, arrive cap, accel cap), then the drawn x/z and yaw are damped.
        using Crumb = FollowerRules::TrailPoint;   // x, y, z, s and the slope there
        const u32 TrailMax = 256;
        Crumb s_trail[TrailMax];
        u32 s_trailHead = 0, s_trailCount = 0;   // head = next write; newest at head-1
        float s_headS = 0;                        // arc length at the newest crumb
        volatile bool s_follow = false;
        // The Options toggle (Following Pokémon: On / Off): s_offWant asks a shown follower to go
        // back into its ball and then unloads it; s_comeOnShow makes the next one shown come out
        // of the ball instead of just appearing (a live switch from Options).
        volatile bool s_offWant = false, s_comeOnShow = false;
        // A recall asked for (follow recall, or switched off): back into the ball on the next
        // frame. Setting s_blockT did nothing: each unblocked frame resets it before the check.
        volatile bool s_recallNow = false;
        // The switches (FollowerSetOptions at boot, "follow fix safety|ball|fainted 0|1" live).
        volatile bool s_fixSafety = true, s_fixBall = false, s_fixFainted = false;
        volatile u32 s_staleFixes = 0, s_plazaSkips = 0, s_swapRecalls = 0;
        // Tunables (follow tune ...).
        volatile float s_upm = 171.0f;            // game units per metre (Thor: walk 325 u/s = 1.9 m/s; run 513 u/s)
        volatile float s_gap0 = 0.15f, s_tgap = 0.12f, s_rPlayer = 0.25f, s_rMon = 0.20f;
        volatile float s_sizeKnee = 1.2f, s_sizeRoom = 0.45f, s_sizeEase = 1.0f;
        // The player's body for the gap (owner, 14 Dec: "still clearly clipping"): their bag and
        // arms reach s_rBody out at the sides, and their stride s_stride more ahead and behind at
        // a run (scaled by speed, along their motion). The check uses where they'll be drawn: one
        // frame of their step ahead (s_lead), since the game moves them after we place the follower.
        volatile float s_rBody = 0.30f, s_stride = 0.15f, s_lead = 1.0f;
        // Big followers (radius over s_bigR; 14 Dec, Solgaleo swept through the player in the swap hop):
        // no hop; they walk beside-behind the player, s_sideK of their half-width plus the player's off the
        // player's path, on the side they're on (the other if that's in a wall; none if both are), so the player
        // can walk back past them and they don't stand between the player and the camera.
        volatile float s_bigR = 0.45f, s_sideK = 1.0f;
        float s_sideSign = 0, s_sideAmt = 0;
        // The camera (14 Dec: Solgaleo still walked between them and the camera). Which way
        // is screen-up in the world, learned like the walker learns it: the stick as the game read
        // it against the way they then moved (0 = -z, clockwise toward +x; a camera cut is adopted
        // when seen 10 frames running). A big follower whose spot is on the camera's side of them
        // is eased out sideways (screen left/right) until its body no longer covers theirs:
        // s_camMargin beyond touching, on screen.
        float s_camOff = 0, s_camCand = 0; int s_camCandN = 0; bool s_camKnown = false;
        float s_camAdjX = 0, s_camAdjZ = 0;
        volatile bool s_camShift = true;
        volatile float s_camMargin = 0.25f, s_camBack = 0.3f;   // and, while out to the side, no more than s_camBack m nearer the camera than the player (in frame)
        volatile u32 s_camShifts = 0;
        volatile bool s_groundFix = true;   // height from the nearest trail point (TrailYNear)
        // Slopes (FollowerRules, "Slopes"; "follow fix slope 0|1"): the ground under its own spot, not under the player's trail;
        // its uphill side out of the ground; its shadow discs laid on the ground.
        volatile bool s_fixSlope = true;
        FollowerRules::Ground s_under;        // under its middle, last looked at
        float s_rise = 0, s_slopeLift = 0;    // the ground at its spot over s_py; its body over that (m)
        bool s_slopeOk = false;               // the eased values belong to where it is now (else taken at once)
        float s_mvX = 0, s_mvZ = 1;   // their motion direction (unit, last moving frame)

        // The follower's size: its real height up to 1.2 m; above that it eases toward 1.65 m
        // (owner, 14 Dec: big ones "a little bit smaller", out of the way when they walk behind
        // them toward the camera): Charizard 1.7 m is 1.38, Dragonite 2.2 m 1.48, Solgaleo 3.4 m
        // 1.60, Wailord 1.65. Tiny ones are lifted toward 0.4 m (Rowlet 0.3 m is 0.35 m).
        // Its radius follows (the gap to the player and the swap hop).
        //
        // Fairer sizes (owner, 15 Dec): for long bodies the Pokedex "height" is their length, so the
        // same rule left them pencil-thin (Onix 8.8 m shown 19%); they're sized as if half that
        // tall (Onix 37%, Gyarados 49%, Wailord 23%, Ekans 100%). The bulkiest big ones are 15%
        // smaller (Snorlax, Solgaleo, Lunala). And nothing is shown longer, wider or taller than
        // s_sizeMaxDim (the model's own box, checked once it's loaded: Rayquaza's coil, Guzzlord).
        float LongFactor(u32 species)
        {
            switch (species)
            {
                case 23: case 24: case 95: case 130: case 148: case 208: case 321: case 336: case 350: case 384: return 0.5f;
                default: return 1.0f;
            }
        }
        float BulkyK(u32 species) { return species == 143 || species == 791 || species == 792 ? 0.85f : 1.0f; }
        volatile float s_sizeMaxDim = 2.1f;
        bool s_sizeCapDone = false;
        void SizeFor(u32 species, u32 form)
        {
            const float h = SpeciesFormHeightM(species, form), he = h * LongFactor(species);
            float shown = he;
            if (he > s_sizeKnee) shown = s_sizeKnee + s_sizeRoom * (1.0f - std::exp(-(he - s_sizeKnee) / s_sizeEase));
            if (he < 0.4f) shown = 0.4f - (0.4f - he) * 0.5f;
            s_scale = s_sizeForce > 0 ? s_sizeForce : (he > 0 ? shown / he * BulkyK(species) : 1.0f);
            s_sizeCapDone = s_sizeForce > 0;
            const float shownH = h * s_scale;
            float r = shownH * 0.3f;
            s_rMon = r < 0.15f ? 0.15f : r > 0.7f ? 0.7f : r;
        }
        volatile float s_k = 4.0f, s_adec = 8.0f, s_aacc = 10.0f, s_runSpeed = 3.0f;
        volatile float s_yawCap = 540.0f, s_damp = 0.02f;
        volatile s32 s_animIdle = 0, s_animWalk = 2, s_animRun = 3;   // the field motion set (type 2): 0 wait, 2 walk, 3 run
        volatile float s_runAt = 2.45f;   // m/s: between the player's walk (1.9) and run (3.0)
        // Feet on the ground: the walk and run cycles play at the speed the body really moves.
        // A gait's own speed comes from leg length (about half the shown height) by the Froude
        // rule of thumb, v = sqrt(Fr g L): walk Fr 0.3, run Fr 1.6, in real metres (game units are
        // about centimetres). A Pikachu half a metre tall walks at 0.9 m/s and runs at 2.0, so it
        // runs beside a walking player. Rate = ground speed / gait speed, clamped.
        // SetAnimationStepFrame(this, rate, slot, bits) 0x42BD8C: bits = 1 << animation type.
        const u32 FnStepFrame = 0x42BD8C, FnGetStepFrame = 0x4C3C84;   // GetAnimationStepFrame(this, slot, bits) const
        float s_stepRead = 0;
        volatile float s_frWalk = 0.3f, s_frRun = 1.6f, s_legK = 0.5f;
        volatile u32 s_animBits = 1;
        volatile bool s_rateOn = true;
        float s_animSpeed = 0, s_gaitHold = 0, s_rate = 1.0f, s_vWalk = 1, s_vRun = 2;
        // The drawn position's last frames, for the gait's net speed (about 0.3 s at 30 fps).
        struct NetPt { float x, z, dt; };
        constexpr u32 NetRing = 10;
        NetPt s_netRing[NetRing] = {}; u32 s_netN = 0;
        // State.
        float s_f = 0, s_vf = 0, s_dist = 0, s_vPlayer = 0;
        float s_px = 0, s_py = 0, s_pz = 0, s_yaw = 0, s_drawnSpeed = 0;
        float s_lastX = 0, s_lastY = 0, s_lastZ = 0;
        float s_idleTime = 0, s_stopTime = 0, s_prevSHead = 0;
        volatile bool s_capOn = true;
        // Room kept between its body and anything the player can't pass (14 Dec: their path on the road
        // runs ~0.45 m from the fence; Haunter, Toucannon and Exeggutor, wider than that, stood in
        // the rails). follow margin F.
        volatile float s_wallMargin = 0.2f;
        // Tracking (owner, 14 Dec: it didn't follow correctly): on-trail mode keeps it on their
        // own path at a steady gap (no view step or rest spot). Every review clip since 15 Dec was
        // made in it, so it's the default. Big followers still walk beside-behind the player and step
        // out of the camera's way (owner, 15 Dec: Charizard, Arcanine, Mudsdale, Incineroar,
        // Decidueye, Primarina and Grimer covered the player, straight behind on the path).
        volatile bool s_onTrail = true;
        volatile u32 s_shortcuts = 0, s_asides = 0; volatile bool s_cutDbgOn = false;
        // Step aside on a U-turn (14 Dec trial): too slow to clear them, got recalled. Off; the swap hop does it.
        volatile bool s_asideOn = true;
        // In the camera's frame round them (owner: Crobat "never out of frame"): within this far to
        // either side of them, beyond them, and toward the camera. Unknown camera: anything goes.
        volatile float s_frameSide = 1.8f, s_frameFar = 1.8f, s_frameNear = 2.0f;
        bool InFrame(float px, float pz, float hx, float hz)
        {
            if (!s_camKnown) return true;
            const float ux = std::sin(s_camOff), uz = -std::cos(s_camOff);   // away from the camera
            const float dx = px - hx, dz = pz - hz, fwd = dx * ux + dz * uz, lat = dx * -uz + dz * ux;
            return std::fabs(lat) <= s_frameSide && fwd <= s_frameFar && fwd >= -s_frameNear;
        }
        // Off the screen for sure: the field's camera shows about 5.2 m to either side of them.
        bool OffScreen(float px, float pz, float hx, float hz, float body)
        {
            if (!s_camKnown) return false;
            const float ux = std::sin(s_camOff), uz = -std::cos(s_camOff);
            const float dx = px - hx, dz = pz - hz, fwd = dx * ux + dz * uz, lat = dx * -uz + dz * ux;
            return std::fabs(lat) > 5.6f + body || fwd > 9.0f + body || fwd < -4.5f - body;
        }
        volatile u32 s_rounds = 0, s_roundFrames = 0, s_turnArounds = 0; float s_graceT = 0; bool s_turnDone = false; float s_turnYaw = 0; bool s_invalidLogged = false; volatile u32 s_tolerated = 0;
        bool s_aside = false; float s_asideX = 0, s_asideZ = 0, s_asideT = 0, s_asideLX = 0, s_asideLZ = 0, s_asideStrain = 0;
        // Trace for plots (follow trace on|dump N): their position, the follower's, gap, speeds.
        struct TraceRow { float hx, hz, fx, fz, gap, vh, vf, yaw; u8 rec, hop, cut; s8 anim; float py, lift, low, scale; u8 lowOk; };   // hop: 1 hop, 2 aside, 3 at its stop spot
        const u32 TraceMax = 1500;
        TraceRow s_trace[TraceMax]; u32 s_traceN = 0; volatile bool s_traceOn = false; bool s_cutNow = false;
        // Tracking QA (follow qa): off their trail, gap steadiness, speed match, start/stop lag, facing.
        struct TrackQa
        {
            u32 nMove = 0, nStill = 0; float offMoveSum = 0, offMoveMax = 0, offStillSum = 0, offStillMax = 0;
            double gapSum = 0, gapSq = 0; u32 nGap = 0; float spdErrSum = 0;
            u32 starts = 0, stops = 0; float startLagSum = 0, startLagMax = 0, stopLagSum = 0, stopLagMax = 0;
            float startT = -1, stopT = -1; bool herMoving = false;
            u32 nFace = 0; float faceSum = 0, faceMax = 0, restDistSum = 0;
        } s_tk;
        // Off since 17 Dec: it settled followers beside them (by the sign, left or right) instead of
        // behind them on their path (realspeed-5 review). "follow rest 1" brings it back for tests.
        volatile bool s_restOn = false; bool s_restHave = false; float s_restX = 0, s_restZ = 0; volatile u32 s_restUses = 0, s_restNone = 0;
        // Settling at their stops, on their trail (realspeed-7 review, 17 Dec). Every frame's follow logic
        // (speed controller, stop-gap and map back-off, big side offset, camera shift, passing search)
        // kept re-deciding its spot while they stood still: followers ended hidden behind them or over
        // them on the camera's line (Ekans, Pikachu, Joltik, Inkay hidden for seconds; Grimer, Snorlax,
        // Steelix with zero gap) and the big ones never stopped moving (Steelix, Arcanine, Incineroar
        // walked out of the frame and back). Now, once they stand still and it has arrived (or can get
        // no closer), one stop spot is chosen and held until they move: their trail behind them with the
        // stop gap, moved across the screen to the nearer free side when that is on the camera's line
        // through them. Searched one candidate per frame (a few map checks), once per stop.
        volatile bool s_settleOn = true;          // "follow tune settle 0|1"
        volatile float s_settleAfter = 0.2f;      // s they stand still before its stop spot is chosen ("follow tune settleafter S")
        volatile float s_restDepth = 1.4f;        // up-screen of them within this (its near end), a body on their line is drawn behind them ("follow tune restdepth M")
        volatile float s_restMargin = 0.12f;      // across the screen, room between their body (s_rBody) and its ("follow tune restmargin M")
        bool s_settled = false; s32 s_setStep = -1;
        float s_setBase = 0, s_setS = 0, s_setX = 0, s_setY = 0, s_setZ = 0, s_setHerX = 0, s_setHerZ = 0, s_setNear = 1.0f;
        float s_herStill = 0, s_setRetry = 0, s_stallS = 0, s_stallT = 0;
        volatile u32 s_settles = 0, s_settleShifted = 0, s_settleFallback = 0, s_settleNone = 0, s_settleLost = 0;
        // Their intent (realspeed-7, 17 Dec: they turned round and ran through Snorlax, Lunala, Gastly,
        // Arbok, Haunter, Crobat, Charizard, Solgaleo, Wailord). The stick as the game read it this
        // frame, turned by the learned camera, says where they are about to go several frames before
        // their motion (s_mvX/Z, from their steps) does: from a stop, s_vPlayer was still 0 while they
        // turned and set off, and the step aside began when they were already on it.
        volatile float s_intentMin = 50.0f;       // stick magnitude that counts ("follow tune intentmin N"; the pad reads about +-155)
        float s_asideRetry = 0, s_asideIdle = 0;
        bool s_sideFromDrawn = false;   // a big one's side offset restarts from where it is drawn (after a stop spot)
        volatile bool s_viewOn = true; volatile float s_viewD = 2.4f;
        volatile u32 s_viewHidden = 0, s_viewMoves = 0, s_viewNone = 0, s_qaDrawnHidden[2] = { 0, 0 };
        volatile float s_probeR = 0; std::string s_probeOut;
        volatile bool s_leapCap = true;          // follow leap 0|1 (debug)
        const float LeapCeil = 0.6f;            // follow cap 0|1 (debug: the old back-and-forth)
        float s_capF = 1e9f, s_capHead = -1e9f;   // the furthest spot along the trail that fit, and where the player was then
        float s_moveDist = 0, s_moveTime = 0;
        const float HopTime = 0.35f;
        float s_hop = 0, s_hopX = 0, s_hopY = 0, s_hopZ = 0, s_hopSide = 1;   // calibration: player units travelled while moving, and the time
        u64 s_lastTick = 0;
        s32 s_curAnim = -1;
        bool s_placed = false;
        float s_sincePlace = 0;
        // Debug (sinking while running): the model node's box, per motion (lowest/highest min y seen).
        volatile u32 s_pmNow = 0;
        // Per species/form: the lowest joint (vs the root) seen in each motion, world units.
        struct GroundEntry { u16 species = 0xFFFF, form = 0; float lo[8] = {}; bool have[8] = {}; };
        GroundEntry s_ground[12]; u32 s_groundNext = 0;
        // Species whose field run plays as a leap cycle (owner, 15 Dec, Joltik: "glitching, jumping up
        // and down ... I would just have it run normally"): its run threw the whole body up to 7x its
        // height every ~12 frames, and the lift cap still let it bounce 60%. These walk at every
        // speed (the walk cycle, which stays on the ground, sped up), keep the swap sidestep flat,
        // and are held within 5% of their height of the ground.
        bool Leaper(u16 species) { return species == 595; }
        // Of its height, how far a follower floats above the ground at rest (0: on the ground):
        // Inkay (owner, 15 Dec: "should hover a little"), then Magnemite, Gastly and Cutiefly the same.
        float HoverFrac(u16 species) { return species == 686 || species == 81 || species == 92 || species == 742 ? 0.18f : 0.0f; }

        GroundEntry &GroundFor(u16 species, u16 form)
        {
            for (GroundEntry &g : s_ground) if (g.species == species && g.form == form) return g;
            GroundEntry &g = s_ground[s_groundNext++ % 12];
            g = GroundEntry(); g.species = species; g.form = form;
            return g;
        }
        u16 s_gSpecies = 0, s_gForm = 0;   // the loaded follower (kept in step with s_loaded below)
        float s_curScale = 1.0f;
        float s_qaLo[4] = { 9e9f, 9e9f, 9e9f, 9e9f }, s_qaHi[4] = { -9e9f, -9e9f, -9e9f, -9e9f }, s_qaYawStep = 0, s_qaLastYaw = 0;
        u32 s_qaN[4] = {}; bool s_qaHaveYaw = false;
        float s_animAge = 0, s_curLow = 0, s_lift = 0, s_liftTarget = 0, s_liftBase = 0; bool s_curLowOk = false;
        // Lowest-joint outliers (see the grounding loop): how many were set aside this frame,
        // frames with one, and a switch for comparing (follow outlier 0|1).
        static const float OutlierFrac = 0.25f;
        static const u32 LowKeep = 5;
        u32 s_lowSkipped = 0, s_qaOutlier = 0; bool s_outlierOn = true;
        // The posed skeleton's reach in its own frame (model units, from the root joint): across
        // (lat, + = its right), along (+ = ahead) and up. This frame's (s_j*) and the widest since
        // "follow qa reset" (s_d*, for "follow dims"). The shadow sits under its middle.
        float s_jLat[2] = { 0, 0 }, s_jAl[2] = { 0, 0 }; bool s_jOk = false;
        float s_dLat[2] = { 9e9f, -9e9f }, s_dAl[2] = { 9e9f, -9e9f }, s_dUp = -9e9f;
        float s_shMidLat = 0, s_shMidAl = 0; bool s_shMidOk = false;
        volatile bool s_shJoints = true;   // follow shj 0|1: shadow under the skeleton's middle (else the box's)
        volatile bool s_idleGround = true;
        float s_qaGLo[4] = { 1e9f, 1e9f, 1e9f, 1e9f };
        volatile u32 s_groundOn = 1;
        u32 s_jointN = 0, s_relN = 0, s_walkN = 0, s_lowJ = 0; float s_relRing[32] = {}, s_walkRing[32] = {};
        float s_boxLo[4] = { 9e9f, 9e9f, 9e9f, 9e9f }, s_boxHi[4] = { -9e9f, -9e9f, -9e9f, -9e9f };   // seconds since it was last placed (a warp or a new zone)
        volatile u32 s_wallRecalls = 0;
        volatile u32 s_animMade = 0, s_respawns = 0;

        float WrapPi(float a) { while (a > 3.14159265f) a -= 6.2831853f; while (a < -3.14159265f) a += 6.2831853f; return a; }
        float Alpha(float dt, float halfLife) { return 1.0f - std::exp2(-dt / halfLife); }
        const Crumb &CrumbAt(u32 iFromNewest) { return s_trail[(s_trailHead + TrailMax - 1 - iFromNewest) % TrailMax]; }

        // No clipping (owner rule, 13 Dec: the follower never overlaps the player, ever). The
        // follower's footprint is its model's bounding box (node +0x7C min x/y/z/w, +0x8C max,
        // model units scaled by the node's scale; Rowlet +-31 x 26, Solgaleo +-118 wide, 267 to
        // the head and 447 to the tail), as a rectangle turned with its yaw. The player is a circle
        // of s_rPlayer. Everything in metres.
        struct Footprint { float side, front, back, height; bool valid; };
        Footprint s_fp = { 0.15f, 0.15f, 0.15f, 0.4f, false };
        float s_boxRaw[8] = {};   // the model's own box (model units), as last read
        float s_jWMax = 0;          // the skeleton's widest across since it loaded (model units)
        // Big (walks beside-behind them, steps out of the camera's way, no swap hop): standing
        // s_bigH tall or s_bigW wide, shown. Width is the box's, but no more than the skeleton's
        // widest plus 0.15 m of skin: Mimikyu's and Decidueye's boxes are their bind poses,
        // with cloth and wings spread out.
        volatile float s_bigH = 0.75f, s_bigW = 0.7f;
        volatile float s_hangK = 0.8f; float s_hang = 0; volatile u32 s_hangFrames = 0;
        // The side and camera spots of a big follower are searched against the map this often (s),
        // not every frame: each search is up to ~80 collision queries on the 3DS CPU, and every
        // frame they dropped the Thor from 92% to 66% game speed with a big follower out (16 Dec).
        // Between searches the last answer is kept and eased toward as before.
        volatile float s_probeEvery = 0.1f; float s_probeT = 1.0f;
        float s_sideWant = 0, s_camWantX = 0, s_camWantZ = 0, s_hangWantK = 0;
        bool BigNow()
        {
            if (!s_fp.valid) return s_rMon > s_bigR;
            float w = 2.0f * s_fp.side;
            if (s_jWMax > 0) { const float jw = s_jWMax * s_scale / s_upm + 0.15f; if (jw < w) w = jw; }
            return s_fp.height >= s_bigH || w >= s_bigW;
        }
        volatile float s_clear = 0.08f;   // m kept between the player's circle and the footprint
        volatile u32 s_pushes = 0, s_backoffs = 0;
        float s_minClear = 9.0f;
        // Event trace (`follow ev`): what moved the follower in a jump, frame by frame.
        const u32 EvMax = 96; char s_ev[EvMax][72]; u32 s_evN = 0, s_evFrame = 0;
        int EvNumber(char *o, u32 frame)
        {
            char d[12]; int k = 0, n = 0;
            do { d[k++] = (char)('0' + frame % 10); frame /= 10; } while (frame != 0);
            while (k > 0) o[n++] = d[--k];
            o[n++] = ' '; o[n] = 0;
            return n;
        }
        void Ev(const char *fmt, ...)
        {
            char *o = s_ev[s_evN % EvMax]; s_evN++;
            const int n = EvNumber(o, s_evFrame);
            va_list ap; va_start(ap, fmt); FollowerRules::Text(o + n, 72 - n, fmt, ap); va_end(ap);   // no C library floats on the game thread
        }          // smallest clearance seen since "follow clipstat"

        // Shadow: the field's own blob shadows, so it looks exactly like the player's.
        // Field::MoveModel::FieldMoveModelShadowManager::UpdateShadow(this) 0x3B7760 runs once a
        // frame: it blanks every joint of three shadow models (EffectShadow, manager +0xC/+0x10/
        // +0x14, one per kind), then gives each moving model one joint: +0x20 position (y lifted 3
        // units off the ground), +0x2C uniform size (x3), +0x38 a ground-tilt quaternion, and sets
        // bit 0 of +0x78 (changed). Joints live at [[EffectShadow+0x24]+0x100] + i*0x10C, count
        // [..+0xD0] (or through the node at +0x13C: count 0x4B1CCC, joint 0x333330). A hook runs
        // after it and fills one spare joint (the last) for the follower.
        const u32 FnUpdateShadow = 0x3B7760, VtShadowManager = 0x628AB4, FnJointCount = 0x4B1CCC, FnJointAt = 0x333330;
        Hook s_shadowHook;
        bool s_shadowHooked = false;
        volatile bool s_shadowOn = true;
        volatile s32 s_shadowKind = -1;       // which of the three (-1: the player's)
        volatile float s_shadowK = 1.3f;      // size multiplier (by eye: Pikachu, Solgaleo)
        float s_shX = 0, s_shY = 0, s_shZ = 0, s_shSize = 0, s_shLen = 0, s_shYaw = 0;   // size 0 = none
        // A long body gets up to three blobs along it (front, middle, back), each no bigger than
        // s_shMax times the player's: one blob stretched 6x showed the texture's bands and a hard edge.
        volatile float s_shMax = 2.2f;
        const float DiscRadius = 0.33f;   // metres of a disc of size 1 (the player's), by eye
        u32 s_shN = 1; float s_shStep = 0;
        // Each disc on the ground (m, slopes; all 0 on flat ground): its height over s_shY, along the body, across it.
        float s_shDy[3] = {}, s_shAlong[3] = {}, s_shAcross[3] = {};
        volatile bool s_shWant = false;
        volatile u32 s_shStamp = 0;   // s_shadowFrames when the follower last asked (stale after 2 frames: none)
        volatile u32 s_shadowMgr = 0, s_shadowFrames = 0, s_shadowJoint = 0, s_playerKind = 0;
        float s_playerShadowSize = 0;

        u32 ShadowModelOf(u32 mgr, u32 kind) { return Readable(mgr + 0xC, 0xC) ? Read32(mgr + 0xC + kind * 4) : 0; }
        u32 ShadowJointCount(u32 eff)
        {
            const u32 res = eff && Readable(eff + 0x24, 4) ? Read32(eff + 0x24) : 0;
            if (!res || !Readable(res + 0xD0, 0x70)) return 0;
            const u32 node = Read32(res + 0x13C);
            return node ? ((u32 (*)(u32))FnJointCount)(node) : Read32(res + 0xD0);
        }
        u32 ShadowJoint(u32 eff, u32 i)
        {
            const u32 res = Read32(eff + 0x24), node = Read32(res + 0x13C);
            if (node) return ((u32 (*)(u32, u32))FnJointAt)(node, i);
            const u32 base = Read32(res + 0x100);
            return base ? base + i * 0x10C : 0;
        }

        void ShadowHook(u32 mgr)
        {
            ProfScope _prof(1);
            HookContext::GetCurrent().OriginalFunction<void>(mgr);
            s_shadowMgr = mgr; s_shadowFrames++;
            // Nothing to draw (follower off, in its ball, or not placed lately): skip the scan of the
            // player's shadow too. It runs again from the first frame the follower asks.
            if (!s_shWant || s_shadowFrames - s_shStamp > 2) return;
            // The player's own shadow (the first moving model: joint 1 of its kind; joint 0 is the
            // model's root): its kind and size.
            for (u32 k = 0; k < 3; k++)
            {
                const u32 eff = ShadowModelOf(mgr, k);
                if (!eff || ShadowJointCount(eff) < 2) continue;
                const u32 j = ShadowJoint(eff, 1);
                if (!j || !Readable(j + 0x20, 0x60)) continue;
                float sz; std::memcpy(&sz, (const void *)(j + 0x2C), 4);
                if (sz > 0.01f) { s_playerKind = k; s_playerShadowSize = sz; break; }
            }
            if (!s_shWant || !s_shadowOn || s_shSize <= 0 || s_shadowFrames - s_shStamp > 2) return;
            const u32 kind = s_shadowKind >= 0 && s_shadowKind < 3 ? (u32)s_shadowKind : s_playerKind;
            const u32 eff = ShadowModelOf(mgr, kind);
            const u32 n = eff ? ShadowJointCount(eff) : 0;
            if (n < 2) return;
            // The last drawable joints nobody used this frame (size still 0 after the blanking); the
            // model's very last joint isn't one of its shadows (flags without bit 2).
            u32 blob = 0;
            for (u32 i = n - 2; i > 1 && blob < s_shN; i--)
            {
                const u32 j = ShadowJoint(eff, i);
                if (!j || !Readable(j + 0x20, 0x60)) return;
                if (!(Read32(j + 0x78) & 4)) continue;
                float sz; std::memcpy(&sz, (const void *)(j + 0x2C), 4);
                if (sz > 0.0f) continue;
                // At the player's shadow height (1 unit under the feet), an oval as wide and as
                // long as the body, turned with it.
                const float along = ((float)blob - (float)(s_shN - 1) * 0.5f) * s_shStep;
                const float pos[3] = { s_shX + std::sin(s_shYaw) * along, s_shY + s_shDy[blob] * s_upm - 1.0f, s_shZ + std::cos(s_shYaw) * along };
                const float size[3] = { s_shSize, s_playerShadowSize > 0.01f ? s_playerShadowSize : 1.0f, s_shLen };   // height as the player's: it's a volume that darkens whatever is inside it
                const float fw[2] = { std::sin(s_shYaw), std::cos(s_shYaw) };   // its forward; its right is (fw[1], -fw[0])
                float q[4];
                FollowerRules::TiltedYaw(s_shYaw, s_shAlong[blob] * fw[0] + s_shAcross[blob] * fw[1], s_shAlong[blob] * fw[1] - s_shAcross[blob] * fw[0], q);
                std::memcpy((void *)(j + 0x20), pos, sizeof pos);
                std::memcpy((void *)(j + 0x2C), size, sizeof size);
                std::memcpy((void *)(j + 0x38), q, sizeof q);
                *(volatile u32 *)(j + 0x78) |= 1;
                s_shadowJoint = i; blob++;
            }
        }

        bool GameFits(void)
        {
            static const bool s_fits = FollowerRules::GameFits(Process::GetTitleID());
            return s_fits;
        }

        void EnsureShadowHook()
        {
            // Only where the function begins: elsewhere (Ultra Moon) the hook would lie across two functions, and the field
            // calls this one every frame, with or without a follower.
            if (s_shadowHooked || !GameFits() || Read32(FnUpdateShadow) != 0xE92D4FF0) return;
            s_shadowHook.InitializeForMitm(FnUpdateShadow, (u32)ShadowHook);
            s_shadowHooked = s_shadowHook.Enable() == HookResult::Success;
        }

        Footprint FootprintOf(u32 pm, float upm)
        {
            Footprint f = { s_rMon, s_rMon, s_rMon, s_rMon * 2.0f, false };
            const u32 node = Readable(pm + 4, 4) ? Read32(pm + 4) : 0;
            if (!node || !Readable(node + 0x7C, 0x20)) return f;
            float b[8]; std::memcpy(b, (const void *)(node + 0x7C), sizeof b);
            float sc; std::memcpy(&sc, (const void *)(node + 0x2C), 4);
            for (float v : b) if (!(v > -5000.0f && v < 5000.0f)) return f;
            if (!(sc > 0.0001f && sc < 10.0f) || b[4] <= b[0] || b[6] <= b[2]) return f;
            std::memcpy(s_boxRaw, b, sizeof b);
            // Its full size, not the node's scale of the moment (that shrinks while it goes back).
            const float k = s_scale / upm;
            float side = (-b[0] > b[4] ? -b[0] : b[4]) * k;
            f.side = side < 0.08f ? 0.08f : side;
            f.front = b[6] * k < 0.08f ? 0.08f : b[6] * k;
            f.back = -b[2] * k < 0.08f ? 0.08f : -b[2] * k;
            f.height = b[5] * k < 0.1f ? 0.1f : b[5] * k;
            f.valid = true;
            return f;
        }

        // Clearance from the player's circle (at x, z) to the footprint at (fx, fz) facing yaw:
        // negative when they overlap. outX/outZ: the unit direction (world) from the footprint
        // toward the player, along which the follower must move away (the other way).
        float Clearance(float x, float z, float fx, float fz, float yaw, const Footprint &fp, float *outX = nullptr, float *outZ = nullptr)
        {
            ProfScope _prof(2);
            const float sy = std::sin(yaw), cy = std::cos(yaw);
            const float dx = x - fx, dz = z - fz;
            const float lx = dx * cy - dz * sy, lz = dx * sy + dz * cy;   // player in the follower's frame (x right, z forward)
            const float qx = lx < -fp.side ? -fp.side : lx > fp.side ? fp.side : lx;
            const float qz = lz < -fp.back ? -fp.back : lz > fp.front ? fp.front : lz;
            float ex = lx - qx, ez = lz - qz, d = std::sqrt(ex * ex + ez * ez), inside = 0;
            if (d > 1e-4f) { ex /= d; ez /= d; }
            else
            {
                // The player's centre is inside the box: out by the nearest side.
                const float r = fp.side - lx, l = lx + fp.side, fw = fp.front - lz, bk = lz + fp.back;
                inside = r; ex = 1; ez = 0;
                if (l < inside) { inside = l; ex = -1; ez = 0; }
                if (fw < inside) { inside = fw; ex = 0; ez = 1; }
                if (bk < inside) { inside = bk; ex = 0; ez = -1; }
                d = -inside;
            }
            const float wx = ex * cy + ez * sy, wz = -ex * sy + ez * cy;
            if (outX) { *outX = wx; *outZ = wz; }
            float sp = s_vPlayer / 3.0f; sp = sp > 1 ? 1 : sp;
            const float along = std::fabs(wx * s_mvX + wz * s_mvZ);
            return d - (s_rBody + s_stride * sp * along);
        }

        // How far the footprint, facing yaw, reaches from its centre in the unit direction (ax, az):
        // its half-width times the across part, plus its front or back times the along part.
        float Reach(float yaw, const Footprint &fp, float ax, float az)
        {
            const float sy = std::sin(yaw), cy = std::cos(yaw);
            const float rt = ax * cy - az * sy, fw = ax * sy + az * cy;   // along its right (cos, -sin) and its forward (sin, cos)
            return fp.side * std::fabs(rt) + (fw > 0 ? fp.front * fw : -fp.back * fw);
        }

        // The stop gap: how far clear of their it stops on their trail. 0.2 of its height, 0.2-0.35 m:
        // from the game's high camera Steelix's head 20 cm behind them read as touching their back
        // (realspeed-6b).
        float GapStop()
        {
            const float g = 0.2f * s_fp.height;
            return g < s_stopGap ? s_stopGap : g > 0.35f ? 0.35f : g;
        }


        // The map (owner rule, 13 Dec: never into anything the player can't pass). The player's own
        // collision: FieldMoveModel::GetHitCntFromOshikaeshiScene(this, const vec3 *pos, vec3 *out)
        // 0x3AD6E8 puts each of the move model's six collision actors (+0x340..+0x354; actor +0x30
        // its position, +0x4C hit) at pos, lets its push-back scene (+0x74 +0x78 +0x7C +0x9C +0xB0
        // +0xB4: walls, rocks, fences, NPCs...) resolve it, twice, and writes where it ended up.
        // The actors' shapes (actor +0x28) are spheres and cylinders of radius +0x10 (the player:
        // 37 units). For one query the radius is the follower's half-width; everything is put back.
        const u32 FnHitCnt = 0x3AD6E8;
        volatile bool s_mapCheck = true;
        volatile u32 s_mapQueries = 0, s_mapBlocks = 0;
        u32 s_player = 0;

        // FollowFrame calls (FollowFrame bumps it first thing). What is remembered below holds for
        // this call only (the actors) or a few (the answers).
        u32 s_mapFrame = 0;

        // The move model's six collision actors and their shapes, found and checked once a frame:
        // every Readable / Read32 is a kernel memory query (a range is two), and the follower asks
        // the map up to dozens of times a frame. Nothing else runs on the game thread between two
        // of our queries, so the pointers can't change within one FollowFrame.
        struct Actors { u32 frame, mm; u32 act[6], shape[6]; };
        Actors s_actors = {};
        bool ActorsOf(u32 mm)
        {
            ProfScope _prof(3);
            if (s_actors.frame == s_mapFrame && s_actors.mm == mm && mm != 0) return true;
            s_actors = {};
            if (!mm || !Readable(mm + 0x340, 0x18) || !Readable(mm + 0x74, 0x44)) return false;
            for (int i = 0; i < 6; i++)
            {
                const u32 a = Read32(mm + 0x340 + i * 4);
                if (!a || !Readable(a, 0x50)) continue;
                s_actors.act[i] = a;
                const u32 sh = Read32(a + 0x28);
                if (sh && Readable(sh + 0x10, 4)) s_actors.shape[i] = sh;
            }
            s_actors.frame = s_mapFrame; s_actors.mm = mm;
            return true;
        }

        // Tests: a round post of its own at x/z with radius r, in game units ("follow post X Z R", 0 = none).
        volatile float s_postX = 0, s_postZ = 0, s_postR = 0;

        // A limit on the questions per frame, whatever the reason: each one costs the game about 0.1 ms, and a follower
        // left behind asked over a hundred a frame (5 pictures a second on a slow phone). Past it a search finds
        // nothing (it is tried again later); the last checks of the frame have some of their own and then let it be.
        volatile u32 s_askLimit = 40, s_askLast = 24;   // "follow asks N M"
        u32 s_askNow = 0, s_askMax = 0, s_askCut = 0; bool s_lastChecks = false, s_askedOut = false;
        const u32 AskPlace = 120;   // placing it (once, after a door): eight ways round them, up to 95 questions for a big one behind a door

        // Push a circle (world units) out of the map; returns how far it had to move. hits: what the game
        // counted, 0 = nothing within the circle at all.
        float AskMap(float &wx, float wy, float &wz, float radius, u32 &hits)
        {
            ProfScope _prof(4);
            const u32 mm = s_player;
            hits = 1;   // can't ask: nothing to remember
            if (s_askNow >= s_askLimit + (s_lastChecks ? s_askLast : 0u)) { s_askCut++; s_askedOut = true; return s_lastChecks ? 0.0f : s_upm; }
            if (++s_askNow > s_askMax) s_askMax = s_askNow;
            if (!ActorsOf(mm)) return 0;
            u32 act[6] = {}, shape[6] = {}, hit[6] = {};
            float pos[6][3] = {}, rad[6] = {};
            for (int i = 0; i < 6; i++)
            {
                const u32 a = s_actors.act[i];
                if (!a) continue;
                act[i] = a;
                std::memcpy(pos[i], (const void *)(a + 0x30), 12);
                std::memcpy(&hit[i], (const void *)(a + 0x4C), 4);
                const u32 sh = s_actors.shape[i];
                if (sh)
                {
                    shape[i] = sh;
                    std::memcpy(&rad[i], (const void *)(sh + 0x10), 4);
                    if (rad[i] > 1.0f && rad[i] < 500.0f) std::memcpy((void *)(sh + 0x10), &radius, 4);
                    else shape[i] = 0;
                }
            }
            float in[3] = { wx, wy, wz }, out[3] = { wx, wy, wz };
            hits = ((u32 (*)(u32, const float *, float *))FnHitCnt)(mm, in, out);
            for (int i = 0; i < 6; i++)
            {
                if (!act[i]) continue;
                std::memcpy((void *)(act[i] + 0x30), pos[i], 12);
                std::memcpy((void *)(act[i] + 0x4C), &hit[i], 4);
                if (shape[i]) std::memcpy((void *)(shape[i] + 0x10), &rad[i], 4);
            }
            s_mapQueries++;
            if (s_postR > 0)
            {
                const float ex = out[0] - s_postX, ez = out[2] - s_postZ, d = std::sqrt(ex * ex + ez * ez), in2 = s_postR + radius - d;
                if (in2 > 0) { hits++; const float k = d > 0.01f ? in2 / d : 0.0f; out[0] += d > 0.01f ? ex * k : in2; out[2] += ez * k; }
            }
            const float dx = out[0] - wx, dz = out[2] - wz;
            if (!(dx == dx) || !(dz == dz)) { hits = 1; return 0; }   // NaN: ignore
            wx = out[0]; wz = out[2];
            return std::sqrt(dx * dx + dz * dz);
        }

        // Open ground: circles the game found nothing in, in this frame and the MemoFrames after it. A smaller circle
        // wholly inside one has nothing in it either, so it isn't asked. The follower asked the map dozens of times a
        // frame (6.5 ms of the 16.7 at 60 a second, Royal Avenue), nearly all of it on open ground.
        // "follow free 0|1|2": 2 asks anyway and counts where the short cut would have been wrong.
        struct FreeSpot { float x, y, z, r; u32 frame; };
        const u32 FreeMax = 6, FreeFrames = 4;
        FreeSpot s_free[FreeMax] = {};
        u32 s_freeNext = 0;
        volatile int s_freeMode = 1;
        u32 s_freeWait = 0;
        volatile u32 s_freeHits = 0, s_freeAsks = 0, s_freeWrong = 0;
        bool KnownFree(float wx, float wy, float wz, float radius)
        {
            for (const FreeSpot &f : s_free)
            {
                if (f.frame == 0 || s_mapFrame - f.frame >= FreeFrames || std::fabs(f.y - wy) > 20.0f || f.r <= radius) continue;
                const float dx = wx - f.x, dz = wz - f.z, room = f.r - radius;
                if (dx * dx + dz * dz <= room * room) return true;
            }
            return false;
        }
        // Whether nothing at all is within radius of a spot (world units); remembered when so.
        bool AskFree(float wx, float wy, float wz, float radius)
        {
            if (s_freeMode == 0) return false;
            if (KnownFree(wx, wy, wz, radius)) return true;
            s_freeAsks++;
            float x = wx, z = wz; u32 hits = 0;
            const float push = AskMap(x, wy, z, radius, hits);
            if (hits != 0 || push > 0.001f) return false;
            s_free[s_freeNext++ % FreeMax] = { wx, wy, wz, radius, s_mapFrame };
            return true;
        }
        float PushOutCircle(float &wx, float wy, float &wz, float radius)
        {
            u32 hits = 0;
            if (s_freeMode != 0 && KnownFree(wx, wy, wz, radius))
            {
                s_freeHits++;
                if (s_freeMode == 1) return 0;
                const float push = AskMap(wx, wy, wz, radius, hits);
                if (push > 0.5f) s_freeWrong++;   // half a unit = 3 mm
                return push;
            }
            return AskMap(wx, wy, wz, radius, hits);
        }

        // MapBlocked's answers, remembered for MemoFrames follower frames by spot (1 cm), heading
        // (about 1 degree) and footprint (1 cm): one frame asks the same spot several times (back-off,
        // side and camera offsets, the final check), and a follower standing still asks the same
        // ones every frame. People walking about are seen within MemoFrames. Cleared by ClearTrail.
        struct MapMemo { s32 x, z, a, s, f, b; u32 frame; float push; };
        const u32 MemoSize = 48, MemoFrames = 4;
        MapMemo s_memo[MemoSize] = {};
        u32 s_memoNext = 0;
        volatile u32 s_memoHits = 0;
        s32 Quant(float v, float k) { return (s32)std::lround(v * k); }

        // The footprint (metres, at fx/fz facing yaw) against the map: circles of its half-width
        // along its length. Returns the largest push (metres); 0 = it fits.
        float MapBlocked(float fx, float fy, float fz, float yaw, const Footprint &fp, float upm)
        {
            ProfScope _prof(5);
            if (!s_mapCheck || !s_player) return 0;
            const s32 qx = Quant(fx, 100.0f), qz = Quant(fz, 100.0f), qa = Quant(WrapPi(yaw), 57.3f);
            const s32 qs = Quant(fp.side + s_wallMargin, 100.0f), qf = Quant(fp.front, 100.0f), qb = Quant(fp.back, 100.0f);
            for (const MapMemo &m : s_memo)
                if (m.frame != 0 && s_mapFrame - m.frame < MemoFrames && m.x == qx && m.z == qz && m.a == qa && m.s == qs && m.f == qf && m.b == qb)
                { s_memoHits++; return m.push; }
            const float r = fp.side, len = fp.front + fp.back;
            const float sy = std::sin(yaw), cy = std::cos(yaw);
            int n = len > 2 * r ? (int)((len - 2 * r) / r) + 2 : 1;
            if (n > 6) n = 6;
            float worst = 0;
            s_askedOut = false;
            for (int k = 0; k < n; k++)
            {
                float along = (fp.front - fp.back) * 0.5f;
                if (n > 1) along = -fp.back + r + (len - 2 * r) * (float)k / (float)(n - 1);
                float wx = (fx + sy * along) * upm, wz = (fz + cy * along) * upm;
                const float push = PushOutCircle(wx, fy * upm, wz, (r + s_wallMargin) * upm) / upm;
                if (push > worst) worst = push;
            }
            if (s_askedOut) return worst;   // no answer of the map's: not remembered
            if (worst > 0.02f) s_mapBlocks++;
            s_memo[s_memoNext++ % MemoSize] = { qx, qz, qa, qs, qf, qb, s_mapFrame, worst };
            return worst;
        }

        // Whether the straight line between two spots (metres) crosses a wall: small circles along
        // it, from `skip` past the start. A spot wholly behind a wall gets no push of its own (14 Dec:
        // Solgaleo placed behind them on entering their house stood outside the room's front wall).
        bool LineBlocked(float x0, float z0, float x1, float z1, float y, float upm, float skip)
        {
            ProfScope _prof(6);
            if (!s_mapCheck || !s_player) return false;
            const float dx = x1 - x0, dz = z1 - z0, len = std::sqrt(dx * dx + dz * dz);
            if (len < skip + 0.05f) return false;
            // One circle round the whole of it first: nothing in there, nothing on the line.
            if (len - skip > 0.36f && AskFree((x0 + dx * (skip + len) * 0.5f / len) * upm, y * upm, (z0 + dz * (skip + len) * 0.5f / len) * upm,
                                              ((len - skip) * 0.5f + 0.11f) * upm) && s_freeMode == 1) return false;
            for (float d = skip; d <= len; d += 0.12f)
            {
                float wx = (x0 + dx * d / len) * upm, wz = (z0 + dz * d / len) * upm;
                if (PushOutCircle(wx, y * upm, wz, 0.1f * upm) / upm > 0.02f) return true;
            }
            return false;
        }

        // A step off their path (from the trail point out to the far edge of the body there) that
        // crosses anything the player can't pass. Counted for follow qa.
        volatile u32 s_sideBlocks = 0;
        bool SideBlocked(float x0, float z0, float x1, float z1, float y, float upm)
        {
            ProfScope _prof(7);
            const bool b = LineBlocked(x0, z0, x1, z1, y, upm, 0.0f);
            if (b) s_sideBlocks++;
            return b;
        }

        // Trail position at arc length s (clamped to the stored range).
        Crumb TrailAt(float s)
        {
            if (s_trailCount == 0) return { s_lastX, s_lastY, s_lastZ, 0 };
            if (s >= CrumbAt(0).s) return CrumbAt(0);
            for (u32 i = 1; i < s_trailCount; i++)
            {
                const Crumb &a = CrumbAt(i), &b = CrumbAt(i - 1);
                if (s >= a.s)
                {
                    const float len = b.s - a.s, t = len > 1e-4f ? (s - a.s) / len : 0.0f;
                    return { a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, s };
                }
            }
            return CrumbAt(s_trailCount - 1);
        }

        // The ground under a drawn spot: the height of the nearest point of their trail (ground they
        // stood on) within [s0, s1] of arc length. The target point's own height is wrong once the
        // drawn spot isn't on it (lagging down a steep path, pushed off it by the gap or a wall):
        // Rowlet sank half into the lane down to their house.
        float TrailYNear(float x, float z, float s0, float s1, float fallback)
        {
            ProfScope _prof(8);
            if (s_trailCount < 2) return fallback;
            float best = 1e9f, y = fallback;
            for (float s = s0; s <= s1; s += 0.06f)
            {
                const Crumb t = TrailAt(s);
                const float d = (t.x - x) * (t.x - x) + (t.z - z) * (t.z - z);
                if (d < best) { best = d; y = t.y; }
            }
            return y;
        }

        // The slope the player stands on, as the game found it for them (asked when a trail point is set, not every frame).
        void SlopeUnderHer(u32 player, float &gx, float &gz)
        {
            gx = gz = 0;
            if (!player || !Readable(player + FollowerRules::GroundHit, FollowerRules::GroundNormal + 12 - FollowerRules::GroundHit)) return;
            if (*(const volatile u32 *)(player + FollowerRules::GroundHit) == 0) return;   // in the air
            float n[3]; std::memcpy(n, (const void *)(player + FollowerRules::GroundNormal), sizeof n);
            FollowerRules::SlopeOf(n, gx, gz);
        }

        // The ground d metres or less from its middle, over the ground there (s_under).
        float GroundOver(float x, float z, float d, FollowerRules::Ground *at = nullptr)
        {
            const FollowerRules::Ground g = FollowerRules::GroundNear(s_trail, TrailMax, s_trailHead, s_trailCount, x, z, s_under.s - d - 0.4f, s_under.s + d + 0.4f);
            if (at) *at = g;
            return g.ok ? g.Height() - s_under.Height() : 0.0f;
        }

        void ClearTrail(float x, float y, float z, float gx = 0, float gz = 0)
        {
            for (FreeSpot &f : s_free) f.frame = 0;
            for (MapMemo &m : s_memo) m.frame = 0;   // placed somewhere new: the map is asked afresh
            s_trailHead = 0; s_trailCount = 0; s_headS = 0;
            s_trail[0] = { x, y, z, 0, gx, gz }; s_trailHead = 1; s_trailCount = 1;
            s_capF = 1e9f; s_capHead = -1e9f; s_restHave = false; s_backAge = 0; s_heldBack = {}; s_heldNear = {};
            s_settled = false; s_setStep = -1;   // its stop spot was an arc of the old trail
        }

        // Motions go straight to the PokeModel: ChangeAnimationDirect(this, id, force) 0x44A9D4
        // checks id < count (+0x12AC) and that the motion exists (+0x12B0 table), so a missing one
        // is a no-op instead of the crash the trial's own pack gave (PlayAnim 2 on Rowlet).
        const u32 FnChangeAnim = 0x44A9D4;
        u32 SlotModelOf(u32 trial, u32 slot);
        // The model's own current motion (+0x12B8). A request for a motion that isn't loaded yet is
        // a silent no-op: the follower then kept its idle for good while we believed it walked and
        // ran (QA pass 1: 10 of 76 loads slid along as a statue; reloading fixed it). So the
        // request is repeated each frame until the model really plays it.
        volatile u32 s_qaAnimMiss = 0;
        // Why a frame of each gait (0 idle, 1 walk, 2 run, 3 other) gave no QA sample: not out, idle level unknown, no lowest joint.
        u32 s_qaSkip[4][3] = {};
        u32 s_qaLowWhy[5] = {};   // no node/joints, joint count, joints unreadable, no joint off the root, root/scale out of range
        void PlayAnimOnce(u32 trial, s32 anim)
        {
            const u32 m = SlotModelOf(trial, (u32)s_trackSlot), pm = m ? Read32(m + 0x20) : 0;
            if (!pm || !Readable(pm + 0x12AC, 0x10)) return;
            const s32 playing = (s32)*(const volatile s8 *)(pm + 0x12B8);
            if (anim == s_curAnim && playing == anim) return;
            if (playing != anim)
            {
                ((void (*)(u32, s32, bool))FnChangeAnim)(pm, anim, false);
                if ((s32)*(const volatile s8 *)(pm + 0x12B8) != anim) s_qaAnimMiss++;
            }
            if (anim != s_curAnim) { s_curAnim = anim; s_animMade++; s_animAge = 0; }
        }

        u32 SlotModelOf(u32 trial, u32 slot);
        void FollowFrame(u32 trial)
        {
            ProfScope _prof(0);
            s_mapFrame++; s_askNow = 0; s_lastChecks = false;
            const u32 m = SlotModelOf(trial, (u32)s_trackSlot), pm = m ? Read32(m + 0x20) : 0;
            const WhereState w = ReadWhere();
            if (!pm || !Readable(pm, 8) || !w.valid) return;
            // One bad position would stay in their speed for good, and the follower in its ball.
            if (!std::isfinite(w.x) || !std::isfinite(w.y) || !std::isfinite(w.z)) return;
            const u64 now = svcGetSystemTick();
            float dt = s_lastTick ? (float)(now - s_lastTick) / 268111856.0f : 1.0f / 30.0f;
            s_lastTick = now;
            if (dt > 0.1f) dt = 0.1f;
            if (dt < 0.001f) return;   // a second call in one frame
            s_qaCalls++;
            const float upm = s_upm;
            const float x = w.x / upm, y = w.y / upm, z = w.z / upm;   // metres
            s_player = w.player;
            // Round where it is, wide enough for what this frame will ask about; near a wall not again for 4 frames.
            if (s_mapCheck && s_freeMode != 0 && s_rec == Rec::Out && (s32)(s_mapFrame - s_freeWait) >= 0 &&
                !AskFree(s_px * upm, s_py * upm, s_pz * upm, (1.5f + s_rMon) * upm)) s_freeWait = s_mapFrame + 4;
            if (s_probeR > 0)
            {
                // follow probe R: from the player, 16 directions (0 = +z, clockwise from above), the
                // first distance out to 3 m where a circle of radius R is pushed, and by how much.
                std::string o = Utils::Format("follow probe r %.2f at %.2f %.2f:", s_probeR, x, z);
                for (int d = 0; d < 16; d++)
                {
                    const float a = d * 3.14159265f / 8.0f;
                    float hit = 0, pushed = 0;
                    for (float r = 0.25f; r <= 3.0f && hit == 0; r += 0.25f)
                    {
                        float wx = (x + std::sin(a) * r) * upm, wz = (z + std::cos(a) * r) * upm;
                        const float p = PushOutCircle(wx, y * upm, wz, s_probeR * upm) / upm;
                        if (p > 0.02f) { hit = r; pushed = p; }
                    }
                    o += hit > 0 ? Utils::Format(" %d:%.2f/%.2f", d, hit, pushed) : Utils::Format(" %d:-", d);
                }
                {
                    // The follower against them and the camera: its offset along screen-up (+: farther
                    // from the camera than them) and screen-right, and the push its body gets where it is.
                    const float ux = std::sin(s_camOff), uz = -std::cos(s_camOff), rx = -uz, rz = ux;
                    const float dx = s_px - x, dz = s_pz - z;
                    float fx = s_px * upm, fz = s_pz * upm;
                    const float pushF = PushOutCircle(fx, s_py * upm, fz, s_fp.side * upm) / upm;
                    o += Utils::Format(" | follower up %+.2f right %+.2f (m) side %.2f lift %.2f push %.2f cam %.0f", dx * ux + dz * uz, dx * rx + dz * rz, s_fp.side, s_lift / upm, pushF, s_camOff * 57.3f);
                }
                s_probeOut = o; s_probeR = 0;
            }
            s_pmNow = pm;
            s_animAge += dt;
            s_curLowOk = false;
            {
                // Grounding: the lowest joint of the posed skeleton, relative to the model's root
                // joint (the field "run" motions of many species drop the whole skeleton below the
                // root, which sank them into the ground while running).
                const u32 node = Readable(pm + 4, 4) ? Read32(pm + 4) : 0;
                // ModelInstanceNode: +0x10 the joint array (0x10C each, world matrix at +0x48),
                // +0xD0 the joint count. One range check for all of them (each check is a syscall).
                const u32 j0 = node && Readable(node + 0x10, 0xC4) ? Read32(node + 0x10) : 0;
                const u32 jn = j0 ? Read32(node + 0xD0) : 0;
                if (!j0) s_qaLowWhy[0]++; else if (!(jn > 0 && jn <= 256)) s_qaLowWhy[1]++; else if (!Readable(j0, jn * 0x10C)) s_qaLowWhy[2]++;
                if (j0 && jn > 0 && jn <= 256 && Readable(j0, jn * 0x10C))
                {
                    const u32 vt = Read32(j0);
                    float y0; std::memcpy(&y0, (const void *)(j0 + 0x64), 4);
                    // World matrix (3x4, rows) at +0x48: translation x +0x54, y +0x64, z +0x74.
                    float x0, z0; std::memcpy(&x0, (const void *)(j0 + 0x54), 4); std::memcpy(&z0, (const void *)(j0 + 0x74), 4);
                    const float syw = std::sin(s_yaw), cyw = std::cos(s_yaw);
                    float lat0 = 9e9f, lat1 = -9e9f, al0 = 9e9f, al1 = -9e9f, up1 = -9e9f;
                    // The three lowest joints: a lowest joint far below all the others is no part
                    // of the body on the ground (Grimer's walk drops one joint, 100 units under
                    // a body 120 tall whose other 66 joints stay within 2 of the root: it floated a
                    // body height up; Rayquaza, Gyarados, Lunala rose the same way while running).
                    float low[LowKeep]; u32 lowJ[LowKeep]; u32 n = 0;
                    for (u32 k = 0; k < LowKeep; k++) { low[k] = 9e9f; lowJ[k] = 0; }
                    for (u32 j = j0; n < jn && *(const volatile u32 *)j == vt; j += 0x10C, n++)
                    {
                        float yy; std::memcpy(&yy, (const void *)(j + 0x64), 4);
                        if (n > 0)
                        {
                            float xx, zz; std::memcpy(&xx, (const void *)(j + 0x54), 4); std::memcpy(&zz, (const void *)(j + 0x74), 4);
                            const float dx = xx - x0, dz = zz - z0, la = dx * cyw - dz * syw, al = dx * syw + dz * cyw;
                            if (la > -1e5f && la < 1e5f && al > -1e5f && al < 1e5f)
                            {
                                lat0 = la < lat0 ? la : lat0; lat1 = la > lat1 ? la : lat1;
                                al0 = al < al0 ? al : al0; al1 = al > al1 ? al : al1;
                                up1 = yy - y0 > up1 ? yy - y0 : up1;
                            }
                        }
                        // Joint 0 is the root; helpers that never leave the root (locators) sit exactly on it.
                        if (!(n > 0 && std::fabs(yy - y0) > 0.02f) || !(yy < low[LowKeep - 1])) continue;
                        u32 k = LowKeep - 1;
                        for (; k > 0 && yy < low[k - 1]; k--) { low[k] = low[k - 1]; lowJ[k] = lowJ[k - 1]; }
                        low[k] = yy; lowJ[k] = n;
                    }
                    s_jointN = n;
                    float sc; std::memcpy(&sc, (const void *)(node + 0x2C), 4);
                    s_jOk = lat1 >= lat0 && al1 >= al0 && sc > 0.0001f && sc < 10.0f && x0 > -1e7f && x0 < 1e7f && z0 > -1e7f && z0 < 1e7f;
                    if (s_jOk)
                    {
                        s_jLat[0] = lat0 / sc; s_jLat[1] = lat1 / sc; s_jAl[0] = al0 / sc; s_jAl[1] = al1 / sc;
                        if (s_rec == Rec::Out && s_jLat[1] - s_jLat[0] > s_jWMax) s_jWMax = s_jLat[1] - s_jLat[0];
                        if (s_rec == Rec::Out)
                        {
                            s_dLat[0] = std::min(s_dLat[0], s_jLat[0]); s_dLat[1] = std::max(s_dLat[1], s_jLat[1]);
                            s_dAl[0] = std::min(s_dAl[0], s_jAl[0]); s_dAl[1] = std::max(s_dAl[1], s_jAl[1]);
                            s_dUp = std::max(s_dUp, up1 / sc);
                        }
                    }
                    // A few lowest joints far below all the others are no part of the body on the
                    // ground: Grimer's walk drops two joints 100 units under a body 120
                    // tall whose other 65 joints stay within 2 of the root, and it floated a body
                    // height up. Up to LowKeep - 2 of them are set aside when a gap of a quarter of
                    // the model's height (its own box, times the node scale like the joints)
                    // separates them from the rest. A whole skeleton dropping (Rowlet's run) has no
                    // such gap.
                    u32 skip = 0;
                    {
                        float box[8]; std::memcpy(box, (const void *)(node + 0x7C), sizeof box);
                        const float bh = (box[5] - box[1]) * (sc > 0.0001f && sc < 10.0f ? sc : 1.0f);
                        if (s_outlierOn && bh > 0.001f && bh < 1e6f)
                            for (u32 k = 0; k + 2 < LowKeep; k++)
                                if (low[k + 1] < 9e8f && low[k + 1] - low[k] > OutlierFrac * bh) skip = k + 1;
                    }
                    float lo = low[skip];
                    s_lowJ = lowJ[skip];
                    s_lowSkipped = skip;
                    if (skip) s_qaOutlier++;
                    if (!(lo < 9e8f)) s_qaLowWhy[3]++;
                    else if (!(y0 > -1e6f && y0 < 1e6f && sc > 0.0001f && sc < 10.0f)) s_qaLowWhy[4]++;
                    if (lo < 9e8f && y0 > -1e6f && y0 < 1e6f && sc > 0.0001f && sc < 10.0f)
                    {
                        // In model units (the node's scale out), so the recall shrink or a size
                        // change doesn't skew what's learned.
                        const float rel = (lo - y0) / sc;
                        s_curScale = sc;
                        s_curLow = rel; s_curLowOk = true;
                        if (s_curAnim >= 0 && s_curAnim < 4)
                        {
                            if (rel < s_boxLo[s_curAnim]) s_boxLo[s_curAnim] = rel;
                            if (rel > s_boxHi[s_curAnim]) s_boxHi[s_curAnim] = rel;
                        }
                        if (s_curAnim == s_animRun) s_relRing[s_relN++ % 32] = rel;
                        if (s_curAnim == s_animWalk) s_walkRing[s_walkN++ % 32] = rel;
                        // Learn each motion's lowest point once its blend-in is over.
                        GroundEntry &g = GroundFor(s_gSpecies, s_gForm);
                        if (s_curAnim >= 0 && s_curAnim < 8 && s_animAge > 0.4f && s_rec == Rec::Out)
                        {
                            if (!g.have[s_curAnim] || rel < g.lo[s_curAnim]) g.lo[s_curAnim] = rel;
                            g.have[s_curAnim] = true;
                        }
                    }
                }
            }
            s_fp = FootprintOf(pm, upm);
            if (s_fp.valid && !s_sizeCapDone)
            {
                // The size cap (see SizeFor), once the model's box is known.
                const float *b = s_boxRaw;
                float m = b[4] - b[0]; if (b[5] - b[1] > m) m = b[5] - b[1]; if (b[6] - b[2] > m) m = b[6] - b[2];
                m *= s_scale / upm;
                if (m > s_sizeMaxDim) { s_scale *= s_sizeMaxDim / m; s_fp = FootprintOf(pm, upm); }
                s_sizeCapDone = true;
            }
            if (s_fp.valid)
            {
                // The follow gap is measured from the follower's front (it walks behind facing the player).
                const float r = s_fp.front > s_fp.side ? s_fp.front : s_fp.side;
                s_rMon = r < 0.1f ? 0.1f : r > 1.5f ? 1.5f : r;
            }

            // Player speed (m/s), smoothed; a jump over 3 m in a frame is a warp.
            const float jx = x - s_lastX, jz = z - s_lastZ, jump = std::sqrt(jx * jx + jz * jz);
            if (jump > 0.002f && jump < 0.5f) { s_mvX = jx / jump; s_mvZ = jz / jump; }
            s16 stX = 0, stY = 0; ButtonsGameStick(stX, stY);
            {
                // The camera: stick held well over (not a wall slide: the player moves at least 2 m/s).
                const s16 sx = stX, sy = stY;
                if ((float)sx * sx + (float)sy * sy > 110.0f * 110.0f && jump > 0.002f && jump < 0.5f && jump / dt > 2.0f)
                {
                    const float measured = WrapPi(std::atan2(jx, -jz) - std::atan2((float)sx, (float)sy));
                    const float err = WrapPi(measured - s_camOff);
                    if (!s_camKnown) { s_camOff = measured; s_camKnown = true; }
                    else if (std::fabs(err) < 0.5f) { s_camOff = WrapPi(s_camOff + 0.2f * err); s_camCandN = 0; }
                    else
                    {
                        if (s_camCandN > 0 && std::fabs(WrapPi(measured - s_camCand)) < 0.3f) s_camCandN++;
                        else { s_camCand = measured; s_camCandN = 1; }
                        if (s_camCandN >= 10) { s_camOff = s_camCand; s_camCandN = 0; }
                    }
                }
            }
            // Where they are about to go (see s_intentMin): the stick turned into the world by the camera
            // learned above (its angle + s_camOff is the way they then move, x = sin, z = -cos).
            // Unknown camera or the stick at rest: their last motion (s_mvX/Z).
            bool intent = false; float inX = s_mvX, inZ = s_mvZ;
            if (s_camKnown && (float)stX * stX + (float)stY * stY > s_intentMin * s_intentMin)
            {
                const float th = std::atan2((float)stX, (float)stY) + s_camOff;
                inX = std::sin(th); inZ = -std::cos(th); intent = true;
            }
            // They stand: no step this frame (under 0.1 m/s) and the stick at rest. From their steps, not
            // s_vPlayer: that is smoothed and only reads 0 some 0.6 s after a run.
            s_herStill = (jump < 0.1f * dt && !intent) ? s_herStill + dt : 0.0f;
            const bool warp = s_placed && jump > 3.0f;
            s_lastX = x; s_lastY = y; s_lastZ = z;
            if (s_placed && !warp && jump > 0.002f) { s_moveDist += jump * upm; s_moveTime += dt; }

            if (!s_placed || warp)
            {
                const u32 limit = s_askLimit; if (limit < AskPlace) s_askLimit = AskPlace;
                float gx, gz; SlopeUnderHer(w.player, gx, gz);
                ClearTrail(x, y, z, gx, gz);
                const float yr = (float)w.yaw * 3.14159265f / 180.0f;
                s_dist = s_rPlayer + s_rMon + s_gap0;
                // Start just behind the player: seed the trail with a straight line behind them. Not
                // through a wall (just inside a door, behind them is outside the room): the first
                // way round from behind that is open and fits, else it stays in its ball until they
                // have walked somewhere real.
                const float back = s_dist * 1.5f;
                static const float turns[8] = { 0, 0.785f, -0.785f, 1.571f, -1.571f, 2.356f, -2.356f, 3.1416f };
                int pick = -1;
                for (int i = 0; i < 8 && pick < 0; i++)
                {
                    const float a = yr + 3.14159265f + turns[i], sa = std::sin(a), ca = std::cos(a);
                    if (!LineBlocked(x, z, x + sa * back, z + ca * back, y, upm, 0.25f) &&
                        MapBlocked(x + sa * s_dist, y, z + ca * s_dist, WrapPi(a + 3.14159265f), s_fp, upm) <= 0.03f)
                        pick = i;
                }
                s_askLimit = limit; s_askNow = 0;
                if (pick >= 0)
                {
                    const float a = yr + 3.14159265f + turns[pick];
                    const float bx = std::sin(a) * back, bz = std::cos(a) * back;
                    ClearTrail(x + bx, y + (s_fixSlope ? FollowerRules::RiseAt(gx, gz, bx, bz, back) : 0.0f), z + bz, gx, gz);
                    s_trail[s_trailHead] = { x, y, z, back, gx, gz };
                    s_trailHead = (s_trailHead + 1) % TrailMax; s_trailCount++; s_headS = back;
                    s_f = s_headS - s_dist;
                    s_yaw = WrapPi(a + 3.14159265f);
                    if (pick > 0) Ev("placed %d deg round (wall behind)", (int)(turns[pick] * 57.3f));
                }
                else
                {
                    s_headS = 0; s_f = 0; s_yaw = yr;
                    s_rec = Rec::Away; s_recT = 0; FollowerRules::CalmInBall(s_calm); ((void (*)(u32, bool))FnSetVisible)(pm, false);
                    Ev("placed in its ball (walls all round)");
                }
                s_vf = 0; s_vPlayer = 0; s_prevSHead = s_headS;
                const Crumb c = TrailAt(s_f);
                s_px = c.x; s_py = c.y; s_pz = c.z;
                s_rise = 0; s_slopeOk = s_under.ok = false;
                s_placed = true; s_haveGood = false; s_haveTol = false; s_sincePlace = 0; s_netN = 0;
                if (warp) s_respawns++;
            }
            s_sincePlace += dt;

            // Trail: a crumb every 0.12 m.
            const Crumb &last = CrumbAt(0);
            const float cx = x - last.x, cy = y - last.y, cz = z - last.z;
            const float step = std::sqrt(cx * cx + cz * cz);
            float headSpeed = 0;
            if (step >= 0.12f)
            {
                s_headS += std::sqrt(cx * cx + cy * cy * 0.0f + cz * cz);
                // The slope halfway from the last point's: no jump at the edge of a piece of ground.
                float gx, gz; SlopeUnderHer(w.player, gx, gz);
                float mx = last.gx, mz = last.gz;
                FollowerRules::EaseTo(mx, gx, 0.5f); FollowerRules::EaseTo(mz, gz, 0.5f);
                s_trail[s_trailHead] = { x, y, z, s_headS, mx, mz };
                s_trailHead = (s_trailHead + 1) % TrailMax;
                if (s_trailCount < TrailMax) s_trailCount++;
            }
            // The player's distance from the newest crumb also counts (no lag of one crumb).
            const float sHead = s_headS + std::sqrt(((x - CrumbAt(0).x) * (x - CrumbAt(0).x)) + ((z - CrumbAt(0).z) * (z - CrumbAt(0).z)));
            // Player speed along the trail, from the head's arc length (smoothed, half-life 0.1 s).
            headSpeed = (sHead - s_prevSHead) / dt;
            if (headSpeed < 0) headSpeed = 0;
            s_prevSHead = sHead;
            s_vPlayer += (headSpeed - s_vPlayer) * Alpha(dt, 0.1f);
            if (s_vPlayer < 0.05f) s_vPlayer = 0;
            // Where they'll be drawn this frame (see s_lead); every gap check below uses it.
            const float lk = jump < 0.5f ? s_lead : 0.0f;
            const float xl = x + jx * lk, zl = z + jz * lk;

            // Follow distance: grows with speed; damped (half-life 0.4 s).
            // On their trail it faces them along the path, so its front is what sits behind them (Crobat's
            // 2 m of wings had put it 2.2 m back); off it, the larger of front and side.
            const float rGap = s_onTrail && s_fp.valid ? (s_fp.front < 0.1f ? 0.1f : s_fp.front > 1.5f ? 1.5f : s_fp.front) : s_rMon;
            const float dWant = s_rBody + rGap + s_gap0 + (s_onTrail ? 0.0f : s_tgap * s_vPlayer);
            s_dist += (dWant - s_dist) * Alpha(dt, 0.4f);

            // Oldest stored arc: the follower can't be behind it.
            const float sOld = CrumbAt(s_trailCount - 1).s;
            if (s_f < sOld) s_f = sOld;

            // Teleport: too far behind (10 m along the trail).
            float err = (sHead - s_dist) - s_f;
            // Its place on their trail can run on without it: its body stood behind a post while that place was up with
            // them, so nothing here saw it left behind, and every check of the way to it grew with the distance (over
            // a hundred questions a frame: 5 pictures a second). How far off its place it is counts as behind.
            {
                // Also from a stop spot it can't reach: one was chosen and lost again every second, which began the count anew.
                const Crumb at = TrailAt(s_f);
                const float ox = s_px - (s_settled ? s_setX : at.x), oz = s_pz - (s_settled ? s_setZ : at.z), off = std::sqrt(ox * ox + oz * oz);
                s_offPlace = s_fixHeld && s_onTrail && s_rec == Rec::Out && !s_aside && s_hop <= 0 && off > 1.2f + 2.0f * s_rMon ? off : 0.0f;
                if (s_offPlace > s_offMost) s_offMost = s_offPlace;
            }
            const float lag = err + s_offPlace, gotTo = s_f - s_offPlace;
            // follower_ball: 10 m behind (they outran it: a Ride Pokémon, a long run) it goes
            // back into its ball and comes out behind them, instead of a visible jump of up to 10 m.
            if (lag > 10.0f && s_fixBall && (s_rec == Rec::Out || s_rec == Rec::Going))
            {
                if (s_rec == Rec::Out && !s_recallNow) { s_recallNow = true; Ev("10 m behind: back into its ball"); }
            }
            // Held back by a gap it doesn't fit through while they run on (a Martial Artist beside a flower bed on
            // Royal Avenue: Dartrix stood there until 10 m). Out of the picture it skips just the tight place: on to
            // the first spot of their trail past it that has room and is out of the picture too, and runs up from there.
            else if (s_fixHeld && s_rec == Rec::Out && !s_recallNow && FollowerRules::HeldStep(s_heldBack, gotTo, lag, dt) && OffScreen(s_px, s_pz, x, z, s_rMon))
            {
                // The first with all the room it needs, else the roomiest (they run along a wall), the furthest of
                // those about as good: the first of them lay 0.6 m on, still beside what held it.
                float to = -1, least = 0.45f;
                for (float sF = gotTo + 0.6f; sF < sHead - s_dist - 0.5f && least > 0.03f; sF += 0.4f)
                {
                    const Crumb c = TrailAt(sF), n = TrailAt(sF + 0.2f);
                    if (!OffScreen(c.x, c.z, x, z, s_rMon)) break;
                    const float mb = MapBlocked(c.x, c.y, c.z, std::atan2(n.x - c.x, n.z - c.z), s_fp, upm);
                    if (mb < least + 0.05f) { if (mb < least) least = mb; to = sF; }
                }
                if (to > 0)
                {
                    const Crumb c = TrailAt(to), n = TrailAt(to + 0.2f);
                    if (++s_heldBacks <= 5) s_log.Say("follower: species %u held back %.1f m in a tight place in zone %u, %.1f m skipped", (unsigned)s_gSpecies, (double)lag, (unsigned)w.zone, (double)(to - gotTo));
                    Ev("held back %.1f m: %.1f m skipped", lag, to - gotTo);
                    s_f = to; s_px = c.x; s_py = c.y; s_pz = c.z; s_yaw = std::atan2(n.x - c.x, n.z - c.z);
                    s_vf = s_vPlayer; err = (sHead - s_dist) - s_f; s_capHead = -1e9f; s_backAge = 0; s_haveGood = false; s_haveTol = false; s_blockT = 0; s_trailBlockT = 0;
                }
            }
            else if (lag > 10.0f)
            {
                s_f = sHead - s_dist; s_vf = 0; err = 0; s_respawns++; Ev("teleport (10 m behind)");
                const Crumb c = TrailAt(s_f); s_px = c.x; s_py = c.y; s_pz = c.z;
            }

            // Held back close by, in view: they ran past somebody (the Martial Artist on Royal Avenue) and stopped two
            // steps further on, and it stood on his other side for good. Something of the map on their trail between
            // the two, and room where it belongs: back into its ball, and out there.
            if (s_fixHeld && s_onTrail && s_rec == Rec::Out && !s_recallNow && s_hop <= 0 && !s_aside && s_sincePlace > 1.0f)
            {
                const float ax = x - s_nearX, az = z - s_nearZ, fx = s_px - x, fz = s_pz - z;
                if (s_nearSet && ax * ax + az * az > FollowerRules::NearAgain * FollowerRules::NearAgain) s_nearSet = false;
                if (FollowerRules::HeldStep(s_heldNear, gotTo, lag, dt, FollowerRules::NearGap, FollowerRules::NearTime, 0.5f) && !s_nearSet &&
                    FollowerRules::CalmMayGo(s_calm) && std::sqrt(fx * fx + fz * fz) > s_dist + 0.3f)
                {
                    const float goal = sHead - s_dist;
                    auto tight = [&](float sF)
                    {
                        const Crumb c = TrailAt(sF), n = TrailAt(sF + 0.2f), o = TrailAt(sF - 0.2f);
                        return MapBlocked(c.x, c.y, c.z, std::atan2(n.x - o.x, n.z - o.z), s_fp, upm);
                    };
                    // Room where it belongs, by the same rule as for coming out: with less it went into its ball and
                    // stayed there for as long as they stood. Off its own place something keeps it from there for sure.
                    const Crumb g = TrailAt(goal);
                    const float room = tight(goal);
                    float worst = 0;
                    const bool fits = room <= 0.03f && Clearance(xl, zl, g.x, g.z, std::atan2(x - g.x, z - g.z), s_fp) >= s_clear &&
                                      !LineBlocked(x, z, g.x, g.z, y, upm, 0.25f);
                    for (float sF = gotTo + 0.2f; fits && s_offPlace <= 0 && sF < goal && sF < gotTo + 2.5f; sF += 0.25f) { const float mb = tight(sF); if (mb > worst) worst = mb; }
                    const bool between = fits && (s_offPlace > 0 || worst > room + 0.05f);
                    static u32 s_nearNo = 0;
                    if (!between && s_nearNo++ < 200) Ev("held back %.1f m close by, stays (room %.2f, on the way %.2f)", lag, room, worst);
                    if (between)
                    {
                        s_nearSet = true; s_nearX = x; s_nearZ = z; s_recallNow = true;
                        if (++s_nearBacks <= 5) s_log.Say("follower: species %u held back %.1f m close by in zone %u, into its ball", (unsigned)s_gSpecies, (double)lag, (unsigned)w.zone);
                        Ev("held back %.1f m close by: into its ball", lag);
                    }
                }
            }
            else s_heldNear.t = 0;

            // Their stop spot is held only while they stand (see s_settled): they walked on (15 cm from
            // where they stood; not s_vPlayer, still over 0.3 m/s half a second after a run stops),
            // or something else now owns its position.
            if (s_settled || s_setStep >= 0)
            {
                const float hx = x - s_setHerX, hz = z - s_setHerZ;
                if (!s_settleOn || !s_onTrail || s_rec != Rec::Out || s_hop > 0 || hx * hx + hz * hz > 0.15f * 0.15f ||
                    (!s_settled && s_herStill <= 0))
                {
                    // A big one walks on beside-behind them from where it stood, on that side, not
                    // eased over from the side it had before the stop (across behind them).
                    if (s_settled) { s_sideSign = 0; s_sideFromDrawn = true; }
                    s_settled = false; s_setStep = -1;
                }
            }
            // The player turns back and walks at it: it steps aside off their path (the side it is already
            // on), waits while they pass, then falls in behind (the shortcut below). Like a dog
            // letting its owner by, instead of backing off ahead of them or circling round them.
            if (s_asideRetry > 0) s_asideRetry -= dt;
            if (s_asideOn && s_onTrail && s_rec == Rec::Out && s_hop <= 0)
            {
                // Measured along their way: where the stick sends them (see intent), else their last
                // motion. From a stop the player turns and sets off within a few frames; waiting for their
                // steps (s_vPlayer over 0.3 and s_mvX/Z flipped) started the step aside with them
                // already on it (realspeed-7, 17 Dec: Snorlax, Lunala, Gastly, Charizard...).
                const float wx = inX, wz = inZ;
                const bool going = intent || s_vPlayer > 0.3f;
                const float gx = s_px - x, gz = s_pz - z;
                const float along = wx * gx + wz * gz, lat = wx * gz - wz * gx;
                const float qx = -wz, qz = wx;
                // How far off their line its body must be: their body and stride, its own reach across
                // their way (as it faces now, and facing them, which it turns to while it waits), and
                // the clearance. Its bounding radius (s_rMon, up to 1.5 m) asked a big body for a
                // wider step than its body needs, so a sign or a hedge more often blocked both
                // sides and it stayed in their way (code review of the realspeed-7 reversals).
                const float yHer0 = std::atan2(x - s_px, z - s_pz);
                const float across = std::max(std::max(Reach(s_yaw, s_fp, qx, qz), Reach(s_yaw, s_fp, -qx, -qz)),
                                              std::max(Reach(yHer0, s_fp, qx, qz), Reach(yHer0, s_fp, -qx, -qz)));
                const float need = s_rBody + s_stride + across + s_clear + 0.05f;
                // Its near end ahead of them, not its centre: for a long body (Wailord, Solgaleo, Lunala)
                // waiting a body length behind them, the centre is far beyond the reach while its
                // front is already in their way.
                const float nearEnd = along - Reach(s_yaw, s_fp, -wx, -wz);
                if (!s_aside && s_asideRetry <= 0 && going && along > 0.15f && nearEnd < s_rBody + 0.9f + 0.6f * s_vPlayer && std::fabs(lat) < need)
                {
                    s_asideRetry = 0.1f;   // no free side: asked again a few frames on, not every frame (map checks)
                    for (int k = 0; k < 2 && !s_aside; k++)
                    {
                        const float sg = (lat >= 0 ? 1.0f : -1.0f) * (k ? -1.0f : 1.0f);
                        // Straight out to the side (no further ahead of them), just far enough.
                        const float shift = (lat >= 0 ? 1.0f : -1.0f) == sg ? need - std::fabs(lat) : need + std::fabs(lat);
                        const float ax = s_px + qx * sg * shift, az = s_pz + qz * sg * shift;
                        // Clear with the facing it has and the one it turns to (toward them): Haunter
                        // turned at its spot beside Kukui and grazed him 5 cm (15 Dec).
                        const float yHer = std::atan2(x - ax, z - az);
                        if (MapBlocked(ax, s_py, az, s_yaw, s_fp, upm) <= 0.01f && MapBlocked(ax, s_py, az, yHer, s_fp, upm) <= 0.01f &&
                            !LineBlocked(s_px, s_pz, ax, az, s_py, upm, 0.0f) && InFrame(ax, az, x, z))
                        {
                            s_aside = true; s_asideX = ax; s_asideZ = az; s_asideT = 0; s_asides++; s_asideLX = s_px; s_asideLZ = s_pz; s_asideStrain = 0; s_asideIdle = 0;
                            s_settled = false; s_setStep = -1;   // the step aside owns its spot now
                            if (s_asides < 50) Ev("step aside %+.0f (%.2f m ahead of her, %.2f off her line%s)", sg, along, lat, intent && s_vPlayer <= 0.3f ? ", stick" : "");
                        }
                    }
                }
                if (s_aside)
                {
                    s_asideT += dt;
                    // Straining (moving under a tenth of its pace for 0.4 s): that spot won't have it.
                    const float mvd = std::sqrt((s_px - s_asideLX) * (s_px - s_asideLX) + (s_pz - s_asideLZ) * (s_pz - s_asideLZ));
                    s_asideStrain = (mvd < 0.6f * dt) ? s_asideStrain + dt : 0.0f;
                    s_asideLX = s_px; s_asideLZ = s_pz;
                    const bool arrived = (s_px - s_asideX) * (s_px - s_asideX) + (s_pz - s_asideZ) * (s_pz - s_asideZ) < 0.05f * 0.05f;
                    // Done once they have stood a moment with the stick at rest (a step aside begun from
                    // the stick starts with the player still standing, so not at once on s_vPlayer 0).
                    s_asideIdle = going ? 0.0f : s_asideIdle + dt;
                    if (along < -0.5f * s_rMon || s_asideIdle > 0.3f || s_asideT > 3.0f || std::fabs(lat) > need + 1.0f || (!arrived && s_asideStrain > 0.4f))
                    { if (!arrived && s_asideStrain > 0.4f) Ev("step aside: strained, given up"); s_aside = false; s_asideStrain = 0; }
                }
            }
            else s_aside = false;
            const float sPrev = s_f;

            // Speed controller.
            const float vMax = 1.3f * s_runSpeed;
            float vCmd = s_vPlayer + s_k * err;
            if (vCmd < 0) vCmd = 0;
            if (vCmd > vMax) vCmd = vMax;
            const float arrive = err > 0 ? std::sqrt(2.0f * s_adec * err) : 0.0f;
            if (vCmd > arrive) vCmd = arrive;
            // Small ones start and stop quicker, big ones slower.
            const float aAcc = s_rMon > 0.6f ? 6.0f : s_rMon < 0.3f ? 12.0f : s_aacc;
            const float aDec = s_rMon > 0.6f ? 5.0f : s_rMon < 0.3f ? 10.0f : s_adec;
            if (vCmd > s_vf + aAcc * dt) vCmd = s_vf + aAcc * dt;
            if (vCmd < s_vf - aDec * dt) vCmd = s_vf - aDec * dt;
            if (vCmd < 0) vCmd = 0;
            s_vf = vCmd;
            s_f += s_vf * dt;
            if (s_aside) { if (s_f > sPrev) s_fBack[0]++; s_f = sPrev; s_vf = 0; }
            // A spot found too tight (below) stays the limit until the player moves on: without it
            // a wide body (Toucannon, Crobat, Exeggutor by the fence) backed off, the speed control
            // brought it forward to the same tight spot, it backed off again... and never stood still.
            // ...but a cap far back along their trail is no tight spot beside them any more: it parked
            // followers 2-3 lengths back at the house corner for good (realspeed-5). Let it close in.
            if (s_capOn && sHead - s_capF > s_dist + 1.5f) s_capHead = -1e9f;
            if (s_capOn && sHead - s_capHead < 0.05f && s_f > s_capF)
            {
                s_f = s_capF; s_fBack[1]++;
                if (s_vf > s_vPlayer) s_vf = s_vPlayer;
            }
            if (s_f > sHead - (s_rBody + s_rMon + 0.05f)) { s_f = sHead - (s_rBody + s_rMon + 0.05f); s_fBack[2]++; }

            // Their trail doubled back (a U-turn, or a loop): the spot the follow distance behind them
            // is near in a straight line but far along the trail. Walking the trail there would take
            // it away from them first (14 Dec owner review: it didn't track). Skip ahead along the
            // trail to that spot when the way to it is clear; the drawn position walks over.
            if (s_onTrail && s_rec == Rec::Out && s_hop <= 0 && !s_settled)
            {
                const float sT = sHead - s_dist, arc = sT - s_f;
                if (arc > 0.8f)
                {
                    const Crumb t = TrailAt(sT);
                    const float sx = t.x - s_px, sz = t.z - s_pz, straight = std::sqrt(sx * sx + sz * sz);
                    // Not through them: while they're between, it waits aside (above) until they have passed.
                    // Through them: on the way it would pass much closer to them than where it starts
                    // or ends (both already the follow distance or so from them).
                    const float vx = t.x - s_px, vz = t.z - s_pz, vl2 = vx * vx + vz * vz;
                    float u = vl2 > 1e-6f ? ((x - s_px) * vx + (z - s_pz) * vz) / vl2 : 0;
                    u = u < 0 ? 0 : u > 1 ? 1 : u;
                    const float cx = s_px + vx * u - x, cz = s_pz + vz * u - z;
                    const float d0 = std::sqrt((s_px - x) * (s_px - x) + (s_pz - z) * (s_pz - z)), d1 = std::sqrt((t.x - x) * (t.x - x) + (t.z - z) * (t.z - z));
                    const bool through = std::sqrt(cx * cx + cz * cz) < 0.8f * (d0 < d1 ? d0 : d1);
                    // The line last: it was asked every frame of a follower left behind, up to 80 questions for 10 m.
                    const bool maybe = !s_aside && !through && straight < 0.5f * arc && (s32)(s_mapFrame - s_cutWait) >= 0;
                    const bool lineB = !maybe || LineBlocked(s_px, s_pz, t.x, t.z, t.y, upm, 0.0f);
                    if (maybe && lineB) s_cutWait = s_mapFrame + 6;
                    static u32 s_cutDbg = 0;
                    if (s_cutDbgOn && (s_cutDbg++ % 15) == 0) Ev("cut? arc %.2f straight %.2f aside %d through %d line %d", arc, straight, (int)s_aside, (int)through, (int)lineB);
                    if (maybe && !lineB)
                    {
                        s_f = sT; if (s_vf < s_vPlayer) s_vf = s_vPlayer; s_shortcuts++; s_cutNow = true; s_capHead = -1e9f;   // the old tight-spot cap was on the other leg
                        if (s_shortcuts < 50) Ev("trail shortcut %.2f m along, %.2f m straight", arc, straight);
                    }
                }
            }

            // Walk-into (spec: swap hop): the player heads straight at the follower, so it hops
            // along an arc to the trail point the follow distance behind them.
            {
                const float gx = s_px - x, gz = s_pz - z;
                const float toward = jx * gx + jz * gz;   // the player's step, toward the follower
                // Early (they're barely moving yet, the follower close): later, they'd shove it ahead of them.
                if (s_onTrail && s_rec == Rec::Out && s_hop <= 0 && !s_aside && !s_asideOn && Clearance(xl, zl, s_px, s_pz, s_yaw, s_fp) < 0.3f && toward > 0 && s_vPlayer > 0.25f)
                {
                    // On their trail: its place is now behind them; the drawn position walks round them
                    // to it (steering below), at their pace, no jump.
                    if (s_f < sHead - s_dist) { s_f = sHead - s_dist; s_rounds++; if (s_rounds < 50) Ev("walk round her (cl %.2f v %.2f)", Clearance(xl, zl, s_px, s_pz, s_yaw, s_fp), s_vPlayer); }
                    s_capHead = -1e9f;
                }
                else if (!BigNow() && s_hop <= 0 && !s_aside && Clearance(xl, zl, s_px, s_pz, s_yaw, s_fp) < 0.3f && toward > 0 && s_vPlayer > 0.25f)
                {
                    // Around the player, never through: the side the follower is already on.
                    s_hopSide = (jx * gz - jz * gx) > 0 ? 1.0f : -1.0f;
                    s_hopX = s_px; s_hopY = s_py; s_hopZ = s_pz; s_hop = HopTime;
                    Ev("hop side %+.0f cl %.2f v %.2f", s_hopSide, Clearance(xl, zl, s_px, s_pz, s_yaw, s_fp), s_vPlayer);
                    if (s_f < sHead - s_dist) s_f = sHead - s_dist;
                    s_vf = s_vPlayer;
                }
            }

            // Back off along the trail (known walkable ground, so not into walls) while the trail
            // point would overlap the player: stopping, reversing, walking toward the camera.
            // Not while it holds its stop spot (below): that was checked against them and the map when
            // chosen, and these per-frame pulls are what kept it moving while they stood.
            if (!s_aside && !s_settled)
            {
                float sT = s_f; Crumb t = TrailAt(sT);
                // Until it clears them by a stop gap, not merely touches: with 0 here every follower
                // ended their run back down inside them, on their head or hidden behind them (realspeed-5).
                const float gapStop = GapStop();
                for (int i = 0; i < 40 && sT > sOld + 0.05f && Clearance(xl, zl, t.x, t.z, s_yaw, s_fp) < gapStop; i++)
                {
                    sT -= 0.1f; if (sT < sOld) sT = sOld; t = TrailAt(sT);
                }
                // The gap only stops it coming closer: where it stood last frame is kept while that
                // is clear of them, even if inside the gap. Pulled back along a curving trail, Steelix
                // backed 1.2 m away from them after they stopped (Mac trail, 17 Dec). Overlapping them
                // (they walked into it) it still backs off the whole gap.
                if (sT < s_f && sT < sPrev && sPrev <= s_f && Clearance(xl, zl, TrailAt(sPrev).x, TrailAt(sPrev).z, s_yaw, s_fp) >= 0.0f)
                { if (s_f > sPrev) { s_f = sPrev; if (s_vf > s_vPlayer) s_vf = s_vPlayer; } sT = s_f; t = TrailAt(sT); }
                if (sT < s_f) { s_f = sT; s_fBack[3]++; if (s_vf > s_vPlayer) s_vf = s_vPlayer; s_backoffs++; s_capF = sT; s_capHead = sHead; }
                // The trail is ground the player stood on, but a body wider or longer than the
                // player's may not fit there: the nearest spot back along the trail that does.
                // ...unless it fits further up their trail, toward its spot behind them: then it is only
                // passing a prop they walked close to (the sign), and the push-out slides it round.
                // Backing off there pulled it back to the last spot that fit every frame, and it
                // parked 2-3 m back by the sign for good, shaking (realspeed-5/6, Incineroar, Onix).
                // The search costs up to 12 map checks (~0.3 ms each on the Thor): for a wide body that
                // grazes all the time (Toucannon, Crobat, Primarina) every frame of that slowed the game
                // to 60% (realspeed-7). Searched every 8th frame; the answer holds in between.
                bool passing = false;
                const bool here = s_rec == Rec::Out && MapBlocked(t.x, t.y, t.z, s_yaw, s_fp, upm) > 0.03f;
                if (here && s_passAge > 0 && s_passAge < 8) { passing = s_passLast; s_passAge++; }
                else if (here)
                {
                    s_passAge = 1;
                    const float sGoal = sHead - s_dist;
                    s_aheadMb = 99.0f;
                    for (int i = 1; i <= 12 && !passing; i++)
                    {
                        const float sF = sT + 0.2f * (float)i;
                        if (sF > sGoal) break;
                        const Crumb f = TrailAt(sF);
                        if (Clearance(xl, zl, f.x, f.z, s_yaw, s_fp) < gapStop) continue;
                        const float mb = MapBlocked(f.x, f.y, f.z, s_yaw, s_fp, upm);
                        if (mb < s_aheadMb) s_aheadMb = mb;
                        // A graze the push-out slides it clear of (it moves up to 60 cm): an invisible
                        // ledge 1.25 m behind them by Iki Town's house grazed Incineroar's 0.58 m-wide body
                        // 6-22 cm all along their trail, and 3 cm here found no spot ahead at all.
                        if (mb <= s_passMb) passing = true;
                    }
                    s_passLast = passing;
                    if (passing) { s_passes++; s_capHead = -1e9f; }   // nor is the old tight-spot cap a limit then
                }
                else s_passAge = 0;
                if (passing) s_capHead = -1e9f;
                if (here && !passing)
                {
                    // The spot found holds for 8 frames, like the search ahead (each up to 10 map checks).
                    float sB = sT; bool fits = false;
                    if (s_fixHeld && s_backAge > 0 && s_backAge < 8 && sT >= s_backAt && sT - s_backAt < 1.5f && s_backAt > sOld)
                    { s_backAge++; sB = s_backAt; fits = true; }
                    else s_backAge = 0;
                    for (int i = 0; !fits && i < 10 && sB > sOld + 0.05f; i++)
                    {
                        sB -= 0.15f; if (sB < sOld) sB = sOld;
                        const Crumb b = TrailAt(sB);
                        if (Clearance(xl, zl, b.x, b.z, s_yaw, s_fp) >= 0 && MapBlocked(b.x, b.y, b.z, s_yaw, s_fp, upm) <= 0.03f) { fits = true; s_backAt = sB; s_backAge = 1; break; }
                    }
                    if (fits && sB < s_f) { s_f = sB; s_fBack[4]++; if (s_vf > s_vPlayer) s_vf = s_vPlayer; s_backoffs++; s_capF = sB; s_capHead = sHead; }
                }
            }

            // Its stop spot (see s_settled). Chosen once they have stood s_settleAfter and it has come
            // up their trail to its place behind them, or can get no closer (its arc has not moved for
            // 0.5 s: a prop holds it back). Then held, s_f with it, until they move.
            if (s_settleOn && s_onTrail && s_rec == Rec::Out && s_hop <= 0 && !s_aside && !s_settled && s_sincePlace > 0.5f)
            {
                // Stalled: its arc held still while they stand (counted from their stop only).
                if (s_herStill <= 0 || s_f > s_stallS + 0.03f || s_f < s_stallS - 0.5f) { s_stallS = s_f; s_stallT = 0; } else s_stallT += dt;
                if (s_setRetry > 0) s_setRetry -= dt;
                const float gs = GapStop();
                if (s_herStill > s_settleAfter && s_setRetry <= 0 && s_setStep < 0)
                {
                    // Its place: the furthest point of their trail, up to its follow distance behind
                    // them, where its body facing them clears them by the stop gap. A real gap: the
                    // per-frame back-off measured it with the yaw it walked in on, and a body that
                    // then turned to them stood inside them (Grimer, Primarina, Dragonair, Snorlax).
                    float sb = sHead - s_dist; Crumb t = TrailAt(sb);
                    for (int i = 0; i < 40 && sb > sOld + 0.05f; i++)
                    {
                        if (Clearance(xl, zl, t.x, t.z, std::atan2(x - t.x, z - t.z), s_fp) >= gs) break;
                        sb -= 0.1f; if (sb < sOld) sb = sOld; t = TrailAt(sb);
                    }
                    const bool there = s_f >= sb - 0.3f, stuck = s_stallT > 0.5f;
                    if (there || stuck)
                    {
                        s_setBase = there ? sb : s_f;
                        s_setStep = 0; s_setHerX = x; s_setHerZ = z;
                        // The side of the screen it is on now (the nearer one to move to).
                        const float rx = std::cos(s_camOff), rz = std::sin(s_camOff);   // screen-right: (-uz, ux)
                        const float latNow = (s_px - x) * rx + (s_pz - z) * rz;
                        s_setNear = latNow > 0.05f ? 1.0f : latNow < -0.05f ? -1.0f : (s_sideSign != 0 ? s_sideSign : 1.0f);
                    }
                }
                if (s_setStep >= 0)
                {
                    // One candidate per frame (up to two map checks and a line), at most 6, then the
                    // fallback: (0) their trail spot, or across the screen from it to the nearer side,
                    // (1) the other side, then the same 0.3 and 0.6 m further back along their trail.
                    const float ux = std::sin(s_camOff), uz = -std::cos(s_camOff), rx = -uz, rz = ux;   // screen-up (away from the camera), screen-right
                    // Across the screen from their centre, how far its body must be on side sg to clear
                    // theirs: their body, its reach toward them as it faces, and the margin.
                    auto needAt = [&](float yaw, float sg) { return s_rBody + Reach(yaw, s_fp, -sg * rx, -sg * rz) + s_restMargin; };
                    bool tested = false;
                    while (s_setStep >= 0 && s_setStep < 6 && !tested && !s_settled)
                    {
                        const int j = s_setStep / 2, side = s_setStep % 2;
                        s_setStep++;
                        float sb = s_setBase - 0.3f * (float)j;
                        if (sb < sOld) { if (j > 0) continue; sb = sOld; }
                        const Crumb t = TrailAt(sb);
                        float spX = t.x, spZ = t.z, yw = std::atan2(x - spX, z - spZ);
                        const float lat0 = (t.x - x) * rx + (t.z - z) * rz, al0 = (t.x - x) * ux + (t.z - z) * uz;
                        // On the camera's line through them: across the screen it overlaps them, and it
                        // is toward the camera (drawn over them) or less than s_restDepth beyond them
                        // (drawn behind them: Ekans, Pikachu, Joltik, Inkay fully hidden after their runs
                        // toward the camera). Unknown camera: taken as off the line.
                        const bool onLine = s_camKnown && std::fabs(lat0) < needAt(yw, lat0 >= 0 ? 1.0f : -1.0f) &&
                                            al0 - Reach(yw, s_fp, -ux, -uz) < s_restDepth;
                        if (!onLine && side == 1) continue;   // the trail spot itself: one test
                        if (onLine)
                        {
                            const float sg = side == 0 ? s_setNear : -s_setNear;
                            float mv = 0;
                            // Straight across the screen; twice, as its facing (toward them) turns with the spot.
                            for (int it = 0; it < 2; it++)
                            {
                                mv = sg * needAt(yw, sg) - lat0;
                                yw = std::atan2(x - (t.x + rx * mv), z - (t.z + rz * mv));
                            }
                            spX = t.x + rx * mv; spZ = t.z + rz * mv;
                        }
                        if (Clearance(xl, zl, spX, spZ, yw, s_fp) < gs || !InFrame(spX, spZ, x, z)) continue;
                        tested = true;
                        if (MapBlocked(spX, t.y, spZ, yw, s_fp, upm) > 0.03f) continue;
                        if (onLine)
                        {
                            // Clear all the way out from their path (a thin fence pushes nothing at a spot past it).
                            const float mx = spX - t.x, mz = spZ - t.z, ml = std::sqrt(mx * mx + mz * mz);
                            const float ex = ml > 1e-3f ? mx / ml * s_fp.side : 0, ez = ml > 1e-3f ? mz / ml * s_fp.side : 0;
                            if (MapBlocked(t.x + mx * 0.5f, t.y, t.z + mz * 0.5f, yw, s_fp, upm) > 0.03f ||
                                SideBlocked(t.x, t.z, spX + ex, spZ + ez, t.y, upm)) continue;
                        }
                        s_settled = true; s_setS = sb; s_setX = spX; s_setY = t.y; s_setZ = spZ; s_settles++;
                        if (onLine) s_settleShifted++;
                        if (s_settles < 50) Ev("settle %.2f m back%s (%.2f across, %.2f up from her)", s_setBase - sb, onLine ? ", off the camera line" : "", (spX - x) * rx + (spZ - z) * rz, (spX - x) * ux + (spZ - z) * uz);
                    }
                    if (!s_settled && s_setStep >= 6)
                    {
                        // Nothing better: its trail spot with the gap, even on the camera's line (their own
                        // ground, so a graze the on-trail validity lets be is fine). Held still beats
                        // the per-frame churn; nowhere at all: asked again in a second.
                        const Crumb t = TrailAt(s_setBase);
                        const float yw = std::atan2(x - t.x, z - t.z);
                        if (Clearance(xl, zl, t.x, t.z, yw, s_fp) >= gs && MapBlocked(t.x, t.y, t.z, yw, s_fp, upm) <= 0.05f)
                        {
                            s_settled = true; s_setS = s_setBase; s_setX = t.x; s_setY = t.y; s_setZ = t.z; s_settles++; s_settleFallback++;
                            if (s_settleFallback < 20) Ev("settle on her trail (no free side)");
                        }
                        else { s_settleNone++; s_setRetry = 1.0f; if (s_settleNone < 20) Ev("settle: no spot, again in 1 s"); }
                        s_setStep = -1;
                    }
                }
            }
            else if (!s_settled) s_stallT = 0;
            if (s_settled) { s_f = s_setS; s_vf = 0; s_setStep = -1; }

            // Drawn position: trail point, x/z damped (half-life 0.05 s), y exact.
            Crumb c = TrailAt(s_f);
            if (s_aside) { c.x = s_asideX; c.z = s_asideZ; }
            else if (s_settled) { c.x = s_setX; c.z = s_setZ; c.y = s_setY; }
            const float ox = s_px, oz = s_pz;
            const float a = Alpha(dt, s_damp);
            s_probeT += dt;
            const bool probe = s_probeT >= s_probeEvery;
            if (probe) s_probeT = 0;
            // Not while stepping aside or settled: those spots are already where it should stand. Added
            // on top of the step aside, this offset (and the camera shift below) cancelled it when
            // its side was the other one (realspeed-7: they still ran through Snorlax, Solgaleo,
            // Lunala, Wailord, all big ones), and while they stood it kept moving the stop spot.
            const bool ownSpot = s_aside || s_settled;
            if (BigNow() && (s_rec == Rec::Out || s_rec == Rec::Coming) && !ownSpot)
            {
                // Beside-behind: off their path, perpendicular to it.
                const Crumb ah = TrailAt(s_f + 0.3f);
                float dx = ah.x - c.x, dz = ah.z - c.z, dl = std::sqrt(dx * dx + dz * dz);
                if (dl < 1e-3f) { dx = std::sin(s_yaw); dz = std::cos(s_yaw); dl = 1; }
                dx /= dl; dz /= dl;
                const float nx = dz, nz = -dx;   // right of their path
                if (s_sideSign == 0) s_sideSign = ((s_px - c.x) * nx + (s_pz - c.z) * nz) >= 0 ? 1.0f : -1.0f;
                const float off = s_sideK * (s_rBody + s_fp.side);
                if (s_sideFromDrawn)
                {
                    const float d = (s_px - c.x) * nx + (s_pz - c.z) * nz;
                    s_sideAmt = d > off ? off : d < -off ? -off : d;
                    s_sideFromDrawn = false;
                }
                float want = s_sideWant;
                if (probe) want = 0;
                for (int k = 0; k < 2 && probe; k++)
                {
                    const float sg = k == 0 ? s_sideSign : -s_sideSign;
                    // Clear all the way out from their path (not the far side of a bush), at half and full.
                    const float yw = std::atan2(dx, dz);
                    // And nothing in between: a thin fence gives no push to a spot already past it
                    // (14 Dec: Haunter stood in the road's fence).
                    if (MapBlocked(c.x + nx * off * sg * 0.5f, c.y, c.z + nz * off * sg * 0.5f, yw, s_fp, upm) <= 0.03f &&
                        MapBlocked(c.x + nx * off * sg, c.y, c.z + nz * off * sg, yw, s_fp, upm) <= 0.03f &&
                        !SideBlocked(c.x, c.z, c.x + nx * (off * sg + s_fp.side * sg), c.z + nz * (off * sg + s_fp.side * sg), c.y, upm)) { want = off * sg; s_sideSign = sg; break; }
                }
                // Eased (half-life 0.5 s): no jump when it changes sides; but never a spot in a wall
                // on the way (then straight back onto their path, which they walked).
                s_sideWant = want;
                s_sideAmt += (want - s_sideAmt) * Alpha(dt, 0.5f);
                if (probe && s_sideAmt != 0 && (MapBlocked(c.x + nx * s_sideAmt, c.y, c.z + nz * s_sideAmt, std::atan2(dx, dz), s_fp, upm) > 0.03f ||
                                       SideBlocked(c.x, c.z, c.x + nx * s_sideAmt, c.z + nz * s_sideAmt, c.y, upm)))
                    s_sideAmt = MapBlocked(c.x + nx * s_sideAmt * 0.5f, c.y, c.z + nz * s_sideAmt * 0.5f, std::atan2(dx, dz), s_fp, upm) > 0.03f ? 0.0f : s_sideAmt * 0.5f;
                c.x += nx * s_sideAmt; c.z += nz * s_sideAmt;
            }
            else if (s_rec == Rec::Going) { s_sideSign = 0; s_sideAmt = 0; s_sideWant = 0; }
            {
                // Not between them and the camera (see s_camOff): on the camera's side of them, out to
                // the screen side it's already on (the other if that's in a wall) until its body,
                // as it faces, clears theirs by s_camMargin; eased (half-life 0.35 s).
                float wantX = 0, wantZ = 0, hangWant = 0;
                const bool camOn = s_camShift && s_camKnown && BigNow() && (s_rec == Rec::Out || s_rec == Rec::Coming) && !ownSpot;
                if (camOn && !probe) { wantX = s_camWantX; wantZ = s_camWantZ; hangWant = s_hangWantK; }
                if (camOn && probe)
                {
                    const float ux = std::sin(s_camOff), uz = -std::cos(s_camOff);   // screen-up
                    const float rx = -uz, rz = ux;                                    // screen-right
                    const float dx = c.x - xl, dz = c.z - zl;
                    const float along = dx * ux + dz * uz, lat = dx * rx + dz * rz;
                    if (along < 0)
                    {
                        // How far its body reaches across the screen toward them, from the side sg it's
                        // on, at its yaw (local x = (cos, -sin), z = (sin, cos)): a long body facing them
                        // reaches its front toward them, not its tail.
                        const float sy = std::sin(s_yaw), cy = std::cos(s_yaw);
                        const float rlx = rx * cy - rz * sy, rlz = rx * sy + rz * cy;
                        auto needOn = [&](float sg) {
                            const float tz = -sg * rlz;   // their direction (-sg * r) in its forward axis
                            return s_rBody + s_fp.side * std::fabs(rlx) + (tz > 0 ? s_fp.front * tz : -s_fp.back * tz) + s_camMargin;
                        };
                        const float sgNow = lat >= 0 ? 1.0f : -1.0f, need = needOn(sgNow);
                        // Too close across: out to `need`; much wider (the beside-behind offset, at the
                        // screen's edge with a close camera): in to it, on the side it's on.
                        const bool across = std::fabs(lat) < need, wide = std::fabs(lat) > need + 0.2f;
                        const float fwd = along < -s_camBack ? -s_camBack - along : 0.0f;
                        if (across || wide || fwd > 0)
                        {
                            const float sg0 = lat > 0.05f ? 1.0f : lat < -0.05f ? -1.0f : (s_sideSign != 0 ? s_sideSign : 1.0f);
                            const float yw = std::atan2(dx, dz);
                            for (int k = 0; k < (across ? 4 : 2) && wantX == 0 && wantZ == 0; k++)
                            {
                                // Each side with the pull level with them, then without it.
                                const float sg = k < 2 ? sg0 : -sg0, mv = across || wide ? sg * needOn(sg) - lat : 0.0f, fw = (k & 1) ? 0.0f : fwd;
                                const float mx = rx * mv + ux * fw, mz = rz * mv + uz * fw;
                                const float ml = std::sqrt(mx * mx + mz * mz), ex = ml > 1e-3f ? mx / ml * s_fp.side : 0, ez = ml > 1e-3f ? mz / ml * s_fp.side : 0;
                                if (MapBlocked(c.x + mx, c.y, c.z + mz, yw, s_fp, upm) <= 0.03f &&
                                    MapBlocked(c.x + mx * 0.5f, c.y, c.z + mz * 0.5f, yw, s_fp, upm) <= 0.03f &&
                                    !SideBlocked(c.x, c.z, c.x + mx + ex, c.z + mz + ez, c.y, upm))
                                { wantX = mx; wantZ = mz; s_camShifts++; }
                            }
                        }
                        // No room to either side (15 Dec, Mudsdale on the Iki Town stairs, between
                        // them and the camera, covering them): hang back along their path until its body,
                        // s_hangK of its height drawn up the screen, stays below them.
                        if (across && wantX == 0 && wantZ == 0 && !s_aside)
                        {
                            const float need = s_fp.front + s_rBody + s_hangK * s_fp.height;
                            hangWant = need + along;   // along < 0: how far toward the camera it is now
                            // But not out of the picture (owner: Crobat "never out of frame"): its far
                            // side stays within s_frameNear of them, toward the camera.
                            const float room = s_frameNear - s_fp.back + along;
                            if (hangWant > room) hangWant = room;
                            hangWant = hangWant < 0 ? 0.0f : hangWant > 1.5f ? 1.5f : hangWant;
                        }
                    }
                }
                if (probe || !camOn) { s_camWantX = wantX; s_camWantZ = wantZ; s_hangWantK = hangWant; }
                s_hang += (hangWant - s_hang) * Alpha(dt, 0.3f);
                if (s_hang > 0.01f && !ownSpot)
                {
                    const Crumb a0 = TrailAt(s_f), a1 = TrailAt(s_f - s_hang);
                    c.x += a1.x - a0.x; c.z += a1.z - a0.z; c.y = a1.y;
                    s_hangFrames++;
                }
                // In view (owner, 14 Dec: Haunter, Crobat and Exeggutor looked stuck in the road's
                // fence): a spot whose line toward the camera crosses a wall within s_viewD (plus its
                // half-width) shows the rails across its body, though it doesn't touch them. Step away
                // from the camera (straight, or up and to either side) to the nearest spot that is
                // clear, reachable, off them and in view; none: stay.
                if (!s_onTrail && s_viewOn && s_camKnown && (s_rec == Rec::Out || s_rec == Rec::Coming))
                {
                    const float ux = std::sin(s_camOff), uz = -std::cos(s_camOff), rx = -uz, rz = ux;
                    const float reach = s_viewD + s_fp.side;
                    auto hidden = [&](float x, float z) { return LineBlocked(x, z, x - ux * reach, z - uz * reach, c.y, upm, 0.0f); };
                    if (hidden(c.x + wantX, c.z + wantZ))
                    {
                        s_viewHidden++;
                        const float yw = std::atan2(c.x - xl, c.z - zl);
                        bool found = false;
                        for (int i = 1; i <= 10 && !found; i++)
                            for (int j = 0; j < 3 && !found; j++)
                            {
                                const float up = 0.25f * i, sd = j == 0 ? 0.0f : (j == 1 ? 0.5f : -0.5f) * up;
                                const float mx = wantX + ux * up + rx * sd, mz = wantZ + uz * up + rz * sd;
                                const float tx = c.x + mx, tz = c.z + mz;
                                if (MapBlocked(tx, c.y, tz, yw, s_fp, upm) <= 0.03f &&
                                    !LineBlocked(c.x, c.z, tx, tz, c.y, upm, 0.0f) && !hidden(tx, tz) &&
                                    Clearance(xl, zl, tx, tz, yw, s_fp) >= s_clear - 0.01f)
                                { wantX = mx; wantZ = mz; found = true; s_viewMoves++; }
                            }
                        if (!found) s_viewNone++;
                    }
                }
                // A spot of its own when their path has no room (owner, 14 Dec: if the settle spot is
                // blocked, pick a clear spot): they stand still and the trail spot that fits it is
                // far back (Crobat, 2 m of wings, backed 4.7 m round the corner from the garden
                // wall behind them). Round them, s_dist out to 1.5 m beyond: off the walls, reachable
                // from them, off them, in view; the one nearest where it is now. Held till they move.
                if (!s_onTrail && s_restOn && s_rec == Rec::Out && s_vPlayer < 0.1f)
                {
                    const float tx0 = c.x + wantX, tz0 = c.z + wantZ;
                    const float far = std::sqrt((tx0 - xl) * (tx0 - xl) + (tz0 - zl) * (tz0 - zl));
                    if (!s_restHave && far > s_dist + 1.0f)
                    {
                        const float ux = std::sin(s_camOff), uz = -std::cos(s_camOff), reach = s_viewD + s_fp.side;
                        float best = 1e9f;
                        // Pass 0 wants it in view too; pass 1 (none in view) takes clear and reachable:
                        // half behind a far rail beats stranded off the screen.
                        for (int pass = 0; pass < 2 && best > 1e8f; pass++)
                        for (float d = s_dist; d <= s_dist + 1.5f && best > 1e8f; d += 0.25f)
                            for (int k = 0; k < 16; k++)
                            {
                                const float an = k * 0.3926991f, cx = xl + std::sin(an) * d, cz = zl + std::cos(an) * d;
                                const float yw = std::atan2(xl - cx, zl - cz);
                                // Never between them and the camera: it would be drawn over them (14 Dec, Crobat).
                                if ((cx - xl) * ux + (cz - zl) * uz < -0.2f) continue;
                                if (MapBlocked(cx, c.y, cz, yw, s_fp, upm) > 0.03f) continue;
                                if (Clearance(xl, zl, cx, cz, yw, s_fp) < s_clear) continue;
                                if (LineBlocked(xl, zl, cx, cz, c.y, upm, 0.0f)) continue;
                                if (pass == 0 && s_viewOn && s_camKnown && LineBlocked(cx, cz, cx - ux * reach, cz - uz * reach, c.y, upm, 0.0f)) continue;
                                // In frame: least off to the side of them across the screen, then nearest where it is.
                                // ...beside them on the screen, not over them: off to the side by their half-width
                                // and its own, no more.
                                const float lat = std::fabs((cx - xl) * -uz + (cz - zl) * ux), need = s_rBody + s_fp.side + 0.1f;
                                if (lat < need - 0.05f) continue;
                                const float dd = (lat - need) + 0.25f * std::sqrt((cx - s_px) * (cx - s_px) + (cz - s_pz) * (cz - s_pz));
                                if (dd < best) { best = dd; s_restX = cx; s_restZ = cz; }
                            }
                        if (best < 1e8f) { s_restHave = true; s_restUses++; Ev("rest spot (trail spot %.2f m from her)", far); }
                        else { s_restNone++; if (s_restNone < 4) Ev("rest spot: none clear (trail spot %.2f m from her)", far); }
                    }
                }
                else s_restHave = false;
                if (s_restHave) { wantX = s_restX - c.x; wantZ = s_restZ - c.z; }
                const float ca = Alpha(dt, s_restHave ? 0.5f : 0.35f);
                s_camAdjX += (wantX - s_camAdjX) * ca; s_camAdjZ += (wantZ - s_camAdjZ) * ca;
                if (s_restHave) { c.x += s_camAdjX; c.z += s_camAdjZ; }
                else if (!ownSpot && s_camAdjX * s_camAdjX + s_camAdjZ * s_camAdjZ > 1e-6f)
                {
                    if (MapBlocked(c.x + s_camAdjX, c.y, c.z + s_camAdjZ, s_yaw, s_fp, upm) > 0.03f ||
                        SideBlocked(c.x, c.z, c.x + s_camAdjX, c.z + s_camAdjZ, c.y, upm)) { s_camAdjX *= 0.5f; s_camAdjZ *= 0.5f; }
                    else { c.x += s_camAdjX; c.z += s_camAdjZ; }
                }
            }
            if (s_hop > 0)
            {
                s_hop -= dt;
                float t = 1.0f - (s_hop > 0 ? s_hop : 0) / HopTime;
                const float e = t * t * (3 - 2 * t);
                // Control point beside the player (twice the clearance out: the curve's middle
                // passes one clearance out), on the side the follower started.
                float hx = c.x - s_hopX, hz = c.z - s_hopZ, hl = std::sqrt(hx * hx + hz * hz);
                if (hl < 1e-3f) { hx = 1; hz = 0; hl = 1; }
                const float nx = -hz / hl * s_hopSide, nz = hx / hl * s_hopSide;
                const float out = 2.0f * (s_rBody + s_rMon + s_clear);
                const float kx = xl + nx * out, kz = zl + nz * out, u = 1 - e;
                s_px = u * u * s_hopX + 2 * u * e * kx + e * e * c.x;
                s_pz = u * u * s_hopZ + 2 * u * e * kz + e * e * c.z;
                s_py = s_hopY + (c.y - s_hopY) * e + (Leaper(s_gSpecies) ? 0.0f : 0.15f * std::sin(3.14159265f * t));
            }
            else
            {
                float tx = c.x, tz = c.z;
                if (s_onTrail)
                {
                    // Never straight through them: if the way to its spot crosses their circle, head
                    // for the tangent point on its own side and walk round the edge.
                    // The same size as its follow gap (its front, along the path), or the circle's
                    // edge lies beyond its own spot and it strains at it forever (Crobat, 15 Dec).
                    const float rG = s_fp.valid ? (s_fp.front < 0.1f ? 0.1f : s_fp.front > 1.5f ? 1.5f : s_fp.front) : s_rMon;
                    // Its full size where it fits (its side clears them as it goes round: Haunter was
                    // recalled for clipping them), but never beyond the spot it is heading for.
                    const float rSmall = (s_rBody + rG + s_clear) * 1.05f, rBig = (s_rBody + s_rMon + s_clear) * 1.05f;
                    const float dcx = tx - xl, dcz = tz - zl, dc = std::sqrt(dcx * dcx + dcz * dcz);
                    const float R = dc < rSmall ? rSmall : dc > rBig ? rBig : dc;
                    const float px = s_px - xl, pz = s_pz - zl, pd = std::sqrt(px * px + pz * pz);
                    const float vx = tx - s_px, vz = tz - s_pz, vl2 = vx * vx + vz * vz;
                    float u = vl2 > 1e-6f ? -(px * vx + pz * vz) / vl2 : 0;
                    u = u < 0 ? 0 : u > 1 ? 1 : u;
                    const float qx = px + vx * u, qz = pz + vz * u;
                    if (pd > 0.05f && u > 0 && u < 1 && qx * qx + qz * qz < R * R)
                    {
                        const float sd = pd > R ? pd : R, ang = std::acos(R / sd);   // tangent angle at them
                        const float sg = (px * vz - pz * vx) > 0 ? -1.0f : 1.0f;        // round its own side
                        const float b0 = std::atan2(px, pz) + sg * (ang + 0.35f);
                        tx = xl + std::sin(b0) * R; tz = zl + std::cos(b0) * R;
                        s_roundFrames++;
                    }
                }
                s_px += (tx - s_px) * a; s_pz += (tz - s_pz) * a; s_py = c.y;
                // Never faster than it can run (a target that leaps, e.g. round a corner, is walked to).
                // On their trail: catch-up close to their own pace (owner: "moves at a different speed").
                const float vCap = s_onTrail ? (s_aside ? 6.0f : 1.4f * (s_vPlayer > 1.5f ? s_vPlayer : 1.5f) + 0.5f)
                                             : 2.0f * (s_runSpeed > s_vPlayer ? s_runSpeed : s_vPlayer) + 1.0f;
                const float sx = s_px - ox, sz = s_pz - oz, sl = std::sqrt(sx * sx + sz * sz), mx = vCap * dt;
                if (sl > mx && sl < 50.0f) { s_px = ox + sx * mx / sl; s_pz = oz + sz * mx / sl; }
            }
            const float mdx = s_px - ox, mdz = s_pz - oz;
            s_drawnSpeed = std::sqrt(mdx * mdx + mdz * mdz) / dt;
            // They turned on the spot: their trail now lies in front of their face, so the follower would
            // stand there, hidden by them or blocking their way (14 Dec recording). After a moment
            // stopped, its place is behind their new facing: re-seed their trail behind them (as when it
            // first comes out) and walk round to it; their next walk then starts from there.
            if (s_onTrail && s_rec == Rec::Out && s_hop <= 0 && !s_aside && s_vPlayer < 0.1f && s_stopTime > 0.3f && !s_turnDone)
            {
                const float yr = (float)w.yaw * 3.14159265f / 180.0f, fx = std::sin(yr), fz = std::cos(yr);
                const float gx = s_px - x, gz = s_pz - z, gl = std::sqrt(gx * gx + gz * gz);
                if (gl > 0.05f && fx * gx + fz * gz > 0.2f * gl)
                {
                    const float back = s_dist * 1.5f, bx = x - fx * s_dist, bz = z - fz * s_dist;
                    if (!LineBlocked(x, z, x - fx * back, z - fz * back, y, upm, 0.25f) && MapBlocked(bx, y, bz, yr, s_fp, upm) <= 0.03f && InFrame(bx, bz, x, z))
                    {
                        // Behind the player the slope goes on: at their own height it stood in the ground (they face down) or over it.
                        float ux, uz; SlopeUnderHer(w.player, ux, uz);
                        ClearTrail(x - fx * back, y + (s_fixSlope ? FollowerRules::RiseAt(ux, uz, -fx * back, -fz * back, back) : 0.0f), z - fz * back, ux, uz);
                        s_trail[s_trailHead] = { x, y, z, back, ux, uz };
                        s_trailHead = (s_trailHead + 1) % TrailMax; s_trailCount++; s_headS = back;
                        s_f = s_headS - s_dist; s_vf = 0; s_capHead = -1e9f;
                        s_turnArounds++; Ev("she turned on the spot: behind her new facing");
                    }
                    s_turnDone = true; s_turnYaw = yr;   // once per stop and facing (or it found no room)
                }
            }
            // Re-armed when the player walks, or turns again on the spot.
            if (s_vPlayer > 0.3f || std::fabs(WrapPi((float)w.yaw * 3.14159265f / 180.0f - s_turnYaw)) > 0.8f) s_turnDone = false;
            if (s_traceOn && s_traceN < TraceMax)
                s_trace[s_traceN++] = { x, z, s_px, s_pz, sHead - s_f, s_vPlayer, s_drawnSpeed, s_yaw, (u8)s_rec, (u8)(s_hop > 0 ? 1 : s_aside ? 2 : s_settled ? 3 : 0), (u8)s_cutNow, (s8)s_curAnim, s_py, 0, 0, 0, 0 };
            s_cutNow = false;
            if (s_rec == Rec::Out && s_hop <= 0)
            {
                // Off their trail: nearest of their trail points 1 m either side of its own.
                float off = 9e9f;
                for (int k = -10; k <= 10; k++)
                {
                    const Crumb t = TrailAt(s_f + 0.1f * k);
                    const float d = (t.x - s_px) * (t.x - s_px) + (t.z - s_pz) * (t.z - s_pz);
                    if (d < off) off = d;
                }
                off = std::sqrt(off);
                const bool moving = s_vPlayer > 0.3f;
                if (moving)
                {
                    s_tk.nMove++; s_tk.offMoveSum += off; if (off > s_tk.offMoveMax) s_tk.offMoveMax = off;
                    s_tk.spdErrSum += std::fabs(s_drawnSpeed - s_vPlayer);
                    const float gap = sHead - s_f; s_tk.gapSum += gap; s_tk.gapSq += (double)gap * gap; s_tk.nGap++;
                }
                else if (s_vPlayer < 0.05f)
                {
                    s_tk.nStill++; s_tk.offStillSum += off; if (off > s_tk.offStillMax) s_tk.offStillMax = off;
                }
                // Start lag: they set off -> it sets off. Stop lag: they stop -> it stops.
                if (moving && !s_tk.herMoving) { s_tk.herMoving = true; s_tk.startT = 0; s_tk.stopT = -1; }
                else if (s_vPlayer < 0.05f && s_tk.herMoving) { s_tk.herMoving = false; s_tk.stopT = 0; s_tk.startT = -1; }
                if (s_tk.startT >= 0)
                {
                    s_tk.startT += dt;
                    if (s_drawnSpeed > 0.3f || s_tk.startT > 3.0f)
                    { s_tk.starts++; s_tk.startLagSum += s_tk.startT; if (s_tk.startT > s_tk.startLagMax) s_tk.startLagMax = s_tk.startT; s_tk.startT = -1; }
                }
                if (s_tk.stopT >= 0)
                {
                    s_tk.stopT += dt;
                    if (s_drawnSpeed < 0.1f || s_tk.stopT > 5.0f)
                    { s_tk.stops++; s_tk.stopLagSum += s_tk.stopT; if (s_tk.stopT > s_tk.stopLagMax) s_tk.stopLagMax = s_tk.stopT; s_tk.stopT = -1; }
                }
            }
            s_qaRec[(int)s_rec]++; s_qaAnim[s_curAnim >= 0 && s_curAnim < 8 ? s_curAnim : 8]++;
            if (s_drawnSpeed > 0.2f) s_qaMoving++;
            if (s_vPlayer > 0.5f) s_qaPlayerMoving++;
            {
                static float still = 0;
                still = s_vPlayer < 0.1f ? still + dt : 0;
                if (still > 1.0f && s_drawnSpeed > 0.2f) s_qaRestless++;
            }

            // Yaw: look 0.3 m ahead along the trail while moving; face the player after 0.4 s stopped.
            float want = s_yaw, halfLife = 0.06f, cap = s_rMon > 0.6f ? 300.0f : s_rMon < 0.3f ? 720.0f : s_yawCap;
            // Its drawn position's net movement over the last ~0.3 s (the gait's ring).
            float netX = 0, netZ = 0;
            if (s_netN >= NetRing)
            {
                const NetPt &a0 = s_netRing[s_netN % NetRing], &a1 = s_netRing[(s_netN - 1) % NetRing];
                netX = a1.x - a0.x; netZ = a1.z - a0.z;
            }
            if (s_hop > 0 && mdx * mdx + mdz * mdz > 1e-6f)
            {
                // Hopping round the player: faces the way it really moves (no sideways slide).
                want = std::atan2(mdx, mdz); halfLife = 0.03f; cap = 900.0f;
                s_stopTime = 0;
            }
            else if (s_vf > 0.15f)
            {
                float look = 0.1f + 0.08f * s_vf; look = look > 0.35f ? 0.35f : look;
                const Crumb ahead = TrailAt(s_f + look);
                const float ax = ahead.x - s_px, az = ahead.z - s_pz;
                if (ax * ax + az * az > 1e-4f) want = std::atan2(ax, az);
                // Where it really goes (its drawn position's net movement): when that is off its
                // trail's direction (steering round them, a push off a prop, standing on their path
                // instead) it faced the trail and slid sideways or walked backwards (realspeed-5).
                if (s_netN >= NetRing)
                {
                    const NetPt &a0 = s_netRing[s_netN % NetRing], &a1 = s_netRing[(s_netN - 1) % NetRing];
                    const float nx = a1.x - a0.x, nz = a1.z - a0.z;
                    if (nx * nx + nz * nz > 0.06f * 0.06f)
                    {
                        const float mv = std::atan2(nx, nz);
                        if (std::fabs(WrapPi(mv - want)) > 0.35f) want = mv;
                    }
                }
                s_stopTime = 0;
            }
            else if ((s_settled || s_aside) && netX * netX + netZ * netZ > 0.12f * 0.12f)
            {
                // Walking to its stop spot or stepping aside: its arc stands still (s_vf 0), but the
                // body really moves (over 12 cm in the last ~0.3 s), so it faces that way rather than
                // slide sideways; it turns to them once there (below).
                want = std::atan2(netX, netZ);
                s_stopTime = 0;
            }
            else
            {
                s_stopTime += dt;
                const float px = x - s_px, pz = z - s_pz;
                // Turns to them after a short pause, unhurried: at 240 deg/s after 0.4 s it whipped
                // round at every stop (realspeed-5 review).
                if (s_stopTime > 0.6f && px * px + pz * pz < 16.0f && px * px + pz * pz > 1e-4f)
                {
                    const float toward = std::atan2(px, pz);
                    if (std::fabs(WrapPi(toward - s_yaw)) > 25.0f * 3.14159265f / 180.0f || std::fabs(WrapPi(toward - want)) < 1.0f)
                        want = toward;
                    halfLife = 0.25f; cap = 120.0f;
                }
            }
            float turn = WrapPi(want - s_yaw) * Alpha(dt, halfLife);
            const float maxTurn = cap * 3.14159265f / 180.0f * dt;
            if (turn > maxTurn) turn = maxTurn;
            if (turn < -maxTurn) turn = -maxTurn;
            s_yaw = WrapPi(s_yaw + turn);
            if (s_rec == Rec::Out && s_vPlayer < 0.05f && s_drawnSpeed < 0.1f && s_stopTime > 1.0f)
            {
                // Settled: how far its facing is from their direction (deg), and how far from them (m).
                const float herYaw = (float)w.yaw * 3.14159265f / 180.0f;
                const float fd = std::fabs(WrapPi(s_yaw - herYaw)) * 180.0f / 3.14159265f;
                s_tk.nFace++; s_tk.faceSum += fd; if (fd > s_tk.faceMax) s_tk.faceMax = fd;
                s_tk.restDistSum += std::sqrt((x - s_px) * (x - s_px) + (z - s_pz) * (z - s_pz));
            }

            s_lastChecks = true;
            // Hard separation, last, after the yaw: whatever the motion above did (a turn swings a
            // long body round too), the footprint ends at least s_clear from the player's circle.
            {
                float ox2 = 0, oz2 = 0;
                const float cl = Clearance(xl, zl, s_px, s_pz, s_yaw, s_fp, &ox2, &oz2);
                if (cl < s_clear)
                {
                    const float push = s_clear - cl;
                    s_px -= ox2 * push; s_pz -= oz2 * push; s_pushes++;
                    if (push > 0.08f) Ev("push %.2f", push);
                }
                // The map: slide out of walls the way the game slides the player (its own solver),
                // then make sure that didn't push it into the player. It only ever stands on a spot
                // that passes both; otherwise it keeps its last good spot, and goes back into its
                // ball when it has been stuck a moment or the player reaches even that spot.
                if (s_rec == Rec::Out && s_mapCheck)
                {
                    float wx = s_px * upm, wz = s_pz * upm;
                    const float push = PushOutCircle(wx, s_py * upm, wz, (s_fp.side + s_wallMargin) * upm) / upm;
                    if (push > 0.005f && push < 0.6f) { s_px = wx / upm; s_pz = wz / upm; }
                    float ox3 = 0, oz3 = 0;
                    const float cl2 = Clearance(xl, zl, s_px, s_pz, s_yaw, s_fp, &ox3, &oz3);
                    if (cl2 < s_clear) { s_px -= ox3 * (s_clear - cl2); s_pz -= oz3 * (s_clear - cl2); }
                    // Reachable from their path: the line from its trail point to the spot crosses
                    // nothing (a push away from them, or the slide out of one wall, can put it past a
                    // thin fence, which then pushes nothing: Haunter and Joltik in the road's fence).
                    const Crumb tp = TrailAt(s_f);
                    const bool reach = (s_px - tp.x) * (s_px - tp.x) + (s_pz - tp.z) * (s_pz - tp.z) < 0.15f * 0.15f ||
                                       !SideBlocked(tp.x, tp.z, s_px, s_pz, s_py, upm) ||
                                       (s_restHave && !LineBlocked(xl, zl, s_px, s_pz, s_py, upm, 0.0f)) ||
                                       s_aside ||   // stepping aside: its line out was checked clear when it set off
                                       (s_settled && (s_px - s_setX) * (s_px - s_setX) + (s_pz - s_setZ) * (s_pz - s_setZ) < 0.15f * 0.15f) ||   // at its stop spot: checked when chosen
                                       (s_onTrail && !LineBlocked(xl, zl, s_px, s_pz, s_py, upm, 0.0f));   // in plain sight beside them (a fence between still counts)
                    // Staying put tolerates a graze a little over the 3 cm a new spot must meet: 3-4 cm
                    // beside them on an open road recalled Haunter and Crobat (15 Dec).
                    const bool valid = push < 0.6f && reach && Clearance(xl, zl, s_px, s_pz, s_yaw, s_fp) >= s_clear - 0.01f &&
                                       MapBlocked(s_px, s_py, s_pz, s_yaw, s_fp, upm) <= (s_onTrail ? 0.05f : 0.03f);
                    if (valid) { s_graceT = 0; s_invalidLogged = false; }
                    else if (!s_invalidLogged && s_blockT > 0.15f && (s_invalidLogged = true))
                        Ev("invalid: push %.2f reach %d clear %.2f map %.2f aside %d", push, (int)reach, Clearance(xl, zl, s_px, s_pz, s_yaw, s_fp), MapBlocked(s_px, s_py, s_pz, s_yaw, s_fp, upm), (int)s_aside);
                    // On their trail a brief graze (clear of them, under 12 cm into the map, reachable) is
                        // let be: no snap back, no recall, just not kept as a good spot. Snapping back
                        // each frame pinned Haunter beside them and the 0.2 s rule then recalled it (15 Dec).
                    // 16 cm (was 12): Haunter's wide arms beside them at the Iki Town sign grazed its
                    // collision by 12.7 cm; it snapped back 20 cm every 7 frames and was recalled
                    // twice on the trail (owner review, 15 Dec). Toucannon, Exeggutor, Crobat and
                    // Joltik never graze past 12 cm on the review routes, so they don't change.
                    const bool tolerable = !valid && s_onTrail && push < 0.3f && reach && Clearance(xl, zl, s_px, s_pz, s_yaw, s_fp) >= 0.0f &&
                                           MapBlocked(s_px, s_py, s_pz, s_yaw, s_fp, upm) <= 0.16f;
                    if (tolerable) { s_tolerated++; s_tolX = s_px; s_tolY = s_py; s_tolZ = s_pz; s_tolYaw = s_yaw; s_haveTol = true; }
                    else if (!valid && s_blockT > 0.1f && s_blockT < 0.1f + dt)
                        Ev("not tolerated: trail %d push %.3f reach %d clear %.3f map %.3f", (int)s_onTrail, push, (int)reach, Clearance(xl, zl, s_px, s_pz, s_yaw, s_fp), MapBlocked(s_px, s_py, s_pz, s_yaw, s_fp, upm));
                    // Its stop spot no longer fits (someone walked into it, or it turned to them into a
                    // prop): given up and chosen afresh in a second, rather than held against the
                    // snap-backs below, which would move it to and fro while they stand.
                    if (s_settled && !valid && !tolerable)
                    {
                        s_settled = false; s_setStep = -1; s_setRetry = 1.0f; s_settleLost++;
                        if (s_settleLost < 20) Ev("settle spot lost (map %.2f clear %.2f)", MapBlocked(s_px, s_py, s_pz, s_yaw, s_fp, upm), Clearance(xl, zl, s_px, s_pz, s_yaw, s_fp));
                    }
                    if (valid) { s_goodX = s_px; s_goodY = s_py; s_goodZ = s_pz; s_goodYaw = s_yaw; s_haveGood = true; s_blockT = 0; s_tolHold = 0; s_haveTol = false; s_trailBlockT = 0; }
                    else if (tolerable) s_trailBlockT = 0;
                    else if (!tolerable && s_onTrail && s_haveTol && s_tolHold < 30.0f &&
                             (s_px - s_tolX) * (s_px - s_tolX) + (s_pz - s_tolZ) * (s_pz - s_tolZ) < 0.12f * 0.12f &&
                             Clearance(xl, zl, s_tolX, s_tolZ, s_tolYaw, s_fp) >= s_clear - 0.01f)
                    {
                        // Pressing on past a tolerated graze (their trail runs beside a sign or a rail): stop
                        // at the edge it reached, a few cm back, rather than slide in and snap 17 cm back
                        // to its last good spot every 7 frames and be recalled (Haunter at the Iki Town
                        // sign, owner review 15 Dec). Held while its wanted spot stays within 12 cm (they
                        // stand there; 2 s was too short), at most 30 s; then the rules below as before.
                        s_px = s_tolX; s_py = s_tolY; s_pz = s_tolZ; s_yaw = s_tolYaw;
                        s_tolHold += dt;
                    }
                    else if (!tolerable && s_onTrail && s_sincePlace >= 1.0f && Clearance(xl, zl, tp.x, tp.z, s_yaw, s_fp) >= 0.0f)
                    {
                        // On their trail: stand on their own path (ground they just walked) rather than go
                        // back into the ball. The quick recall (0.2 s blocked, or any snap over 30 cm)
                        // shrank followers away and regrew them in plain view, their shadows left
                        // behind (realspeed-5 review, 17 Dec: Onix, Mudsdale, Guzzlord, Steelix,
                        // Solgaleo, Slowpoke, Incineroar, Pikachu). A big body may graze a prop there;
                        // only a block that lasts (s_trailBlockHold) still recalls it.
                        if ((s_px - tp.x) * (s_px - tp.x) + (s_pz - tp.z) * (s_pz - tp.z) > 0.15f * 0.15f && s_trailFalls < 50)
                            Ev("on her path instead (map push %.2f)", push);
                        s_trailFalls++;
                        const float ft = Alpha(dt, 0.08f);
                        s_px += (tp.x - s_px) * ft; s_pz += (tp.z - s_pz) * ft;
                        s_trailBlockT += dt;
                        s_blockT = s_trailBlockT > s_trailBlockHold ? 10.0f : 0.0f;
                    }
                    else if (!tolerable)
                    {
                        s_blockT += dt;
                        if (s_haveGood && Clearance(xl, zl, s_goodX, s_goodZ, s_goodYaw, s_fp) >= s_clear - 0.01f)
                        {
                            const float jd = std::sqrt((s_px - s_goodX) * (s_px - s_goodX) + (s_pz - s_goodZ) * (s_pz - s_goodZ));
                            if (jd > 0.1f) Ev("good-snap %.2f (map push %.2f)", jd, push);
                            // A long snap would be a jump: back into the ball instead.
                            if (jd > 0.3f) s_blockT = 10.0f;
                            else { s_px = s_goodX; s_py = s_goodY; s_pz = s_goodZ; s_yaw = s_goodYaw; }
                        }
                        else if (Clearance(xl, zl, s_px, s_pz, s_yaw, s_fp) >= 0.0f && MapBlocked(s_px, s_py, s_pz, s_yaw, s_fp, upm) <= (s_onTrail ? 0.30f : 0.08f) && push < 0.6f)
                        {
                            // They stand on its last good spot (they walked at it) and this one only grazes
                            // the map: stay here a moment rather than vanish into the ball (14 Dec). On their
                            // trail a deeper graze too: they ran back straight at Steelix, its trail point
                            // under them and its spot 20 cm into the map, and it was recalled at once
                            // (Mac trail, 17 Dec); they are past it in well under a second.
                            s_graceT += dt;
                            if (s_graceT > (s_onTrail ? 1.2f : 0.6f)) s_blockT = 10.0f;
                        }
                        else
                        {
                            s_blockT = 10.0f;   // nowhere safe to stand: back now
                            Ev("unsafe: push %.2f reach %d clear %.2f map %.2f good %d goodclear %.2f", push, (int)reach,
                               Clearance(xl, zl, s_px, s_pz, s_yaw, s_fp), MapBlocked(s_px, s_py, s_pz, s_yaw, s_fp, upm), (int)s_haveGood,
                               s_haveGood ? Clearance(xl, zl, s_goodX, s_goodZ, s_goodYaw, s_fp) : -9.0f);
                        }
                    }
                    // It has only just come out: not straight back in. On its last good spot meanwhile, or, with
                    // none near (10: "back now"), toward their own path, as above.
                    if (s_onTrail && s_blockT > s_blockHold && !FollowerRules::CalmMayGo(s_calm))
                    {
                        if (s_blockT >= 10.0f)
                        {
                            const float ft = Alpha(dt, 0.08f);
                            s_px += (tp.x - s_px) * ft; s_pz += (tp.z - s_pz) * ft;
                        }
                        s_blockT = 0; s_calmStays++;
                    }
                }
                else s_blockT = s_rec == Rec::Out ? 0 : s_blockT;
                // Just placed (the new zone's walls may only now be loaded): never on the far side of one.
                if (s_rec == Rec::Out && s_sincePlace < 1.0f && LineBlocked(x, z, s_px, s_pz, y, upm, 0.25f))
                {
                    s_recallNow = true; s_wallRecalls++; Ev("wall between us after placing");   // at once: no room can come of it
                }
                const float after = Clearance(xl, zl, s_px, s_pz, s_yaw, s_fp);
                if (!s_groundFix) s_rise = 0;
                else if (s_rec == Rec::Out || s_rec == Rec::Coming)
                {
                    if (s_fixSlope)
                    {
                        s_under = FollowerRules::GroundNear(s_trail, TrailMax, s_trailHead, s_trailCount, s_px, s_pz, s_f - 2.0f, s_f + 1.0f);
                        if (s_under.ok) { s_rise = s_under.rise; if (s_hop <= 0) s_py = s_under.y; }
                    }
                    else
                    {
                        s_rise = 0;
                        if (s_hop <= 0) s_py = TrailYNear(s_px, s_pz, s_f - 2.0f, s_f + 1.0f, s_py);
                    }
                }
                if (s_rec == Rec::Out && after < s_minClear) s_minClear = after;
            }

            // Going back / coming out.
            {
                float sc = 1.0f;
                if (s_rec == Rec::Out && ((s_blockT > s_blockHold && FollowerRules::CalmMayGo(s_calm)) || s_recallNow || s_offWant))
                {
                    s_recallNow = false;
                    s_rec = Rec::Going; s_recT = 0; s_recalls++; s_hop = 0; Ev("recall (blocked %.2f s)", s_blockT);
                    // Set up once per loaded model and kept (cleaning it after the send-out left the
                    // model black); it ends each recall at strength 0, and goes with the model.
                    if (s_tintFx && !s_tinted) { ((void (*)(u32))FnSetupColor)(pm); s_tinted = true; }
                }
                if (s_rec == Rec::Going)
                {
                    s_recT += dt;
                    const float t = s_recT / s_recallTime > 1 ? 1 : s_recT / s_recallTime;
                    // Red first (a quarter of the time), then it shrinks away into the light.
                    const float tint[4] = { 1.0f, 0.25f, 0.3f, t * 4 > 1 ? 1.0f : t * 4 };
                    if (s_tinted) ((void (*)(u32, const float *, s32))FnShaderColor)(pm, tint, 1);
                    const float k = t < 0.25f ? 0 : (t - 0.25f) / 0.75f;
                    sc = 1.0f - k * k;
                    if (t >= 1) { s_rec = Rec::Away; ((void (*)(u32, bool))FnSetVisible)(pm, false); }
                }
                else if (s_rec == Rec::Away)
                {
                    sc = 0.001f;
                    // Waits behind the player, on the trail, until its footprint has fitted there long
                    // enough (FollowerRules::CalmMayCome: no flicker at the edge of a tight spot).
                    s_f = sHead - s_dist; if (s_f < sOld) s_f = sOld;
                    const Crumb t = TrailAt(s_f);
                    s_px = t.x; s_py = t.y; s_pz = t.z; s_rise = 0; s_slopeOk = s_under.ok = false;
                    // Facing along the path they walked (a long body lies along it, not across it into
                    // a bush), else straight at them (14 Dec: Solgaleo waited 8 s in open grass with
                    // the yaw it had when it went back).
                    bool fits = false;
                    {
                        const Crumb ah = TrailAt(s_f + 0.3f);
                        float cand[2]; int nc = 0;
                        if ((ah.x - t.x) * (ah.x - t.x) + (ah.z - t.z) * (ah.z - t.z) > 1e-4f) cand[nc++] = std::atan2(ah.x - t.x, ah.z - t.z);
                        if ((x - t.x) * (x - t.x) + (z - t.z) * (z - t.z) > 1e-4f) cand[nc++] = std::atan2(x - t.x, z - t.z);
                        for (int i = 0; i < nc && !fits; i++)
                            if (Clearance(xl, zl, t.x, t.z, cand[i], s_fp) >= s_clear && MapBlocked(t.x, t.y, t.z, cand[i], s_fp, upm) <= 0.03f)
                            { fits = true; s_yaw = cand[i]; }
                        // Reachable from them in a straight line, or not at all yet.
                        if (fits && LineBlocked(x, z, t.x, t.z, y, upm, 0.25f)) fits = false;
                        // A big one that doesn't fit on their path: beside it, left or right.
                        if (!fits && BigNow() && nc > 0)
                        {
                            const float off = s_sideK * (s_rBody + s_fp.side), y0 = cand[0];
                            const float nx = std::cos(y0), nz = -std::sin(y0);
                            for (int k = 0; k < 2 && !fits; k++)
                            {
                                const float sg = k == 0 ? 1.0f : -1.0f, tx = t.x + nx * off * sg, tz = t.z + nz * off * sg;
                                if (Clearance(xl, zl, tx, tz, y0, s_fp) >= s_clear && MapBlocked(tx, t.y, tz, y0, s_fp, upm) <= 0.03f &&
                                    MapBlocked(t.x + nx * off * sg * 0.5f, t.y, t.z + nz * off * sg * 0.5f, y0, s_fp, upm) <= 0.03f &&
                                    !LineBlocked(x, z, tx, tz, y, upm, 0.25f))
                                { fits = true; s_yaw = y0; s_px = tx; s_pz = tz; s_sideSign = sg; s_sideAmt = off * sg; }
                            }
                        }
                    }
                    s_noRoom = !fits;
                    if (fits && FollowerRules::CalmMayCome(s_calm, s_showAway ? s_showHold : s_holdOff) && !s_offWant)
                    {
                        s_showAway = false;
                        s_rec = Rec::Coming; s_recT = 0; s_blockT = 0; s_haveGood = false; s_haveTol = false; Ev("come out");
                        ((void (*)(u32, bool))FnSetVisible)(pm, true);
                    }
                }
                else if (s_rec == Rec::Coming)
                {
                    s_recT += dt;
                    const float t = s_recT / s_comeTime > 1 ? 1 : s_recT / s_comeTime;
                    // Out of the light: grows with a little overshoot, the red fading.
                    sc = t < 0.7f ? (t / 0.7f) * 1.08f : 1.08f - 0.08f * ((t - 0.7f) / 0.3f);
                    const float tint[4] = { 1.0f, 0.25f, 0.3f, 1.0f - t };
                    if (s_tinted) ((void (*)(u32, const float *, s32))FnShaderColor)(pm, tint, 1);
                    if (t >= 1)
                    {
                        s_rec = Rec::Out; sc = 1.0f;
                        const float none[4] = { s_tintNone[0], s_tintNone[1], s_tintNone[2], s_tintNone[3] };
                        if (s_tinted) ((void (*)(u32, const float *, s32))FnShaderColor)(pm, none, 1);
                    }
                }
                s_recallScale = sc;
                if (s_tintReq)
                {
                    s_tintReq = false;
                    if (!s_tinted) { ((void (*)(u32))FnSetupColor)(pm); s_tinted = true; }
                    const float none[4] = { s_tintNone[0], s_tintNone[1], s_tintNone[2], s_tintNone[3] };
                    ((void (*)(u32, const float *, s32))FnShaderColor)(pm, none, 1);
                }
            }

            s_evFrame++;
            {
                static float lx = 0, lz = 0;
                const float jd = std::sqrt((s_px - lx) * (s_px - lx) + (s_pz - lz) * (s_pz - lz));
                if (jd > 0.25f && jd < 50.0f) Ev("jump %.2f m rec %d hop %.2f", jd, (int)s_rec, s_hop);
                lx = s_px; lz = s_pz;
            }
            {
                // Keep each motion's lowest point where the idle's is: lift = idle lowest - this
                // motion's lowest (learned over its cycle), eased; and never let the lowest joint
                // of this very frame dip below the idle's (blends, motions not learned yet).
                float target = 0, floorLift = -9e9f, ceilLift = 9e9f;
                const GroundEntry &g = GroundFor(s_gSpecies, s_gForm);
                const bool idleKnown = s_animIdle >= 0 && s_animIdle < 8 && g.have[s_animIdle];
                if (s_groundOn && idleKnown)
                {
                    if (s_curAnim >= 0 && s_curAnim < 8 && g.have[s_curAnim]) target = g.lo[s_animIdle] - g.lo[s_curAnim];
                    if (s_curLowOk) floorLift = g.lo[s_animIdle] - s_curLow - 0.02f * s_fp.height * upm / (s_scale > 0.0001f ? s_scale : 1.0f);
                    // And never more than LeapCeil of its height up: the field motions of a few
                    // species leap (Joltik's run threw it ~1 m, 7x its height: it read as floating;
                    // Bounsweet and Ditto bounced their whole height). Gait bob, fliers' flapping
                    // included, stays under half the height.
                    if (s_curLowOk) ceilLift = g.lo[s_animIdle] - s_curLow + (Leaper(s_gSpecies) ? 0.05f : LeapCeil) * s_fp.height * upm / (s_scale > 0.0001f ? s_scale : 1.0f);
                }
                const float h = s_fp.height * upm / (s_scale > 0.0001f ? s_scale : 1.0f);   // model units
                if (s_groundOn && !idleKnown && s_curLowOk)
                    FollowerRules::LiftBeforeIdle(s_curLow, s_curAnim >= 0 && s_curAnim < 8 && g.have[s_curAnim] ? g.lo[s_curAnim] : 0.0f, h, target, floorLift);
                if (target > h) target = h;
                if (target < -0.6f * h) target = -0.6f * h;
                // The idle itself on the ground (owner, 14 Dec: Haunter only showed the top of its
                // head): a field idle whose lowest joint hangs below the root (floaters and fliers:
                // Haunter -101, Crobat -78, Toucannon -56, Drifblim, Gastly, Rayquaza, Wailord,
                // Dhelmise's anchor) is lifted till that joint rests on the ground, plus 2% of its
                // height for the skin under the joint. All motions move with it.
                float base = (s_idleGround && s_groundOn && idleKnown && g.lo[s_animIdle] < 0) ? -g.lo[s_animIdle] + 0.02f * h : 0.0f;
                // A few species hover a little above that, as in the main games (owner, 15 Dec:
                // Inkay "should hover a little"); the shadow stays on the ground.
                if (s_groundOn)
                    base += HoverFrac(s_gSpecies) * h;
                s_liftBase = base;
                target += base; floorLift += base; ceilLift += base;
                s_liftTarget = target;
                float k = dt / 0.12f; if (k > 1) k = 1;
                s_lift += (target - s_lift) * k;
                if (s_lift < floorLift) s_lift = floorLift > h + base ? h + base : floorLift;
                if (s_lift > ceilLift && s_leapCap) s_lift = ceilLift;
                if (!s_groundOn) s_lift = 0;
                // QA: where the lowest joint ends up vs the idle's ground level, per motion (% of height).
                {
                    const int gq = s_curAnim == s_animIdle ? 0 : s_curAnim == s_animWalk ? 1 : s_curAnim == s_animRun ? 2 : 3;
                    if (s_rec != Rec::Out) s_qaSkip[gq][0]++; else if (!idleKnown) s_qaSkip[gq][1]++; else if (!s_curLowOk) s_qaSkip[gq][2]++;
                }
                if (s_rec == Rec::Out && idleKnown && s_curLowOk && h > 0.001f)
                {
                    const float dev = (s_curLow + s_lift - s_liftBase - g.lo[s_animIdle]) / h * 100.0f;
                    const int q = s_curAnim == s_animIdle ? 0 : s_curAnim == s_animWalk ? 1 : s_curAnim == s_animRun ? 2 : 3;
                    // And against the ground itself (the root): below 0 = in the ground.
                    const float gd = (s_curLow + s_lift) / h * 100.0f;
                    if (gd < s_qaGLo[q]) s_qaGLo[q] = gd;
                    if (dev < s_qaLo[q]) s_qaLo[q] = dev;
                    if (dev > s_qaHi[q]) s_qaHi[q] = dev;
                    s_qaN[q]++;
                }
                {
                    float dy = s_yaw - s_qaLastYaw;
                    while (dy > 3.14159265f) dy -= 6.2831853f;
                    while (dy < -3.14159265f) dy += 6.2831853f;
                    const float deg = std::fabs(dy) * 57.29578f;
                    if (s_rec == Rec::Out && s_qaHaveYaw && deg > s_qaYawStep) s_qaYawStep = deg;
                    s_qaLastYaw = s_yaw; s_qaHaveYaw = true;
                }
            }
            // QA: where it is really drawn, does its body (no margin) overlap anything the player
            // can't pass? Frames and the deepest overlap. Only once a test asked ("follow qa reset"): the line
            // to the camera alone cost 3 to 5 ms of every frame, in everyone's game.
            if (s_qaMap && s_rec == Rec::Out && s_mapCheck && s_fp.valid)
            {
                const float keep = s_wallMargin; s_wallMargin = 0;
                const float ov = MapBlocked(s_px, s_py, s_pz, s_yaw, s_fp, upm);
                s_wallMargin = keep;
                if (ov > 0.02f) { s_qaWall++; if (ov > s_qaWallMax) s_qaWallMax = ov; }
                if (s_camKnown)
                {
                    // Drawn where the near fence hides it (as the view check judges it), still / moving.
                    const float ux = std::sin(s_camOff), uz = -std::cos(s_camOff), reach = s_viewD + s_fp.side;
                    if (LineBlocked(s_px, s_pz, s_px - ux * reach, s_pz - uz * reach, s_py, upm, 0.0f)) s_qaDrawnHidden[s_drawnSpeed > 0.2f ? 1 : 0]++;
                }
            }
            // Trace: the height side of this frame (row added above, before the lift was known).
            if (s_traceOn && s_traceN > 0 && s_traceN <= TraceMax)
            {
                TraceRow &tr = s_trace[s_traceN - 1];
                tr.lift = s_lift; tr.low = s_curLow; tr.lowOk = s_curLowOk ? 1 : 0; tr.scale = s_curScale; tr.anim = (s8)s_curAnim;
            }
            // On a slope: its uphill side out of the ground (while it goes back into its ball everything stays as it was).
            const bool slope = s_fixSlope && s_groundFix && s_under.ok && s_rec != Rec::Away;
            const float slopeEase = s_slopeOk ? Alpha(dt, 0.08f) : 1.0f;
            if (!slope) s_slopeLift = 0;
            else if (s_rec != Rec::Going)
            {
                // Where it stands on the ground: about the middle 60% of its box (the rest is head, tail and wings).
                const float sy = std::sin(s_yaw), cy = std::cos(s_yaw);
                const float reach = 0.6f * std::min(s_fp.front, s_fp.back), half = std::min(0.6f * s_fp.side, reach);
                const float lift = FollowerRules::SlopeLift(GroundOver(s_px + sy * reach, s_pz + cy * reach, reach), GroundOver(s_px - sy * reach, s_pz - cy * reach, reach),
                                                            reach, s_under.gx * cy - s_under.gz * sy, half, s_fp.height);
                FollowerRules::EaseTo(s_slopeLift, lift, slopeEase);
            }
            float v[3] = { s_px * upm, (s_py + s_rise + s_slopeLift) * upm + s_lift * s_curScale, s_pz * upm };
            ((void (*)(u32, const float *))FnSetPos)(pm, v);
            float r[3] = { 0.0f, s_yaw, 0.0f };
            ((void (*)(u32, const float *, s32))FnSetRot)(pm, r, s_rotOrder);
            // Its shadow: under the middle of the body, as big as the body is wide or long
            // compared with the player's (radius s_rPlayer), shrinking with it into the ball.
            EnsureShadowHook();
            {
                const float mid = (s_fp.front - s_fp.back) * 0.5f, half = (s_fp.front + s_fp.back) * 0.5f;
                const float base = (s_playerShadowSize > 0.01f ? s_playerShadowSize : 1.0f) * s_shadowK * s_recallScale / s_rPlayer;
                float w = s_fp.side * 1.15f, l = half;
                if (w < 0.6f * l) w = 0.6f * l;   // never a thin stripe under a long body
                // No longer than the pose reaches (plus half its width for the skin): the box is the
                // same in every pose, so an Onix standing up kept the shadow of its whole length
                // lying down, a big blob beside it.
                if (s_shJoints && s_jOk)
                {
                    const float reach = (s_jAl[1] - s_jAl[0]) * 0.5f * s_scale / upm + 0.5f * w;
                    if (l > reach) l = reach;
                }
                if (l < w) l = w;
                // Under the posed skeleton's middle (15 Dec review: Onix, Slowpoke, Pyukumuku and
                // Decidueye's glide had it off to one side: their bodies don't sit over the model's
                // origin, and the box is the same in every pose), eased (half-life 0.08 s).
                float wantLat = 0, wantAl = mid;
                if (s_shJoints && s_jOk)
                {
                    const float k = s_scale / upm;
                    wantLat = (s_jLat[0] + s_jLat[1]) * 0.5f * k;
                    wantAl = (s_jAl[0] + s_jAl[1]) * 0.5f * k;
                }
                if (!s_shMidOk) { s_shMidLat = wantLat; s_shMidAl = wantAl; s_shMidOk = true; }
                const float ea = Alpha(dt, 0.08f);
                s_shMidLat += (wantLat - s_shMidLat) * ea; s_shMidAl += (wantAl - s_shMidAl) * ea;
                const float sy = std::sin(s_yaw), cy = std::cos(s_yaw);
                s_shX = (s_px + sy * s_shMidAl + cy * s_shMidLat) * upm; s_shZ = (s_pz + cy * s_shMidAl - sy * s_shMidLat) * upm; s_shY = (s_py + s_rise) * upm;
                s_shYaw = s_yaw;
                // Blobs along the body: as many as it is long for its width (1-3), each covering
                // its share of the length, none bigger than s_shMax.
                u32 nb = (u32)(l / w + 0.5f); nb = nb < 1 ? 1 : nb > 3 ? 3 : nb;
                float bl = l / (float)nb * (nb > 1 ? 1.25f : 1.0f), bw = w;   // a little overlap between blobs
                const float cap = s_shMax * s_rPlayer / (base > 0 ? base * s_rPlayer : 1.0f) * s_recallScale;
                if (bw > cap) bw = cap; if (bl > cap) bl = cap;
                const bool sameDiscs = s_shN == nb;
                s_shN = nb; s_shStep = (nb > 1 ? 2.0f * (l - l / (float)nb) / (float)(nb - 1) : 0.0f) * upm;
                s_shSize = s_rec == Rec::Away ? 0.0f : base * bw;
                s_shLen = s_rec == Rec::Away ? 0.0f : base * bl;
                // Each disc on the ground under it: at its middle and both ends (three looks at their trail a disc).
                for (u32 i = 0; i < 3; i++)
                {
                    if (!slope || i >= nb) { s_shDy[i] = s_shAlong[i] = s_shAcross[i] = 0; continue; }
                    if (s_rec == Rec::Going) continue;
                    const float along = ((float)i - (float)(nb - 1) * 0.5f) * s_shStep / upm;
                    const float cx = s_shX / upm + sy * along, cz = s_shZ / upm + cy * along;
                    float r = base * bl * DiscRadius; if (r < 0.1f) r = 0.1f;
                    const float d = std::fabs(s_shMidAl + along) + std::fabs(s_shMidLat);   // from its middle, at most
                    FollowerRules::Ground at;
                    float under = GroundOver(cx, cz, d, &at);
                    const float front = GroundOver(cx + sy * r, cz + cy * r, d + r), back = GroundOver(cx - sy * r, cz - cy * r, d + r);
                    under = FollowerRules::SlopeOr(under, d + 0.05f, 0.0f);   // over a ledge: as high as the body, as before
                    const FollowerRules::Disc disc = FollowerRules::DiscOn(under, front, back, r, at.gx * sy + at.gz * cy, at.gx * cy - at.gz * sy);
                    const float share = sameDiscs ? slopeEase : 1.0f;
                    FollowerRules::EaseTo(s_shDy[i], disc.y, share); FollowerRules::EaseTo(s_shAlong[i], disc.along, share); FollowerRules::EaseTo(s_shAcross[i], disc.across, share);
                }
                s_slopeOk = slope;
                s_shStamp = s_shadowFrames; s_shWant = true;
            }
            const float scl = s_scale * s_recallScale;
            const float sc[3] = { scl, scl, scl };
            ((void (*)(u32, const float *))FnSetScale)(pm, sc);

            // Animation: gait from the body's own speeds (above), the cycle played at ground speed.
            // Net movement over the last ~0.3 s, not frame to frame: a follower held in place (pushed
            // out of a prop and back, or nudged at a tight spot) shook a few cm every frame, which
            // read as running speed: Incineroar ran in place beside them and Onix flipped between
            // lying and rearing every second (realspeed-5 review, 17 Dec).
            {
                s_netRing[s_netN % NetRing] = { s_px, s_pz, dt };
                s_netN++;
                const u32 n = s_netN < NetRing ? s_netN : NetRing;
                const NetPt &a0 = s_netRing[(s_netN - n) % NetRing], &a1 = s_netRing[(s_netN - 1) % NetRing];
                float span = 0, path = 0;
                for (u32 i = 1; i < n; i++)
                {
                    const NetPt &p0 = s_netRing[(s_netN - n + i - 1) % NetRing], &p1 = s_netRing[(s_netN - n + i) % NetRing];
                    span += p1.dt; path += std::sqrt((p1.x - p0.x) * (p1.x - p0.x) + (p1.z - p0.z) * (p1.z - p0.z));
                }
                const float netD = std::sqrt((a1.x - a0.x) * (a1.x - a0.x) + (a1.z - a0.z) * (a1.z - a0.z));
                // Shaking (back and forth: its net way under half its path) counts at its net speed;
                // real movement at once (a lagging gait slid it along standing still).
                const bool shaking = path > 0.02f && netD < 0.5f * path;
                // Where it was really drawn the last 3 frames: s_drawnSpeed is the step planned toward
                // its spot, before the map check put it back on its last good spot. Held there (its
                // spot blocked) it "moved" 2.6 m/s every frame standing still, and ran in place for
                // 3.5 s beside them (Mac trail, Incineroar, 17 Dec).
                float recent = s_drawnSpeed;
                if (n >= 4)
                {
                    float rp = 0, rt = 0;
                    for (u32 i = n - 3; i < n; i++)
                    {
                        const NetPt &p0 = s_netRing[(s_netN - n + i - 1) % NetRing], &p1 = s_netRing[(s_netN - n + i) % NetRing];
                        rt += p1.dt; rp += std::sqrt((p1.x - p0.x) * (p1.x - p0.x) + (p1.z - p0.z) * (p1.z - p0.z));
                    }
                    if (rt > 0.01f) recent = rp / rt;
                }
                const float moved = recent < s_drawnSpeed ? recent : s_drawnSpeed;
                const float gaitSpeed = shaking && span > 0.05f ? netD / span : moved;
                s_animSpeed += (gaitSpeed - s_animSpeed) * Alpha(dt, 0.06f);
            }
            {
                // In real metres (the game's units are about centimetres; a code metre is upm of
                // them), then back to code metres per second.
                const float u = s_upm / 100.0f, L = s_legK * s_fp.height * u;
                s_vWalk = std::sqrt(s_frWalk * 9.8f * L) / u; s_vRun = std::sqrt(s_frRun * 9.8f * L) / u;
            }
            const float vSwitch = std::sqrt(s_vWalk * s_vRun);
            if (s_animSpeed < 0.25f * s_vWalk && s_animSpeed < 0.25f) s_idleTime += dt; else s_idleTime = 0;
            s32 anim = s_curAnim < 0 ? s_animIdle : s_curAnim;
            s_gaitHold += dt;
            s32 next = anim;
            if (s_idleTime > 0.15f) next = s_animIdle;
            else if (Leaper(s_gSpecies)) next = s_animWalk;
            else if (anim == s_animRun) next = s_animSpeed < vSwitch * 0.9f ? s_animWalk : s_animRun;
            else if (s_animSpeed > vSwitch * 1.1f) next = s_animRun;
            else if (s_animSpeed > 0.2f || anim == s_animWalk) next = s_animWalk;
            // No flicker between walk and run: a gait is kept at least 0.25 s (idle is never held up).
            if (next != anim && (next == s_animIdle || s_gaitHold > 0.25f)) { anim = next; s_gaitHold = 0; }
            PlayAnimOnce(trial, anim);
            float rate = 1.0f;
            if (anim == s_animWalk)
            {
                rate = s_animSpeed / s_vWalk;
                const float top = Leaper(s_gSpecies) ? 3.2f : 1.6f;   // leapers walk at running speed too
                rate = rate < 0.6f ? 0.6f : rate > top ? top : rate;
            }
            else if (anim == s_animRun)
            {
                const float top = s_fp.height < 0.5f ? 2.0f : 1.6f;
                rate = s_animSpeed / s_vRun;
                rate = rate < 0.7f ? 0.7f : rate > top ? top : rate;
            }
            s_rate = s_rateOn ? rate : 1.0f;
            ((void (*)(u32, float, u32, u32))FnStepFrame)(pm, s_rate, 0, s_animBits);
            s_stepRead = ((float (*)(u32, u32, u32))FnGetStepFrame)(pm, 0, s_animBits);
        }
        volatile u32 s_steps = 0;
        volatile u8 s_hist[16] = {};
        volatile u32 s_histPos = 0;
        struct HeapInfo { s32 id; u32 heap, free, largest; };
        HeapInfo s_heaps[48] = {};
        volatile u32 s_heapCount = 0;
        volatile u32 s_trialHeap = 0, s_trialFree = 0;
        volatile Op s_op = Op::None;
        volatile s32 s_a = 0, s_b = 0, s_c = 0;
        volatile u32 s_d = 0;
        volatile bool s_tick = false;
        volatile u32 s_loadPace = 1;
        volatile u32 s_scriptBusy = 0, s_holds = 0, s_holdFrames = 0;
        volatile bool s_holdOn = true;
        volatile u32 s_eventHolds = 0;   // frames an event waited for our model to go
        volatile u32 s_holdTest = 0;   // "follow holdtest N": hold the next N script frames whatever the follower does
        volatile u32 s_ticks = 0, s_gameFrames = 0;
        volatile u8 s_lastState = 0xFF;
        // What the last load said ("follow" prints it). A plain buffer: a std::string would be written on the
        // game thread while the plugin's thread reads it.
        char s_opLog[128] = "";
        void OpLog(const char *fmt, ...) { va_list ap; va_start(ap, fmt); FollowerRules::Text(s_opLog, sizeof s_opLog, fmt, ap); va_end(ap); }
        // The safety net (FollowerRules::JudgeLoad and friends).
        FollowerRules::Hold s_hold;
        FollowerRules::Push s_push;
        u32 s_loadFrames = 0, s_tearFrames = 0, s_ownTrial = 0;
        bool s_finishTried = false;        // FinishLoadNow ran for this load
        volatile bool s_loadStuck = false; // this load is past its time: nothing waits for it
        volatile bool s_gaveUp = false;    // a load or teardown never ended: no model any more, until it ends after all or is switched off and on
        volatile bool s_fixWater = true, s_fixRide = true, s_fixPush = true;   // "follow fix water|ride|push 0|1"
        volatile u32 s_callOffs = 0, s_stuckLoads = 0, s_stuckTears = 0, s_pushStills = 0, s_pushAways = 0, s_leftovers = 0, s_rideSaid = 0;
        u16 s_shortZone = 0xFFFF; bool s_shortSaid = false;
        volatile u32 s_loadRefused = 0;   // loads StartLoad turned down (Festival Plaza)
        bool s_plazaRefusedNow = false;   // StartLoad's last refusal was Festival Plaza's
        FollowerRules::PlazaMemo s_plaza;  // when to ask again there (follower_safety)
        u32 s_sceneManager = 0;           // the game's scene manager (FollowerSetSceneManager)

        u32 Trial(void)
        {
            const u32 sys = Read32(ScriptSystemPtr);
            return sys ? Read32(sys + SysTrial) : 0;
        }
        u32 SlotModelOf(u32 trial, u32 slot) { return Read32(trial + TrialSlots + slot * SlotSize + SlotModel); }
    }

    namespace
    {
        // Research: the heap events lend the trial loader (GameManager +0x2C, then +0x68).
        volatile u32 s_eventHeap = 0, s_eventHeapFrames = 0, s_eventHeapFree = 0;
        volatile s32 s_eventHeapId = -1;
    }

    namespace
    {
        // Start ScriptTrialModel::Load, lending its state 1 a parent heap and a smaller size
        // (CreateHeap 0x361724 at 0x38D4CC, size literal 0x38D84C = 0x47F000); both go back
        // once that state is past (see the tick).
        void InstallShim(void);

        // A scene froze at the load of its own Pokémon (log of 18 Dec: three "press a", then
        // nothing). Same signature as the 17 Dec Plaza freeze: the
        // loader's child heap can't come out of its parent, and the game waits on it forever. Ask
        // the parent first (its own "largest allocatable", vtable +0x2C) and refuse instead.
        // A heap's own function, 0 if this isn't a live heap: its class and the class's functions lie in the game's
        // main program. The pointer the game keeps at +0x68 can be an old one, and a call through whatever has
        // taken that memory since would end the game.
        u32 HeapFn(u32 heap, u32 at)
        {
            const auto inMain = [](u32 a) { return a >= 0x100000 && a < 0x6D0000; };
            if (heap == 0 || (heap & 3) != 0 || !Readable(heap)) return 0;
            const u32 vt = Read32(heap);
            if (!inMain(vt) || !Readable(vt + at)) return 0;
            const u32 fn = Read32(vt + at);
            return inMain(fn) ? fn : 0;
        }
        // Whether the game's heap manager knows this one as alive. Two tables of {heap, flags}: the numbered heaps
        // (+0, count +4) and those it numbers itself (+8, count +0xC), where every event heap is (made with id -2,
        // 0x3A4704). Destroying a heap clears its entry (0x361A1C).
        bool HeapLive(u32 heap)
        {
            for (u32 t = 0; t < 2 && heap != 0; t++)
            {
                const u32 arr = Read32(HeapTable + t * 8), n = Read32(HeapTable + t * 8 + 4);
                if (n == 0 || n > 256 || (arr & 3) != 0 || !Readable(arr, n * 8)) continue;
                const u32 *e = (const u32 *)arr;
                for (u32 i = 0; i < n; i++)
                    if (e[i * 2] == heap && (e[i * 2 + 1] & 1) != 0) return true;
            }
            return false;
        }
        // A heap's largest allocatable block (bytes), 0 if it can't be read, 1 if it is full.
        u32 HeapLargest(u32 heap)
        {
            const u32 fn = HeapFn(heap, 0x2C);
            return fn ? FollowerRules::LargestPiece(((u32 (*)(u32, u32))fn)(heap, 4)) : 0;
        }
        volatile u32 s_guardRefused = 0, s_guardLargest = 0, s_guardNeed = 0, s_guardBackoff = 0;
        // true: go ahead. need: the child heap state 1 will make out of `parent`. own: the game's own event heap,
        // made for one model and hardly more, so it only has to leave room for the child heap's header.
        bool HeapGuard(u32 parent, u32 need, bool own)
        {
#if SD_FOLLOWER_HEAP_GUARD
            if (s_guardBackoff > 0) { s_guardBackoff--; OpLog("load: waiting after a short heap"); return false; }
            const u32 largest = HeapLargest(parent);
            if (largest >= need + (own ? 0x400 : 8 * 1024)) return true;   // slack: the child heap's header and alignment
            s_guardRefused++; s_guardLargest = largest; s_guardNeed = need;
            s_guardBackoff = 120;   // the next 120 asks are turned down unread; the scene goes on without it
            OpLog("load: heap %08lX has %lu KB in one piece, the model needs %lu KB: not loaded",
                  (unsigned long)parent, (unsigned long)(largest / 1024), (unsigned long)(need / 1024));
            const u16 zone = ReadWhere().zone;
            if (!s_shortSaid || zone != s_shortZone)   // once per place
            {
                s_shortSaid = true; s_shortZone = zone;
                s_log.Say("follower: none in zone %u: %lu KB of memory free, it needs %lu", (unsigned)zone,
                          (unsigned long)(largest / 1024), (unsigned long)(need / 1024));
            }
            return false;
#else
            (void)parent; (void)need; (void)own;
            return true;
#endif
        }

        bool StartLoad(u32 trial, s32 slot, s32 species, s32 file, u32 valueBits)
        {
            const u32 arr = Read32(HeapTable), gm = Read32(0x6A59C4), res = gm ? Read32(gm + 0x2C) : 0;
            const u32 parent = Read32(arr + (u32)s_lendId * 8);
            if (res == 0 || parent == 0) { OpLog("load: no heap to lend"); return false; }
            // Read32 gives 0 for an unreadable address too: check the field itself is there.
            if (!Readable(res + 0x68)) { OpLog("load: no event heap field"); return false; }
            // Only with the event heap slot free and the size literal the game's own: then the
            // model's heap comes from heap 11 (lent below). With an event heap of the game's in
            // place (Festival Plaza keeps one for as long as you're there) the model would ask
            // that heap for 4.5 MB it doesn't have, and the game waited on it forever (Mac,
            // 17 Dec: frozen on arriving in the Plaza, the model's first load step). No model then.
            if (Read32(SizeLiteral) != 0x47F000) { s_loadRefused++; OpLog("load: size literal not the game's own"); return false; }
            // Festival Plaza: its event heap has nowhere near the 4.5 MB the model asks for, and
            // the game waited on it forever (Mac, 17 Dec: frozen on arriving in the Plaza). No
            // model there. Elsewhere (caves, Pokémon Centers) a game event heap in place is fine:
            // the model loads as it did before 17 Dec (refusing every event heap left Verdant
            // Cavern and the Pokémon Centers with no follower: realspeed-7).
            if (s_sceneManager && FestivalPlazaDetected(s_sceneManager, "FieldRo"))
            {
                s_loadRefused++;
                s_plazaRefusedNow = true;
                OpLog("load: Festival Plaza: no follower here");
                return false;
            }
            if (Read32(res + 0x68) != 0)
            {
                // The game's own event heap (made for one model of 0x47F000): our size there too, so a scene still
                // finds a megabyte in it.
                if (!HeapLive(Read32(res + 0x68)))
                {
                    // An old pointer: the game would make the model's heap in memory that is something else by now.
                    s_loadRefused++; s_guardBackoff = 120;
                    OpLog("load: the event heap %08lX is gone: not loaded", (unsigned long)Read32(res + 0x68));
                    return false;
                }
                if (!HeapGuard(Read32(res + 0x68), s_lendSize, true)) { s_loadRefused++; return false; }
                s_ownFromPool = false;
                Process::Patch(SizeLiteral, s_lendSize);
                s_lent = true;
                InstallShim();
                ((void (*)(u32, s32, s32, s32, u32))FnLoad)(trial, slot, file, species, valueBits);
                s_tick = true;
                return true;
            }
            if (!HeapGuard(parent, s_lendSize, false)) { s_loadRefused++; return false; }
            *(u32 *)(res + 0x68) = parent;
            s_lentParent = parent;
            s_ownFromPool = s_lendId == 11;
            Process::Patch(SizeLiteral, s_lendSize);
            s_lent = true;
            InstallShim();
            ((void (*)(u32, s32, s32, s32, u32))FnLoad)(trial, slot, file, species, valueBits);
            s_tick = true;
            return true;
        }

        // Model setup: ScriptTrialModel's state 5 calls the trial model's CreateModel through
        // the import thunk 0x10F54C (literal 0x10F550 -> FieldRo 0x6E6E08) with
        // r2 = PokeModel simple param on its stack: +0 species (u16), +2 form, +3 sex, +4 shiny,
        // +5 egg, +8 personality value; r3 = setup option: +0 data heap, +4 work heap
        // (heap id 7), +0xC motion set (it passes 0 = battle, which has no walk).
        // While our load runs, the literal points at CreateShim, which fills those fields from
        // the lead Pokémon (shiny, form, gender) and picks the motion set.
        const u32 CreateThunkLiteral = 0x10F550;
        u32 s_createOrig = 0;
        bool s_shimArmed = false;
        using Want = FollowerRules::Look;
        Want s_want, s_loaded;
        volatile s32 s_animType = 2;   // motion set for our loads: 2 = field (wait/walk/run, as Poké Pelago); 0/4 battle, 1 Refresh, 3 Poké Finder

        u32 CreateShim(u32 a0, u32 a1, u32 param, u32 option)
        {
            if (s_shimArmed && param && option)
            {
                *(volatile u8 *)(param + 2) = s_want.form;
                *(volatile u8 *)(param + 3) = s_want.sex;
                *(volatile u8 *)(param + 4) = s_want.shiny ? 1 : 0;
                *(volatile u8 *)(param + 5) = 0;
                *(volatile u32 *)(param + 8) = s_want.pid;
                if (s_animType > 0 && s_animType <= 4) *(volatile u8 *)(option + 0xC) = (u8)s_animType;
            }
            return ((u32 (*)(u32, u32, u32, u32))s_createOrig)(a0, a1, param, option);
        }
        void InstallShim(void)
        {
            const u32 cur = Read32(CreateThunkLiteral);
            if (cur == 0 || cur == (u32)&CreateShim) return;
            s_createOrig = cur;
            Process::Patch(CreateThunkLiteral, (u32)&CreateShim);
            s_shimArmed = true;
        }
        void RemoveShim(void)
        {
            if (!s_shimArmed) return;
            if (Read32(CreateThunkLiteral) == (u32)&CreateShim) Process::Patch(CreateThunkLiteral, s_createOrig);
            s_shimArmed = false;
        }

        // The lead: the first party Pokémon that is not an egg.
        bool LeadWant(Want &w)
        {
            const PartyState party = ReadParty(0);
            if (!party.valid) return false;
            // follower_fainted = skip: the first that can still battle (FollowerRules::PickLead).
            FollowerRules::Member mem[6];
            for (u32 i = 0; i < party.count && i < 6; i++)
            {
                const Pk7 &m = party.slots[i].mon;
                mem[i].present = m.form != Pk7Form::Invalid && m.species != 0;
                mem[i].egg = m.isEgg;
                mem[i].statsKnown = m.calcValid;
                mem[i].hp = m.hp; mem[i].maxHp = m.maxHp;
            }
            const int pick = FollowerRules::PickLead(mem, party.count, s_fixFainted);
            if (pick < 0) return false;
            const Pk7 &m = party.slots[pick].mon;
            if (!FollowerRules::Loadable(m.species, m.altForm)) return false;
            w.species = m.species; w.form = m.altForm; w.sex = m.gender; w.shiny = m.shiny; w.pid = m.personality;
            return true;
        }

        void RestoreLend(void)
        {
            if (!s_lent) return;
            const u32 gm = Read32(0x6A59C4), res = gm ? Read32(gm + 0x2C) : 0;
            // Only our own lend: an event heap the game has put there since stays.
            if (res && Readable(res + 0x68) && Read32(res + 0x68) == s_lentParent) *(u32 *)(res + 0x68) = 0;
            s_lentParent = 0;
            Process::Patch(SizeLiteral, 0x47F000);
            s_lent = false;
        }

        // An event started while our model was loading. This tick runs before GameEventManager::Main
        // (PcAnywhere.cpp EventMainHook), so a load finished here is torn down before the event's
        // first update: the event never meets our half-made model, its child of event heap 11, the
        // patched heap size, the lent heap pointer or the armed CreateModel shim. The loader waits on
        // the game's file reads: what isn't read yet comes over the next frames, with the event and its
        // script held meanwhile (FollowerHoldEvents, FollowerHoldScript). sleep (a Pokémon that isn't the follower,
        // or the hold is switched off): a step that makes no progress sleeps 1 ms, at most about
        // 150 ms, once. True when the load finished.
        volatile u32 s_lateFinishes = 0, s_lateFails = 0;
        bool FinishLoadNow(u32 trial, bool sleep)
        {
            for (int i = 0; i < 150 && *(const u8 *)(trial + TrialState) != 0; i++)
            {
                const u8 before = *(const u8 *)(trial + TrialState);
                ((void (*)(u32))FnUpdate)(trial);
                const u8 after = *(const u8 *)(trial + TrialState);
                if (s_lent && after != 1) RestoreLend();
                if (after != before) continue;
                if (!sleep) break;
                svcSleepThread(1000000LL);
            }
            const bool done = *(const u8 *)(trial + TrialState) == 0;
            if (done) { s_tick = false; RemoveShim(); s_lateFinishes++; }
            else s_lateFails++;
            return done;
        }

        // Event actor (FollowerActor* below): the event's Pokémon in the slot.
        // s_lifeSpecies -2: loaded for the actor only (following Pokémon off).
        struct Actor
        {
            volatile bool on = false;
            u16 species = 0;
            u8 form = 0;
            bool shiny = false;
            volatile float x = 0, y = 0, z = 0, yaw = 0;          // where it stands (world units, degrees)
            volatile float fromX = 0, fromZ = 0, toX = 0, toZ = 0, endYaw = 0;
            volatile float t = 0, dur = 0;                        // a glide: seconds done / total
            volatile bool moving = false, visible = true, placed = false;
            u64 tick = 0;
        };
        Actor s_actor;
        volatile u32 s_actorFrames = 0;

        // Lifecycle ("follow life SPECIES"): the model lives only in the open field with no game
        // event running. Any event (battle, trainer, talk, scripted scene) unloads it at once, in
        // that frame, before the event's first update can ask heap 11 for memory (a battle takes
        // about 2.3 MB of it); it reloads once the field has been quiet for a moment.
        volatile s32 s_lifeSpecies = 0;
        volatile u32 s_lifeLoads = 0, s_lifeUnloads = 0, s_lastEventVt = 0;
        u32 s_quiet = 0;
        bool s_shown = false;
        // The trial loader is the game's too: a scene's script shows Pokémon with it (the BtlPokeMdl*
        // natives). Only a model we loaded is ours to tick, show or tear down: set when our StartLoad
        // ran, cleared once our model is wholly gone (state 0, not ready).
        bool s_owned = false;
        // The party's lead, read every LeadEvery frames (see Life).
        Want s_leadWant;
        bool s_leadOk = false;
        u32 s_leadAge = 0;
        const u32 LeadEvery = 15;

        // Outlines: the game has a drawing pass only for a story scene's own Pokemon, off while none is loaded. It takes
        // everything of the scene marked for it, also things never meant to be seen that way: the square around each
        // footprint in sand, small parts of the surfboards at a beach. While ours is out, only our model gets its outline
        // there. The pass (vtable 0x64DA1C) draws in slot 3, (pass, picture to draw into); for each entry it asks a picker
        // (0x64E5B4) for the shader, 0 = not in this pass (the game's own answer for materials of outline type 2). An
        // entry's object is at +0x18 (its +0x48), its material's type at [[+0x48] +0x28] +0x25C. Type 3 stays in: people,
        // who only hide the outline of what is behind them.
        const u32 OutlinePassSlot = 0x64DA28, FnOutlinePass = 0x431080, OutlinePickSlot = 0x64E5B4, FnOutlinePick = 0x4C4474;
        bool s_fixLines = true;
        bool s_linesOn = false;                         // only while the pass draws
        u32 s_linesNode[2] = { 0, 0 };                  // our model's object (0: still loading)
        u32 s_linesKept = 0, s_linesOut = 0;            // the last frame's

        u32 OutlinePick(u32 self, u32 context, u32 entry)
        {
            if (s_linesOn)
            {
                const u32 node = *(const u32 *)(entry + 0x18) - 0x48;
                if (node != s_linesNode[0] && node != s_linesNode[1]
                    && *(const u32 *)(*(const u32 *)(*(const u32 *)(entry + 0x48) + 0x28) + 0x25C) != 3) { s_linesOut++; return 0; }
                s_linesKept++;
            }
            return ((u32 (*)(u32, u32, u32))FnOutlinePick)(self, context, entry);
        }
        void OutlinePass(u32 pass, u32 target)
        {
            const u32 trial = s_owned && s_fixLines ? Trial() : 0;
            if (trial)
            {
                s_linesKept = s_linesOut = 0;
                for (u32 slot = 0; slot < 2; slot++)
                {
                    const u32 m = SlotModelOf(trial, slot), pm = m ? Read32(m + 0x20) : 0;
                    s_linesNode[slot] = pm ? Read32(pm + 4) : 0;
                }
                s_linesOn = true;
            }
            ((void (*)(u32, u32))FnOutlinePass)(pass, target);
            s_linesOn = false;
        }
        void InstallOutlinePass(void)
        {
            if (Read32(OutlinePassSlot) != FnOutlinePass || Read32(OutlinePickSlot) != FnOutlinePick) return;
            Process::Patch(OutlinePickSlot, (u32)&OutlinePick);
            Process::Patch(OutlinePassSlot, (u32)&OutlinePass);
        }
        u32 s_brightLoader = 0;         // the loader whose brightness byte we set (Brighten), and in which zone:
        u16 s_brightZone = 0;           // the next map's loader can stand at the same address
        // Our model is gone, or was never ours: drop every flag of it without calling the game.
        void ForgetModel(void)
        {
            s_brightLoader = 0;
            s_owned = false; s_shown = false; s_follow = false; s_placed = false; s_tick = false;
            s_tinted = false; s_rec = Rec::Out; s_recallScale = 1.0f; s_blockT = 0; s_trailBlockT = 0; s_noRoom = false; s_shWant = false;
            s_recallNow = false; s_loadStuck = false; s_finishTried = false; s_loadFrames = 0; s_tearFrames = 0;
            if (s_actor.on) s_actor.placed = false;
            RestoreLend();   // both only undo what is still ours
            RemoveShim();
        }

        // Our load is past its time, or a scene starts while it still waits for its heap (JudgeLoad). In state 1
        // nothing has been made or read yet: the loader goes back to idle and the scene finds it free.
        void WatchLoad(u32 trial, bool busy)
        {
            if (!s_owned || !s_tick) return;
            const u8 state = *(const u8 *)(trial + TrialState);
            const FollowerRules::LoadFate fate = FollowerRules::JudgeLoad(state, s_loadFrames, busy && s_finishTried);
            if (fate == FollowerRules::LoadFate::CallOff)
            {
                *(volatile u8 *)(trial + TrialState) = 0;
                s_callOffs++;
                s_guardBackoff = 600;
                s_log.Say("follower: load called off after %lu frames: no heap for species %u", (unsigned long)s_loadFrames, (unsigned)s_loaded.species);
                ForgetModel();
                if (s_callOffs >= 3) s_gaveUp = true;
            }
            else if (fate == FollowerRules::LoadFate::Stuck && !s_loadStuck)
            {
                s_loadStuck = true; s_gaveUp = true; s_stuckLoads++;
                RemoveShim();   // a scene's own Pokemon must not get our form and colours
                s_log.Say("follower: load of species %u stuck in state %u, given up", (unsigned)s_loaded.species, (unsigned)state);
            }
        }

        // The game's shared Pokémon loader (trial +0x10) notes at +0x3C that it made memory blocks for a model, and
        // its own teardown (FieldRo 0x6E61AC) frees them but leaves the note standing. The Poké Finder uses the same
        // loader without such blocks: closing its camera then freed what was never made, and the game ended on a
        // black screen. Taken back once our model is wholly gone; without a follower it is 0 there too.
        void ClearBlocksNote(u32 trial)
        {
            const u32 loader = Read32(trial + 0x10);
            if (loader != 0 && (loader & 3) == 0 && Readable(loader, 0x58)) *(volatile u8 *)(loader + 0x3C) = 0;
        }

        // Indoors the game shows a scene's own Pokemon at 70 % brightness: the loader's byte +0x3D, from the area's data
        // when it is made, is 0 there and its frame step (FieldRo 0x6E5F88) then tints them 0.7 instead of 1.0. Beside
        // the people, who keep their light, ours looked too dark. Set while ours is out, and taken back for the scenes.
        bool s_fixBright = true;
        void Brighten(u32 trial, bool on)
        {
            const u32 loader = trial ? Read32(trial + 0x10) : 0;
            if (loader == 0 || (loader & 3) != 0 || !Readable(loader, 0x58)) { s_brightLoader = 0; return; }
            volatile u8 &full = *(volatile u8 *)(loader + 0x3D);
            const u16 zone = ReadWhere().zone;
            if (on && full == 0) { full = 1; s_brightLoader = loader; s_brightZone = zone; }
            else if (!on && s_brightLoader == loader && s_brightZone == zone) full = 0;
            if (!on) s_brightLoader = 0;
        }

        void Unload(u32 trial)
        {
            // Never mid-load (states 1-6): the steps below would push the load on, then RestoreLend,
            // RemoveShim and s_tick = false left it half-made with nobody ticking it, holding its heap.
            const u8 st = *(const u8 *)(trial + TrialState);
            if (st >= 1 && st <= 6) return;
            if (s_tinted)
            {
                const u32 m = SlotModelOf(trial, (u32)s_trackSlot), pm = m ? Read32(m + 0x20) : 0;
                // Hidden first: tearing down a model that was still drawn mid-recall (tinted and
                // shrinking) froze the game; a hidden one unloads cleanly.
                if (pm && Readable(pm + 0x1680, 0x20))
                {
                    if (s_rec == Rec::Going || s_rec == Rec::Coming) ((void (*)(u32, bool))FnSetVisible)(pm, false);
                    if (s_tinted) ((void (*)(u32))FnCleanColor)(pm);
                }
            }
            s_tinted = false; s_rec = Rec::Out; s_recallScale = 1.0f; s_blockT = 0; s_trailBlockT = 0; s_noRoom = false; s_shWant = false;
            s_follow = false; s_shown = false; s_placed = false; s_showAway = false; s_swapWait = 0;
            if (*(const u8 *)(trial + 0x15) && *(const u8 *)(trial + TrialState) == 0)
                ((void (*)(u32))FnUnLoad)(trial);
            // 40 steps a frame: far more than most need. One that never ends gets one.
            const int most = s_tearFrames > FollowerRules::TeardownMax ? 1 : 40;
            for (int i = 0; i < most && *(const u8 *)(trial + TrialState) != 0; i++)
                ((void (*)(u32))FnUpdate)(trial);
            if (*(const u8 *)(trial + TrialState) == 0 && *(const u8 *)(trial + 0x15) == 0)
            {
                if (FollowerRules::MayTryAgain(s_tearFrames, s_stuckTears, s_stuckLoads))
                {
                    s_gaveUp = false;
                    s_log.Say("follower: species %u finished unloading after %lu frames", (unsigned)s_loaded.species, (unsigned long)s_tearFrames);
                }
                if (s_owned) { ClearBlocksNote(trial); Brighten(trial, false); }
                s_owned = false; s_tearFrames = 0;
            }
            else if (++s_tearFrames == FollowerRules::TeardownMax)
            {
                s_gaveUp = true; s_stuckTears++;
                s_log.Say("follower: species %u never finished unloading (state %u), given up", (unsigned)s_loaded.species, (unsigned)*(const u8 *)(trial + TrialState));
            }
            RestoreLend();
            RemoveShim();
            s_tick = false; s_recallNow = false; s_loadStuck = false; s_finishTried = false;
            s_lifeUnloads++;
        }

        // The largest piece left in the memory our model came from.
        u32 PoolLeft(void)
        {
            const u32 gm = Read32(0x6A59C4), res = gm ? Read32(gm + 0x2C) : 0, event = res ? Read32(res + 0x68) : 0;
            return HeapLargest(HeapLive(event) ? event : Read32(Read32(HeapTable) + (u32)s_lendId * 8));
        }

        // One line per Pokémon and app start: how much of what it borrowed (LendSize) the model leaves unused, and what is left for the game.
        void SayMemory(u32 trial)
        {
            static u16 s_said[16] = {}; static u32 s_saidN = 0;
            for (u16 sp : s_said) if (sp == s_loaded.species) return;
            s_said[s_saidN++ % 16] = s_loaded.species;
            const u32 th = Read32(trial + 8), fn = HeapFn(th, 0x28);
            s_log.Say("follower: species %u form %u is out, %lu KB of its own heap unused, %lu KB left for the game", (unsigned)s_loaded.species,
                      (unsigned)s_loaded.form, (unsigned long)(fn ? ((u32 (*)(u32))fn)(th) / 1024 : 0), (unsigned long)(PoolLeft() / 1024));
        }

        void Life(u32 trial, u32 manager)
        {
            const bool event = manager && (Read32(manager) != 0 || Read32(manager + 8) != 0);
            if (event && Read32(manager)) s_lastEventVt = Read32(Read32(manager));
            // A field script (a story scene, a trigger) counts as busy too: some take control of
            // the player without the event manager (14 Dec: Mahalo Trail, the bridge).
            const bool script = CutsceneSkipScriptRunning();
            const WhereState w = ReadWhere();
            // On Lapras or Sharpedo there is none: it is put away as for an event, and comes back on land.
            // The first move on the water needs more than 320 KB of heap 11 for a moment. With 4400 KB lent our
            // model left 20 KB, and Lapras stood still for good (22 Dec, beside Lana's dock).
            const u32 ground = w.valid && w.player && Readable(w.player + FollowerRules::GroundMask) ? Read32(w.player + FollowerRules::GroundMask) : 0;
            const u32 table = w.valid && w.player && Readable(w.player + FollowerRules::MoveTable) ? Read32(w.player + FollowerRules::MoveTable) : 0;
            const u32 kind = table && Readable(table) ? Read32(table) : 0;
            const bool rode = s_ride.on, rides = FollowerRules::RideNow(s_ride, kind, ground, s_fixWater, s_fixRide && !s_actor.on);
            if (rides && !rode && s_rideSaid < 5)
            {
                s_rideSaid++;
                s_log.Say("follower: none in zone %u, on a ride (kind %08lX, ground %lu)", (unsigned)w.zone, (unsigned long)kind, (unsigned long)ground);
            }
            const bool busy = event || script || rides;
            {
                const u64 now = svcGetSystemTick();
                FollowerRules::CalmIn in;
                in.dt = s_calmTick ? (float)(now - s_calmTick) / 268111856.0f : 0.0f;
                s_calmTick = now;
                in.x = w.x / s_upm; in.z = w.z / s_upm; in.zone = w.zone;
                in.event = event || script || !w.valid; in.ride = rides || s_push.away;
                in.out = s_shown && s_follow && s_rec != Rec::Away; in.blocked = s_noRoom && s_shown && s_rec == Rec::Away;
                FollowerRules::CalmStep(s_calm, in);
            }
            if (script && !event) s_scriptBusy++;
            u8 state = *(const u8 *)(trial + TrialState);
            const u8 ready = *(const u8 *)(trial + 0x15);
            {
                // Pushing the stick and going nowhere, with nothing running that would explain it: said in the log. Put
                // away, at once and without its ball, only while the pool our model is in is short of memory.
                s16 sx = 0, sy = 0;
                ButtonsGameStick(sx, sy);
                const FollowerRules::PushDo push = FollowerRules::PushStep(s_push, w.x, w.z, sx, sy, s_fixPush && !busy && w.valid && s_shown && !s_actor.on,
                                                                          s_owned && s_ownFromPool ? s_poolNow : FollowerRules::PushUnknown);
                if (push == FollowerRules::PushDo::PutAway)
                {
                    s_pushAways++;
                    if (s_pushAways <= 5)
                        s_log.Say("follower: put away in zone %u, you pushed and didn't move (%lu KB left for the game)", (unsigned)w.zone,
                                  (unsigned long)(s_poolNow / 1024));
                    Unload(trial);
                    return;
                }
                if (push == FollowerRules::PushDo::Say)
                {
                    s_pushStills++;
                    if (s_pushStills <= 5)
                        s_log.Say("follower: you pushed and didn't move in zone %u (%lu KB left for the game)", (unsigned)w.zone,
                                  (unsigned long)(PoolLeft() / 1024));
                }
            }
            if (busy || !w.valid)
            {
                s_quiet = 0;
                s_leadAge = 0;                                            // read the lead afresh after it
                // The scene's own model (it shows Pokémon through the same loader): never ours.
                if (!s_owned) return;
                // Mid-load (states 1-6): finished now, before the event's first update, then torn
                // down (FinishLoadNow). If it can't finish, the load goes on over the next frames and
                // the scene's script is held meanwhile (FollowerHoldScript): it loads its own Pokémon
                // (Nebby) through the same loader, and doing that during our load hung the game
                // (14 Dec, Mahalo Trail and the bridge).
                if (state >= 1 && state <= 6)
                {
                    // Once per load: each try can sleep 150 ms, and one that failed fails again.
                    if (busy && !s_finishTried)
                    {
                        s_finishTried = true;
                        if (FinishLoadNow(trial, !s_holdOn || s_actor.on || s_lifeSpecies == -2)) { Unload(trial); return; }
                    }
                    WatchLoad(trial, busy);
                    return;
                }
                // Tear down now, or finish it: a model needs two frames, the second after the game has drawn once more.
                // No waiting for it in here: 60 ms of it never finished one sooner, and the talk or scene
                // that had just begun ended at once, unread (Necrozma, the Altar's portal, 23 Dec).
                if ((state == 0 && ready) || state >= 7) Unload(trial);
                return;
            }
            s_quiet++;
            // The loader holds what a scene loaded: never shown as the follower, and only emptied when no
            // Pokémon stands in it any more (FollowerRules::MayClearLeftover).
            if (!s_owned && (ready || state != 0))
            {
                const int models = (SlotModelOf(trial, 0) != 0) + (SlotModelOf(trial, 1) != 0);
                if (FollowerRules::MayClearLeftover(state, models, s_quiet, s_actor.on)) Unload(trial);
                else if (s_quiet == FollowerRules::QuietFrames + 1 && s_leftovers < 5)
                {
                    s_leftovers++;
                    s_log.Say("follower: waits in zone %u, a scene's own Pokemon still stands here", (unsigned)w.zone);
                }
                return;
            }
            // Tearing down can take more than Unload's 40 steps (a big model's buffers): keep
            // stepping it, or the slot sat in state 7 and the next lead never loaded.
            if (state >= 7) { Unload(trial); return; }
            if (state != 0) { WatchLoad(trial, false); return; }   // loading: the tick drives it
            if (s_gaveUp && s_owned && ready) { Unload(trial); return; }   // it came after all, long after its time
            if (s_gaveUp || (s_push.away && !s_actor.on)) return;
            const u32 model = SlotModelOf(trial, 0);
            if (ready && model == 0) { Unload(trial); s_calm.fresh = true; return; }   // the field dropped our model (menus)
            // follower_safety: refused in Festival Plaza a moment ago, in this zone: no
            // party decode or Plaza check every frame; asked again every PlazaRetry frames.
            if (s_fixSafety && !ready && !s_actor.on && !FollowerRules::PlazaMayTry(s_plaza, w.zone, s_gameFrames)) { s_plazaSkips++; return; }
            Want want = s_want;
            if (s_actor.on)
            {
                want = Want();
                want.species = s_actor.species; want.form = s_actor.form; want.shiny = s_actor.shiny;
            }
            else if (s_lifeSpecies == -2) return;   // the actor is gone; FollowerActorClear unloads it
            else if (s_lifeSpecies > 0) want.species = (u16)s_lifeSpecies;   // test: a forced species (form/shiny from "follow look")
            else
            {
                // Not every frame: ReadParty decodes all six Pokémon through several hundred checked
                // reads (each a kernel memory query), on the game thread, in every field frame.
                if (s_leadAge == 0 || s_leadAge >= LeadEvery) { s_leadOk = LeadWant(s_leadWant); s_leadAge = 0; }
                s_leadAge++;
                if (!s_leadOk) return;
                want = s_leadWant;
            }
            const bool changed = !FollowerRules::SameLook(want, s_loaded);
            if (ready && changed && s_quiet > 20)   // the lead changed: reload as the new one
            {
                // follower_ball: back into its ball first, never just gone (owner, 13 Dec).
                // fixBall is volatile, read once: "follow fix ball" can change it from the plugin thread.
                const bool ball = s_fixBall;
                const FollowerRules::Swap sw = FollowerRules::LeadSwap(ball && !s_actor.on, s_shown && s_follow, (int)s_rec, s_swapWait);
                if (sw == FollowerRules::Swap::Recall) { if (s_swapWait == 0) s_swapRecalls++; s_recallNow = true; s_swapWait++; return; }
                if (sw == FollowerRules::Swap::Wait) { s_swapWait++; return; }
                Unload(trial); s_calm.fresh = true; return;
            }
            s_swapWait = 0;
            if (!ready && s_quiet > 20)
            {
                // Not yet back after a ride or a script the player never noticed (FollowerRules::Calm): not loaded either, so
                // its memory stays with the game. It takes about 0.3 s to load.
                if (!s_actor.on && !FollowerRules::CalmMayCome(s_calm, 0.0f, 0.3f)) return;
                if (QuickSaveRunning()) return;   // one thing at a time: the save writes, the model reads
                s_want = want; s_loaded = want; s_gSpecies = want.species; s_gForm = want.form;
                s_shMidOk = false; s_slopeOk = false; s_jWMax = 0;
                SizeFor(want.species, want.form);
                s_plazaRefusedNow = false;
                if (StartLoad(trial, 0, want.species, 0, 0x3F800000)) { s_owned = true; InstallOutlinePass(); s_ownTrial = trial; s_loadFrames = 0; s_finishTried = false; s_loadStuck = false; s_lifeLoads++; s_plaza = FollowerRules::PlazaMemo(); }
                else if (s_plazaRefusedNow) FollowerRules::PlazaRemember(s_plaza, w.zone, s_gameFrames);
                return;
            }
            if (ready && model && !s_shown && !s_offWant)
            {
                SayMemory(trial);
                Brighten(trial, s_fixBright);
                ((void (*)(u32, s32, bool))FnDisp)(trial, 0, true);
                s_trackSlot = 0; s_placed = false; s_curAnim = -1; s_lastTick = 0; s_follow = !s_actor.on; s_shown = true;
                s_callOffs = 0;   // three in a row end it for the session, not three in ten hours
                if (s_actor.on) { s_actor.placed = false; s_actor.tick = 0; s_comeOnShow = false; }
                // Switched on from Options: out of the ball (waits in it until there's room).
                if (s_comeOnShow) { s_comeOnShow = false; s_rec = Rec::Away; s_recT = 0; FollowerRules::CalmInBall(s_calm); }
                // follower_ball: every appearance (after a door, battle, talk or lead change)
                // comes out of its ball behind them instead of popping in.
                else if (s_fixBall && !s_actor.on) { s_rec = Rec::Away; s_recT = 0; s_showAway = true; FollowerRules::CalmInBall(s_calm); }
            }
        }
    }

    void FollowerSetEnabled(bool on, bool live)
    {
        if (on && !GameFits()) return;      // said in the log at the start (StartFollowerHooks)
        if (on)
        {
            s_offWant = false;
            s_gaveUp = false; s_callOffs = 0;
            if (s_lifeSpecies != 0 && s_lifeSpecies != -2) return;
            // Event heap 11, LendSize of it lent to the model loader.
            s_lendId = 11; s_lendSize = LendSize;
            s_comeOnShow = live;
            s_lifeSpecies = -1;   // the party's lead
        }
        else if (s_lifeSpecies == -2)
            ;   // the story actor holds the slot; it goes when the event clears it
        else if (s_lifeSpecies != 0 || s_shown)
            s_offWant = true;
    }

    bool FollowerEnabled(void) { return s_lifeSpecies != 0 && s_lifeSpecies != -2 && !s_offWant; }

    void FollowerSetOptions(bool safety, bool ball, bool skipFainted)
    {
        s_fixSafety = safety; s_fixBall = ball; s_fixFainted = skipFainted;
    }

    namespace
    {
        // The story actor's frame (game thread): stand at its spot or glide along its move.
        void ActorFrame(u32 trial)
        {
            const u32 m = SlotModelOf(trial, (u32)s_trackSlot), pm = m ? Read32(m + 0x20) : 0;
            if (!pm || !Readable(pm, 8)) return;
            s_actorFrames++;
            const u64 now = svcGetSystemTick();
            float dt = s_actor.tick ? (float)(now - s_actor.tick) / 268111856.0f : 1.0f / 30.0f;
            s_actor.tick = now;
            if (dt > 0.1f) dt = 0.1f;
            float yaw = s_actor.yaw;
            bool run = false;
            if (s_actor.moving)
            {
                s_actor.t = s_actor.t + dt;
                const float k = s_actor.dur > 0.01f ? s_actor.t / s_actor.dur : 1.0f;
                const float dx = s_actor.toX - s_actor.fromX, dz = s_actor.toZ - s_actor.fromZ;
                if (k >= 1.0f)
                {
                    s_actor.x = s_actor.toX; s_actor.z = s_actor.toZ; s_actor.yaw = s_actor.endYaw;
                    s_actor.moving = false;
                    yaw = s_actor.endYaw;
                }
                else
                {
                    s_actor.x = s_actor.fromX + dx * k; s_actor.z = s_actor.fromZ + dz * k;
                    yaw = std::atan2(dx, dz) * 57.29578f;   // Where's yaw: 0 = +z (south), 90 = +x (east)
                    run = true;
                }
            }
            const float v[3] = { s_actor.x, s_actor.y, s_actor.z };
            ((void (*)(u32, const float *))FnSetPos)(pm, v);
            const float r[3] = { 0.0f, yaw * 3.14159265f / 180.0f, 0.0f };
            ((void (*)(u32, const float *, s32))FnSetRot)(pm, r, s_rotOrder);
            const float sc[3] = { s_scale, s_scale, s_scale };
            ((void (*)(u32, const float *))FnSetScale)(pm, sc);
            ((void (*)(u32, bool))FnSetVisible)(pm, s_actor.visible);
            PlayAnimOnce(trial, run ? s_animRun : s_animIdle);
            s_shWant = false;   // no follower shadow under it
            s_actor.placed = true;
        }
    }

    void FollowerActorSet(u16 species, u8 form, bool shiny)
    {
        if (!GameFits()) return;            // its scene goes on without it
        s_actor.species = species; s_actor.form = form; s_actor.shiny = shiny;
        s_actor.moving = false; s_actor.visible = true; s_actor.placed = false;
        if (s_lifeSpecies == 0) { s_lifeSpecies = -2; s_lendId = 11; s_lendSize = LendSize; }
        s_offWant = false;
        s_actor.on = true;
    }

    void FollowerActorPlace(float x, float y, float z, float yawDeg)
    {
        s_actor.moving = false;
        s_actor.x = x; s_actor.y = y; s_actor.z = z; s_actor.yaw = yawDeg;
    }

    void FollowerActorMove(float x, float z, float seconds, float yawDeg)
    {
        s_actor.fromX = s_actor.x; s_actor.fromZ = s_actor.z;
        s_actor.toX = x; s_actor.toZ = z; s_actor.endYaw = yawDeg;
        s_actor.t = 0; s_actor.dur = seconds;
        s_actor.moving = true;
    }

    void FollowerActorVisible(bool on) { s_actor.visible = on; }
    bool FollowerActorShown(void) { return s_actor.on && s_shown && !s_follow && s_actor.placed; }
    bool FollowerActorMoving(void) { return s_actor.moving; }

    void FollowerActorClear(void)
    {
        if (!s_actor.on) return;
        s_actor.on = false;
        s_actor.moving = false;
        if (s_lifeSpecies == -2) s_offWant = true;   // following Pokémon is off: unload it
    }

    std::string FollowerActorStatus(void)
    {
        return Utils::Format("actor: %s species %u, shown %d placed %d moving %d visible %d at %.0f %.0f %.0f yaw %.0f, frames %lu, life %ld",
                             s_actor.on ? "on" : "off", (unsigned)s_actor.species, (int)s_shown, (int)s_actor.placed,
                             (int)s_actor.moving, (int)s_actor.visible, (double)s_actor.x, (double)s_actor.y, (double)s_actor.z,
                             (double)s_actor.yaw, (unsigned long)s_actorFrames, (long)s_lifeSpecies);
    }

    void FollowerSetSceneManager(u32 sceneManager) { s_sceneManager = sceneManager; }

    bool FollowerLoadingModel(void)
    {
        return s_tick && !s_loadStuck;
    }

    namespace
    {
        // The least heap 11 had left, in one piece, while no model of ours was in it, and while one was: how much
        // the game itself takes there, so how much the follower may borrow ("follow pool"). The game stops for
        // good when a request there fails (its own panic at 0x3FD518; 11 minutes into a session, 23 Dec: 58 KB
        // for a file, 20 KB left).
        u32 s_poolLow[2] = { ~0u, ~0u }, s_poolTop = 0;
        u16 s_poolZone[2] = {};
        void WatchPool(void)
        {
            const u32 arr = Read32(HeapTable), heap = arr ? Read32(arr + 11 * 8) : 0;
            const u32 left = HeapLargest(heap);
            s_poolNow = left ? left : ~0u;
            if (left == 0) return;
            const int ours = s_lentParent != 0 || (s_owned && s_ownFromPool) ? 1 : 0;
            if (left > s_poolTop) s_poolTop = left;
            if (left < s_poolLow[ours]) { s_poolLow[ours] = left; s_poolZone[ours] = ReadWhere().zone; }
        }
    }

    bool FollowerHoldEvents(u32 manager)
    {
        static FollowerRules::Hold s_events;
        // A Pokemon an event placed too: any event of the game unloads it (Life), and that event's battle takes the same
        // 2.3 MB. Once it is gone s_owned is false, and nothing waits.
        if (!s_auto || !s_holdOn || !s_owned) return false;
        // A load or teardown that never ends: the event goes on without us, now and from here on.
        if (!FollowerRules::WorthWaiting(s_loadStuck, s_tearFrames)) return false;
        if (manager == 0 || Read32(manager) == 0) return false;
        const u32 trial = Trial();
        if (trial == 0 || !Readable(trial, 0x50)) return false;
        if (*(const u8 *)(trial + TrialState) == 0 && *(const u8 *)(trial + 0x15) == 0) { s_events = FollowerRules::Hold(); return false; }
        if (!FollowerRules::HoldOn(s_events, s_gameFrames)) return false;
        s_eventHolds++;
        return true;
    }

    bool FollowerHoldScript(void)
    {
        if (s_holdTest > 0) { s_holdTest--; s_holdFrames++; return true; }
        // Never for a scene's own model loading, nor for one of ours that never ends.
        if (!s_auto || !s_holdOn || !s_owned || !FollowerRules::WorthWaiting(s_loadStuck, s_tearFrames)) return false;
        const u32 trial = Trial();
        if (trial == 0 || !Readable(trial, 0x50)) return false;
        const u8 state = *(const u8 *)(trial + TrialState), ready = *(const u8 *)(trial + 0x15);
        if (state == 0 && !ready) { s_hold = FollowerRules::Hold(); return false; }
        // Loaded: only the field's running script (a scene), which Life unloads it for this frame.
        // Loading or tearing down (1-6, 7+): any script, until Life has finished and unloaded it.
        if (state == 0 && !CutsceneSkipScriptRunning()) { s_hold = FollowerRules::Hold(); return false; }
        // Never hold a script for long: a load takes a few frames.
        if (!FollowerRules::HoldOn(s_hold, s_gameFrames)) return false;
        s_holdFrames++;
        if (s_hold.run == 1) s_holds++;
        return true;
    }

    std::string StartFollowerHooks(void)
    {
        if (!GameFits()) return "follower: not in Ultra Moon (its code lies elsewhere): no following Pokemon";
        EnsureShadowHook();
        return Utils::Format("follower: shadow hook %s", s_shadowHooked ? "ok" : "FAILED");
    }

    void FollowerGameTick(u32 manager)
    {
        s_gameFrames++;
        // Every frame while a model of ours is there, comes or goes: the follower steps back by what is left (s_poolNow).
        // Otherwise it only feeds "follow pool": 4 times a second while following is on, and not at all with it off (it
        // walks the pool's list of free memory, and nobody asks for it then).
        if (s_owned || s_tick || s_lent || s_lentParent != 0 || (s_lifeSpecies != 0 && s_gameFrames % 15 == 0)) WatchPool();
        UltraSpaceModelTick();   // "uspace model on": the beast shim, on this thread (Encounters.cpp)
        if (s_gameFrames % 30 == 0)   // research only ("follow" prints it): twice a second is plenty
        {
            const u32 gm = Read32(0x6A59C4), res = gm ? Read32(gm + 0x2C) : 0, h = res ? Read32(res + 0x68) : 0;
            if (h != 0 && Readable(h))
            {
                s_eventHeapFrames++;
                if (h != s_eventHeap)
                {
                    s_eventHeap = h;
                    s_eventHeapId = -1;
                    const u32 arr = Read32(HeapTable), n = Read32(HeapTable + 4);
                    for (u32 id = 0; id < n && id < 256; id++)
                        if (Read32(arr + id * 8) == h) { s_eventHeapId = (s32)id; break; }
                    // Diagnostics only, and no call through the heap's own function table: a stale
                    // +0x68 would send the game thread into garbage.
                    s_eventHeapFree = 0;
                }
            }
        }
        const u32 trial = Trial();
        // The loader our model was in is gone (back to the title): the model went with it. Whatever is at the old
        // address now, or in a new loader, isn't ours to step or tear down.
        if (s_owned && trial != s_ownTrial && s_ownTrial != 0)
        {
            ForgetModel();
            s_ownTrial = 0; s_staleFixes++;
            s_leadOk = false; s_leadAge = 0; s_quiet = 0;   // another save, perhaps: the lead is read afresh
            s_log.Say("follower: the game started over, model forgotten");
        }
        if (trial == 0 || !Readable(trial, 0x50)) return;
        // Not a loader (its memory in other use while the game starts over): states end at about 10, ready is 0 or 1.
        if (*(const u8 *)(trial + TrialState) >= 0x20 || *(const u8 *)(trial + 0x15) > 1) return;
        if (s_owned && s_tick) s_loadFrames++;
        if (s_fixSafety)
        {
            // Our flags say a model of ours is out, but the loader is empty and idle (a soft
            // reset to the title with it out, or the game cleared the slot). Left as they were, the
            // next model never showed (s_shown) and the next scene's own load was taken for ours
            // (s_owned: finished and torn down under the scene, the 14 Dec freeze). Inferred from
            // the code, not seen on a device.
            FollowerRules::Slot sl;
            sl.state = *(const u8 *)(trial + TrialState); sl.ready = *(const u8 *)(trial + 0x15) != 0;
            sl.owned = s_owned; sl.shown = s_shown; sl.ticking = s_tick;
            if (FollowerRules::StaleFlags(sl))
            {
                ForgetModel();
                s_staleFixes++; s_calm.fresh = true;   // the field was gone in between
                Ev("stale flags cleared (loader empty)");
            }
        }
        if (s_offWant)
        {
            // Switched off: once it is back in its ball (or was never shown), unload it and free its memory.
            const u8 state = *(const u8 *)(trial + TrialState), ready = *(const u8 *)(trial + 0x15);
            // Still loading: s_auto stays on so the tick finishes the load; then it is unloaded here.
            if ((!s_shown || !s_follow || s_rec == Rec::Away) && !(s_owned && state >= 1 && state <= 6))
            {
                if (s_owned && (ready || state != 0)) Unload(trial);
                // Only once it is really gone. A teardown of more than one frame was left standing here, with nobody
                // to finish it: its memory stayed taken, and the next battle had to do without them.
                if (!s_owned)
                {
                    s_offWant = false; s_lifeSpecies = 0; s_auto = false;
                    s_loaded = Want{}; s_gSpecies = 0; s_gForm = 0;
                    // Switched on again, it reads the party afresh: the lead may be another one by then.
                    s_leadWant = Want{}; s_leadOk = false; s_leadAge = 0; s_quiet = 0;
                    s_calm = FollowerRules::Calm(); s_calmTick = 0; s_ride = FollowerRules::Ride();
                }
                else return;
            }
        }
        if (s_lifeSpecies != 0) { s_auto = true; Life(trial, manager); }
        const Op op = s_op;
        if (op != Op::None)
        {
            s_op = Op::None;
            switch (op)
            {
            case Op::Load:
                StartLoad(trial, s_a, s_b, s_c, s_d);
                break;
            case Op::Disp:
            case Op::Hide:
                if (SlotModelOf(trial, (u32)s_a)) ((void (*)(u32, s32, bool))FnDisp)(trial, s_a, op == Op::Disp);
                break;
            case Op::Shadow:
                if (SlotModelOf(trial, (u32)s_a)) ((void (*)(u32, s32, bool))FnShadow)(trial, s_a, s_b != 0);
                break;
            case Op::Anim:
                if (SlotModelOf(trial, (u32)s_a)) ((void (*)(u32, s32, s32))FnPlayAnim)(trial, s_a, s_b);
                break;
            case Op::Del:
                if (SlotModelOf(trial, (u32)s_a)) ((void (*)(u32, s32))FnDel)(trial, s_a);
                break;
            case Op::Heaps:
            {
                const u32 arr = Read32(HeapTable), n = Read32(HeapTable + 4);
                u32 k = 0;
                for (u32 id = 0; id < n && id < 256 && k < 48; id++)
                {
                    const u32 heap = Read32(arr + id * 8), flags = Read32(arr + id * 8 + 4);
                    if (heap == 0 || !(flags & 1) || !Readable(heap)) continue;
                    const u32 vt = Read32(heap);
                    if (!Readable(vt + 0x2C)) continue;
                    HeapInfo &h = s_heaps[k++];
                    h.id = (s32)id; h.heap = heap;
                    h.free = ((u32 (*)(u32))Read32(vt + 0x28))(heap);
                    h.largest = ((u32 (*)(u32, u32))Read32(vt + 0x2C))(heap, 4);
                }
                s_heapCount = k;
                {
                    // The trial's own heap (+8, made in state 1): how much of it the model uses.
                    // (Only with a model loaded: after an unload the pointer stays, and asking the freed heap hung.)
                    const u32 th = *(const u8 *)(trial + 0x15) ? Read32(trial + 8) : 0;
                    s_trialHeap = th; s_trialFree = 0;
                    if (th && Readable(th) && Readable(Read32(th) + 0x2C)) s_trialFree = ((u32 (*)(u32))Read32(Read32(th) + 0x28))(th);
                }
                break;
            }
            case Op::UnLoad:
                ((void (*)(u32))FnUnLoad)(trial);
                s_tick = true;
                break;
            default:
                break;
            }
        }
        if (s_follow) FollowFrame(trial);
        else if (s_actor.on && s_shown) ActorFrame(trial);
        else if (s_track)
        {
            const u32 m = SlotModelOf(trial, (u32)s_trackSlot), pm = m ? Read32(m + 0x20) : 0;
            const WhereState w = ReadWhere();
            if (pm && Readable(pm, 8) && w.valid)
            {
                float v[3] = { w.x + s_dx, w.y + s_dy, w.z + s_dz };
                ((void (*)(u32, const float *))FnSetPos)(pm, v);
                float r[3] = { 0.0f, (float)w.yaw * 3.14159265f / 180.0f, 0.0f };
                ((void (*)(u32, const float *, s32))FnSetRot)(pm, r, s_rotOrder);
            }
        }
        if (s_tick)
        {
            const u8 state = *(const u8 *)(trial + TrialState);
            s_lastState = state;
            // Test: "follow loadpace N" steps a load only every Nth frame (a slow phone's storage).
            if (state != 0 && (s_auto || s_steps > 0) && (s_loadPace <= 1 || state == 1 || state >= 7 || s_gameFrames % s_loadPace == 0))
            {
                if (!s_auto) s_steps--;
                s_hist[s_histPos++ % 16] = state;
                ((void (*)(u32))FnUpdate)(trial);
                s_ticks++;
            }
            const u8 after = *(const u8 *)(trial + TrialState);
            if (s_lent && after != 1) RestoreLend();
            if (after == 0) { s_tick = false; s_loadFrames = 0; RemoveShim(); }
        }
    }

    // Once per plugin frame: a line for the log, or nothing.
    std::string FollowerFrameLog(void)
    {
        char line[FollowerRules::LogRing::Len];
        if (s_log.Take(line)) return line;
        // The game's thread has stopped while a model of ours is out or on its way. Only said: from here nothing can be freed safely.
        static u32 s_seen = 0; static u64 s_since = 0; static bool s_said = false;
        const u64 now = svcGetSystemTick();
        const u32 frames = s_gameFrames;
        if (frames != s_seen || !s_owned || s_since == 0 || now < s_since) { s_seen = frames; s_since = now; s_said = false; return std::string(); }
        if (s_said || now - s_since < 5ull * 268111856ull) return std::string();
        s_said = true;
        return Utils::Format("follower: the game has stood still for 5 s with species %u %s (last loader state %u)", (unsigned)s_loaded.species,
                             s_shown ? "out" : "loading", (unsigned)s_lastState);
    }

    std::string FollowerCommand(const std::string &args)
    {
        const u32 trial = Trial();
        int a = 0, b = 0, c = 0;
        float f = 1.0f, g = 0.0f, h = 0.0f;
        char word[32] = {};
        if (std::sscanf(args.c_str(), "holdtest %d", &a) == 1) { s_holdTest = a > 0 && a < 600 ? (u32)a : 0; return Utils::Format("follow: the next %lu script frames are held", (unsigned long)s_holdTest); }
        if (std::sscanf(args.c_str(), "hold %d", &a) == 1) { s_holdOn = a != 0; return Utils::Format("follow: script hold %s", s_holdOn ? "on" : "off"); }
                if (args == "cutdbg") { s_cutDbgOn = !s_cutDbgOn; return Utils::Format("follow: cutdbg %d", (int)s_cutDbgOn); }
        if (args == "trace on") { s_traceN = 0; s_traceOn = true; return "follow: trace on"; }
        if (args == "trace off") { s_traceOn = false; return Utils::Format("follow: trace off, %lu rows", (unsigned long)s_traceN); }
        if (std::sscanf(args.c_str(), "trace dump %d", &a) == 1)
        {
            std::string o = Utils::Format("trace %lu rows from %d\n", (unsigned long)s_traceN, a);
            for (u32 i = (u32)a; i < s_traceN && i < (u32)a + 60; i++)
            {
                const TraceRow &r = s_trace[i];
                o += Utils::Format("tr %lu %.3f %.3f %.3f %.3f %.2f %.2f %.2f %.0f %u %u %u %d %.3f %.2f %.2f %.4f %u\n", (unsigned long)i, r.hx, r.hz, r.fx, r.fz, r.gap, r.vh, r.vf, r.yaw * 57.29578f, r.rec, r.hop, r.cut, (int)r.anim, r.py, r.lift, r.low, r.scale, r.lowOk);
            }
            return o;
        }
                if (std::sscanf(args.c_str(), "ontrail %d", &a) == 1) { s_onTrail = a != 0; return Utils::Format("follow: on-trail %s", s_onTrail ? "on" : "off"); }
                if (std::sscanf(args.c_str(), "loadpace %d", &a) == 1) { s_loadPace = a < 1 ? 1 : (u32)a; return Utils::Format("follow: load steps every %lu frames", (unsigned long)s_loadPace); }
                if (std::sscanf(args.c_str(), "step %d", &a) == 1) { s_steps = (u32)a; s_tick = true; return Utils::Format("follow: %d steps", a); }
        if (std::sscanf(args.c_str(), "auto %d", &a) == 1) { s_auto = a != 0; return Utils::Format("follow: auto %d", a); }
        if (std::sscanf(args.c_str(), "lend %d %d", &a, &b) == 2) { s_lendId = a; s_lendSize = (u32)b * 1024; return Utils::Format("follow: lend heap %d, %d KB", a, b); }
        if (std::sscanf(args.c_str(), "load %d %d %d %f", &a, &b, &c, &f) >= 2)
        {
            // follow load SLOT SPECIES [FILE [VALUE]]
            s_a = a; s_b = b; s_c = c;
            u32 bits; std::memcpy(&bits, &f, 4); s_d = bits;
            s_op = Op::Load;
            return Utils::Format("follow: load slot %d species %d file %d queued (trial %08lX)", a, b, c, (unsigned long)trial);
        }
        if (std::sscanf(args.c_str(), "disp %d", &a) == 1) { s_a = a; s_op = Op::Disp; return "follow: disp queued"; }
        if (std::sscanf(args.c_str(), "hide %d", &a) == 1) { s_a = a; s_op = Op::Hide; return "follow: hide queued"; }
        if (std::sscanf(args.c_str(), "del %d", &a) == 1) { s_a = a; s_op = Op::Del; return "follow: del queued"; }
        if (std::sscanf(args.c_str(), "anim %d %d", &a, &b) == 2) { s_a = a; s_b = b; s_op = Op::Anim; return "follow: anim queued"; }
        if (std::sscanf(args.c_str(), "shadow %d %d", &a, &b) == 2) { s_a = a; s_b = b; s_op = Op::Shadow; return "follow: shadow queued"; }
        if (std::sscanf(args.c_str(), "at %d %f %f %f", &a, &f, &g, &h) >= 3)
        {
            // follow at SLOT DX DZ [DY]: keep the slot's model at the player plus this offset
            s_trackSlot = a; s_dx = f; s_dz = g; s_dy = h; s_track = true;
            return Utils::Format("follow: tracking slot %d at %+.0f %+.0f %+.0f", a, f, g, h);
        }
        if (std::sscanf(args.c_str(), "order %d", &a) == 1) { s_rotOrder = a; return "follow: order set"; }
        if (std::sscanf(args.c_str(), "go %d", &a) == 1) { s_trackSlot = a; s_placed = false; s_curAnim = -1; s_lastTick = 0; s_follow = true; return "follow: following"; }
        if (std::sscanf(args.c_str(), "atype %d", &a) == 1) { s_animType = a; return Utils::Format("follow: anim type %d", a); }
        if (std::sscanf(args.c_str(), "size %f", &f) == 1)
        {
            s_sizeForce = f;   // 0 = by height
            SizeFor(s_loaded.species, s_loaded.form);
            return Utils::Format("follow: size %.2f (scale %.3f, radius %.2f m, height %.1f m)", f, s_scale, s_rMon, SpeciesFormHeightM(s_loaded.species, s_loaded.form));
        }
        if (args == "dims")
        {
            // Measurements in real metres at the model's own size (scale 1): box x (across), y (up),
            // z (along); the skeleton's reach since qa reset; the shown scale and Pokedex height.
            const float u = s_upm, *b = s_boxRaw;
            return Utils::Format("follow dims: sp %u h %.2f scale %.3f box x %.2f..%.2f y %.2f..%.2f z %.2f..%.2f j lat %.2f..%.2f al %.2f..%.2f up %.2f fp side %.2f front %.2f back %.2f ht %.2f rmon %.2f shmid %.2f %.2f big %d hang-frames %lu",
                                 (unsigned)s_gSpecies, SpeciesFormHeightM(s_gSpecies, s_gForm), s_scale, b[0] / u, b[4] / u, b[1] / u, b[5] / u, b[2] / u, b[6] / u,
                                 s_dLat[0] / u, s_dLat[1] / u, s_dAl[0] / u, s_dAl[1] / u, s_dUp / u, s_fp.side, s_fp.front, s_fp.back, s_fp.height, s_rMon, s_shMidLat, s_shMidAl, BigNow() ? 1 : 0, (unsigned long)s_hangFrames);
        }
        if (std::sscanf(args.c_str(), "shj %d", &a) == 1) { s_shJoints = a != 0; return Utils::Format("follow: shadow under the %s", s_shJoints ? "skeleton" : "box"); }
        if (args == "qa reset")
        {
            for (int i = 0; i < 4; i++) { s_qaLo[i] = 9e9f; s_qaHi[i] = -9e9f; s_qaN[i] = 0; }
            s_qaYawStep = 0; s_qaHaveYaw = false; s_minClear = 9.0f; s_pushes = 0; s_backoffs = 0;
            s_qaCalls = 0; s_qaMoving = 0; s_qaPlayerMoving = 0; s_qaAnimMiss = 0; s_qaRestless = 0; s_sideBlocks = 0; s_qaWall = 0; s_qaWallMax = 0; s_viewHidden = 0; s_viewMoves = 0; s_viewNone = 0; s_restUses = 0; s_restNone = 0; s_qaDrawnHidden[0] = s_qaDrawnHidden[1] = 0; for (int i = 0; i < 4; i++) s_qaGLo[i] = 1e9f;
            for (int i = 0; i < 4; i++) for (int k = 0; k < 3; k++) s_qaSkip[i][k] = 0;
            for (int i = 0; i < 5; i++) s_qaLowWhy[i] = 0;
            s_qaOutlier = 0;
            s_dLat[0] = s_dAl[0] = 9e9f; s_dLat[1] = s_dAl[1] = s_dUp = -9e9f;
            for (int i = 0; i < 4; i++) s_qaRec[i] = 0;
            s_qaMap = true;
            for (int i = 0; i < 9; i++) s_qaAnim[i] = 0;
            s_tk = TrackQa{}; s_shortcuts = 0; s_asides = 0; s_rounds = 0; s_turnArounds = 0;
            s_settles = 0; s_settleShifted = 0; s_settleFallback = 0; s_settleNone = 0; s_settleLost = 0;
            return "follow: qa reset";
        }
        if (args == "qa")
        {
            // Contact vs the idle's ground level in % of height: negative = sunk, positive = lifted.
            const GroundEntry &g = GroundFor(s_gSpecies, s_gForm);
            std::string o = Utils::Format("follow qa: species %u form %u lift %.1f yawstep %.1f deg minclear %.3f m pushes %lu recalls %lu learned",
                                          (unsigned)s_gSpecies, (unsigned)s_gForm, s_lift, s_qaYawStep, s_minClear, (unsigned long)s_pushes, (unsigned long)s_recalls);
            for (int i = 0; i < 8; i++) if (g.have[i]) o += Utils::Format(" a%d:%.1f", i, g.lo[i]);
            o += Utils::Format(" outlier-frames %lu%s", (unsigned long)s_qaOutlier, s_outlierOn ? "" : " (rule off)");
            static const char *names[4] = { "idle", "walk", "run", "other" };
            for (int i = 0; i < 4; i++)
                if (s_qaN[i]) o += Utils::Format(" | %s %.1f..%.1f%% (%lu)", names[i], s_qaLo[i], s_qaHi[i], (unsigned long)s_qaN[i]);
            o += Utils::Format(" || frames %lu rec out/going/away/coming %lu/%lu/%lu/%lu moving %lu player-moving %lu anims",
                               (unsigned long)s_qaCalls, (unsigned long)s_qaRec[0], (unsigned long)s_qaRec[1], (unsigned long)s_qaRec[2],
                               (unsigned long)s_qaRec[3], (unsigned long)s_qaMoving, (unsigned long)s_qaPlayerMoving);
            for (int i = 0; i < 9; i++) if (s_qaAnim[i]) o += Utils::Format(" %d:%lu", i == 8 ? -1 : i, (unsigned long)s_qaAnim[i]);
            o += Utils::Format(" follow %d shown %d placed %d anim-miss %lu", (int)s_follow, (int)s_shown, (int)s_placed, (unsigned long)s_qaAnimMiss);
            o += Utils::Format(" restless %lu side-blocks %lu wall-frames %lu wall-max %.2f view-hidden %lu view-moves %lu", (unsigned long)s_qaRestless, (unsigned long)s_sideBlocks, (unsigned long)s_qaWall, s_qaWallMax, (unsigned long)s_viewHidden, (unsigned long)s_viewMoves);
            o += " ground-min(idle/walk/run/other %)";
            for (int i = 0; i < 4; i++) o += s_qaGLo[i] < 1e8f ? Utils::Format(" %.1f", s_qaGLo[i]) : std::string(" -");
            o += Utils::Format(" base %.1f view-none %lu rest-spots %lu/none %lu drawn-hidden still/moving %lu/%lu", s_liftBase, (unsigned long)s_viewNone, (unsigned long)s_restUses, (unsigned long)s_restNone, (unsigned long)s_qaDrawnHidden[0], (unsigned long)s_qaDrawnHidden[1]);
            o += Utils::Format(" settles %lu (off camera line %lu, on her trail for want of a side %lu) none %lu lost %lu asides %lu",
                               (unsigned long)s_settles, (unsigned long)s_settleShifted, (unsigned long)s_settleFallback, (unsigned long)s_settleNone, (unsigned long)s_settleLost, (unsigned long)s_asides);
            {
                const TrackQa &t = s_tk;
                const double gm = t.nGap ? t.gapSum / t.nGap : 0, gsd = t.nGap ? std::sqrt(std::max(0.0, t.gapSq / t.nGap - gm * gm)) : 0;
                o += Utils::Format(" || track%s: off-trail moving %.2f avg %.2f max, still %.2f avg %.2f max (m); gap %.2f m sd %.2f; speed-err %.2f m/s;"
                                   " shortcuts %lu rounds %lu turnarounds %lu; start-lag %.2f avg %.2f max s (%lu); stop-lag %.2f avg %.2f max s (%lu); settled facing-off %.0f avg %.0f max deg, %.2f m from her (%lu frames)",
                                   s_onTrail ? " (on-trail)" : "", t.nMove ? t.offMoveSum / t.nMove : 0.0f, t.offMoveMax, t.nStill ? t.offStillSum / t.nStill : 0.0f, t.offStillMax,
                                   gm, gsd, t.nMove ? t.spdErrSum / t.nMove : 0.0f, (unsigned long)s_shortcuts, (unsigned long)s_rounds, (unsigned long)s_turnArounds,
                                   t.starts ? t.startLagSum / t.starts : 0.0f, t.startLagMax, (unsigned long)t.starts, t.stops ? t.stopLagSum / t.stops : 0.0f, t.stopLagMax, (unsigned long)t.stops,
                                   t.nFace ? t.faceSum / t.nFace : 0.0f, t.faceMax, t.nFace ? t.restDistSum / t.nFace : 0.0f, (unsigned long)t.nFace);
            }
            o += " skip(notout/noidle/nolow)";
            for (int i = 0; i < 4; i++) o += Utils::Format(" %s %lu/%lu/%lu", names[i], (unsigned long)s_qaSkip[i][0], (unsigned long)s_qaSkip[i][1], (unsigned long)s_qaSkip[i][2]);
            o += Utils::Format(" lowwhy %lu/%lu/%lu/%lu/%lu", (unsigned long)s_qaLowWhy[0], (unsigned long)s_qaLowWhy[1], (unsigned long)s_qaLowWhy[2], (unsigned long)s_qaLowWhy[3], (unsigned long)s_qaLowWhy[4]);
            return o;
        }
        if (std::sscanf(args.c_str(), "rest %d", &a) == 1) { s_restOn = a != 0; s_restHave = false; return Utils::Format("follow: rest spot %d", a); }
        if (std::sscanf(args.c_str(), "idleground %d", &a) == 1) { s_idleGround = a != 0; return Utils::Format("follow: idle on the ground %d", a); }
        float vf = 0;
        if (std::sscanf(args.c_str(), "view %d %f", &a, &vf) >= 1) { s_viewOn = a != 0; if (vf > 0) s_viewD = vf; return Utils::Format("follow: view %d %.2f m", (int)s_viewOn, s_viewD); }
        if (std::sscanf(args.c_str(), "margin %f", &f) == 1) { s_wallMargin = f; return Utils::Format("follow: wall margin %.2f m", f); }
        if (args == "probe") return s_probeOut.empty() ? "follow probe: none yet" : s_probeOut;
        if (std::sscanf(args.c_str(), "probe %f", &f) == 1) { s_probeOut.clear(); s_probeR = f; return Utils::Format("follow: probe r %.2f queued", f); }
        if (std::sscanf(args.c_str(), "leap %d", &a) == 1) { s_leapCap = a != 0; return Utils::Format("follow: leap cap %d", a ? 1 : 0); }
        if (std::sscanf(args.c_str(), "cap %d", &a) == 1) { s_capOn = a != 0; s_capF = 1e9f; s_capHead = -1e9f; return Utils::Format("follow: cap %d", a ? 1 : 0); }
        if (std::sscanf(args.c_str(), "ground %d", &a) == 1) { s_groundOn = a ? 1 : 0; return Utils::Format("follow: ground %d", a ? 1 : 0); }
        if (args == "joints")
        {
            const u32 pm = s_pmNow, node = pm && Readable(pm + 4, 4) ? Read32(pm + 4) : 0;
            const u32 j0 = node && Readable(node + 0x10, 4) ? Read32(node + 0x10) : 0;
            if (!j0 || !Readable(j0, 0x80)) return "follow joints: none";
            float y0; std::memcpy(&y0, (const void *)(node + 0x24), 4);
            const u32 vt = Read32(j0);
            std::string o = Utils::Format("follow joints (anim %ld, count field %lu, scale %.3f):", (long)s_curAnim, (unsigned long)Read32(node + 0xD0), s_curScale);
            u32 n = 0;
            for (u32 j = j0; n < 200 && Readable(j, 0x80) && Read32(j) == vt; j += 0x10C, n++)
            {
                float yy; std::memcpy(&yy, (const void *)(j + 0x64), 4);
                o += Utils::Format(" %lu:%.1f", (unsigned long)n, yy - y0);
            }
            return o;
        }
        if (args == "outlier 0" || args == "outlier 1")
        {
            s_outlierOn = args[8] == '1';
            for (GroundEntry &g : s_ground) g = GroundEntry();   // learn again under the new rule
            return Utils::Format("follow: lone lowest joints %s, learned depths cleared", s_outlierOn ? "set aside" : "counted");
        }
        if (args == "aabb reset") { for (int i = 0; i < 4; i++) { s_boxLo[i] = 9e9f; s_boxHi[i] = -9e9f; } return "follow: aabb reset"; }
        if (args == "aabb")
        {
            const u32 pm = s_pmNow, node = pm && Readable(pm + 4, 4) ? Read32(pm + 4) : 0;
            std::string o = Utils::Format("follow aabb: pm %08X node %08X anim %ld", (unsigned)pm, (unsigned)node, (long)s_curAnim);
            if (node && Readable(node, 0xA0))
            {
                float b[8], sc; std::memcpy(b, (const void *)(node + 0x7C), sizeof b); std::memcpy(&sc, (const void *)(node + 0x2C), 4);
                o += Utils::Format(" box %.1f %.1f %.1f %.1f | %.1f %.1f %.1f %.1f scale %.3f", b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7], sc);
                float pos[3]; std::memcpy(pos, (const void *)(node + 0x30), 12);
                o += Utils::Format(" node+30 %.1f %.1f %.1f py %.1f", pos[0], pos[1], pos[2], s_py * s_upm);
            }
            o += Utils::Format(" joints %lu lift %.1f (target %.1f, now lowest %.1f)", (unsigned long)s_jointN, s_lift, s_liftTarget, s_curLow);
            {
                const GroundEntry &g = GroundFor(s_gSpecies, s_gForm);
                o += Utils::Format("\n  learned (species %u):", (unsigned)g.species);
                for (int i = 0; i < 8; i++) if (g.have[i]) o += Utils::Format(" anim %d lowest %.1f;", i, g.lo[i]);
            }
            for (int i = 0; i < 4; i++) if (s_boxHi[i] > -9e8f) o += Utils::Format("\n  anim %d lowest joint vs root %.1f..%.1f", i, s_boxLo[i], s_boxHi[i]);
            o += Utils::Format("\n  lowest joint #%lu; run:", (unsigned long)s_lowJ);
            for (u32 i = 0; i < 32; i++) o += Utils::Format(" %.1f", s_relRing[(s_relN + i) % 32]);
            o += "\n  walk:";
            for (u32 i = 0; i < 32; i++) o += Utils::Format(" %.1f", s_walkRing[(s_walkN + i) % 32]);
            return o;
        }
        if (args == "ev")
        {
            std::string o = "follow ev:";
            const u32 n = s_evN < EvMax ? s_evN : EvMax;
            for (u32 i = s_evN - n; i < s_evN; i++) { o += "\n"; o += s_ev[i % EvMax]; }
            return o;
        }
        if (args == "ev reset") { s_evN = 0; return "follow: ev reset"; }
        if (args == "recall") { s_recallNow = true; return "follow: recall"; }
        if (std::sscanf(args.c_str(), "groundfix %d", &a) == 1) { s_groundFix = a != 0; return Utils::Format("follow: groundfix %d", a); }
        if (std::sscanf(args.c_str(), "camshift %d", &a) == 1) { s_camShift = a != 0; return Utils::Format("follow: camshift %d", a); }
        if (args == "cam")
            return Utils::Format("follow: cam %s up %.0f deg, shifts %lu, adj %.2f %.2f, margin %.2f", s_camKnown ? "known" : "unknown",
                                 s_camOff * 57.2958f, (unsigned long)s_camShifts, s_camAdjX, s_camAdjZ, s_camMargin);
        if (std::sscanf(args.c_str(), "map %d", &a) == 1) { s_mapCheck = a != 0; return Utils::Format("follow: map check %d", a); }
        if (std::sscanf(args.c_str(), "free %d", &a) == 1) { s_freeMode = a; s_freeWrong = 0; return Utils::Format("follow: free %d", a); }
        {
            float px = 0, pz = 0, pr = 0;
            if (std::sscanf(args.c_str(), "post %f %f %f", &px, &pz, &pr) == 3) { s_postR = 0; s_postX = px; s_postZ = pz; s_postR = pr; return Utils::Format("follow: post at %.0f %.0f, %.0f wide", px, pz, 2 * pr); }
        }
        if (std::sscanf(args.c_str(), "held %d", &a) == 1) { s_fixHeld = a != 0; return Utils::Format("follow: held %d, %lu so far, close by %lu", a, (unsigned long)s_heldBacks, (unsigned long)s_nearBacks); }
        {
            unsigned n = 0, m = 0;
            const int got = std::sscanf(args.c_str(), "asks %u %u", &n, &m);
            if (got >= 1) { s_askLimit = n; if (got == 2) s_askLast = m; }
            if (got >= 1 || args == "asks") { const u32 most = s_askMax, cut = s_askCut; const float far = s_offMost; s_askMax = s_askCut = 0; s_offMost = 0; return Utils::Format("follow: asks %lu + %lu a frame; most %lu, cut %lu, off its place %.1f m", (unsigned long)s_askLimit, (unsigned long)s_askLast, (unsigned long)most, (unsigned long)cut, far); }
        }
        if (args == "free")
        {
            const std::string r = Utils::Format("follow: free %d, %lu asked wide, %lu spots skipped, %lu wrong", (int)s_freeMode, (unsigned long)s_freeAsks, (unsigned long)s_freeHits, (unsigned long)s_freeWrong);
            s_freeAsks = 0; s_freeHits = 0; s_freeWrong = 0;
            return r;
        }
        if (args == "clipstat")
        {
            const std::string r = Utils::Format("follow: clip min clearance %.3f m, pushes %lu, backoffs %lu, footprint %s side %.2f front %.2f back %.2f, rmon %.2f | map queries %lu blocks %lu memo hits %lu, recalls %lu, state %d",
                                                s_minClear, (unsigned long)s_pushes, (unsigned long)s_backoffs, s_fp.valid ? "box" : "circle", s_fp.side, s_fp.front, s_fp.back, s_rMon,
                                                (unsigned long)s_mapQueries, (unsigned long)s_mapBlocks, (unsigned long)s_memoHits, (unsigned long)s_recalls, (int)s_rec);
            s_mapQueries = 0; s_mapBlocks = 0; s_memoHits = 0;
            s_minClear = 9.0f; s_pushes = 0; s_backoffs = 0;
            return r;
        }
        if (std::sscanf(args.c_str(), "clear %f", &f) == 1) { s_clear = f; return Utils::Format("follow: clear %.2f m", f); }
        if (args == "life lead") { s_lifeSpecies = -1; return "follow: life follows the lead"; }
        if (std::sscanf(args.c_str(), "life %d", &a) == 1) { s_lifeSpecies = a; return Utils::Format("follow: life species %d", a); }
        if (std::sscanf(args.c_str(), "look %d %d %d", &a, &b, &c) == 3)
        {
            // follow look FORM SHINY SEX: for forced test species
            s_want.form = (u8)a; s_want.shiny = b != 0; s_want.sex = (u8)c;
            return Utils::Format("follow: look form %d shiny %d sex %d", a, b, c);
        }
        // follow actors: the player's six collision actors' radii (world units), for finding
        // out whether riding (Tauros, Lapras, Mudsdale...) shows there. Read only.
        if (args == "actors")
        {
            const WhereState wa = ReadWhere();
            std::string o = Utils::Format("follow: actors of %08lX (zone %u, valid %d):", (unsigned long)wa.player, (unsigned)wa.zone, (int)wa.valid);
            for (u32 i = 0; i < 6 && wa.player && Readable(wa.player + 0x340, 0x18); i++)
            {
                const u32 act = Read32(wa.player + 0x340 + i * 4);
                const u32 sh = act && Readable(act + 0x28, 4) ? Read32(act + 0x28) : 0;
                float r = 0;
                if (sh && Readable(sh + 0x10, 4)) std::memcpy(&r, (const void *)(sh + 0x10), 4);
                o += Utils::Format(" %lu:%08lX r %.1f", (unsigned long)i, (unsigned long)act, (double)r);
            }
            return o;
        }
        if (args == "calm")
            return Utils::Format("follow: calm: out %d for %.1f s, last came out %.1f s ago, nothing in its way for %.1f s, she stands for %.1f s, fresh %d, again %d, room %d, ride %d, stayed out %lu frames in a tight place, recalls %lu",
                                 (int)s_calm.out, (double)s_calm.outFor, (double)s_calm.sinceShown, (double)s_calm.clear, (double)s_calm.still, (int)s_calm.fresh, (int)s_calm.again,
                                 (int)!s_noRoom, (int)s_ride.on, (unsigned long)s_calmStays, (unsigned long)s_recalls);
        if (args == "lifestat")
            return Utils::Format("follow: life species %ld (loaded %u form %u shiny %d sex %u) loads %lu unloads %lu last event vt %08lX shown %d quiet %lu script-busy %lu script-holds %lu (%lu frames, hold %s) late finishes %lu (failed %lu) owned %d refused %lu", (long)s_lifeSpecies,
                                 (unsigned)s_loaded.species, (unsigned)s_loaded.form, s_loaded.shiny ? 1 : 0, (unsigned)s_loaded.sex, (unsigned long)s_lifeLoads, (unsigned long)s_lifeUnloads, (unsigned long)s_lastEventVt, s_shown ? 1 : 0, (unsigned long)s_quiet, (unsigned long)s_scriptBusy, (unsigned long)s_holds, (unsigned long)s_holdFrames, s_holdOn ? "on" : "off",
                                 (unsigned long)s_lateFinishes, (unsigned long)s_lateFails, s_owned ? 1 : 0, (unsigned long)s_loadRefused);
        if (args == "pool")
            return Utils::Format("follow: events held %lu frames; ", (unsigned long)s_eventHolds) + Utils::Format("heap 11 has had %lu KB at most; least without ours %lu KB (zone %u), with ours %lu KB (zone %u)", (unsigned long)(s_poolTop / 1024),
                                 (unsigned long)(s_poolLow[0] == ~0u ? 0 : s_poolLow[0] / 1024), (unsigned)s_poolZone[0],
                                 (unsigned long)(s_poolLow[1] == ~0u ? 0 : s_poolLow[1] / 1024), (unsigned)s_poolZone[1]);
        if (args == "stop") { s_follow = false; return "follow: stopped"; }
        // follow fix [safety|ball|fainted 0|1]: the switches, live (not saved).
        if (std::sscanf(args.c_str(), "fix %31s %d", word, &a) == 2)
        {
            const std::string n = word;
            if (n == "lines") s_fixLines = a != 0; else if (n == "bright") { s_fixBright = a != 0; if (s_owned) Brighten(Trial(), s_fixBright); } else if (n == "safety") s_fixSafety = a != 0; else if (n == "water") s_fixWater = a != 0; else if (n == "ride") s_fixRide = a != 0; else if (n == "push") s_fixPush = a != 0; else if (n == "slope") s_fixSlope = a != 0; else if (n == "ball") s_fixBall = a != 0; else if (n == "fainted") s_fixFainted = a != 0;
            else return "follow: fix lines|bright|safety|ball|fainted|water|ride|push|slope 0|1";
        }
        if (args.compare(0, 3, "fix") == 0)
            return Utils::Format("follow: lines %d: %lu parts drawn, %lu left out; bright %d, set %d\n", (int)s_fixLines, (unsigned long)s_linesKept, (unsigned long)s_linesOut, (int)s_fixBright, (int)(s_brightLoader != 0))
                 + Utils::Format("follow: net water %d ride %d push %d; given up %d, called off %lu, stuck loads %lu, stuck unloads %lu, pushed and stood %lu, put away for it %lu\n",
                                 (int)s_fixWater, (int)s_fixRide, (int)s_fixPush, (int)s_gaveUp, (unsigned long)s_callOffs, (unsigned long)s_stuckLoads,
                                 (unsigned long)s_stuckTears, (unsigned long)s_pushStills, (unsigned long)s_pushAways)
                 + Utils::Format("follow: fix safety %d ball %d fainted %d; stale fixes %lu, plaza skips %lu, swap recalls %lu",
                                 (int)s_fixSafety, (int)s_fixBall, (int)s_fixFainted, (unsigned long)s_staleFixes,
                                 (unsigned long)s_plazaSkips, (unsigned long)s_swapRecalls)
                 + Utils::Format("\nfollow: slope fix %d: ground %+.3f %+.3f, its spot %+.1f cm off her trail's height, body up %.1f cm; discs %+.1f %+.1f %+.1f cm, tilt %+.1f %+.1f %+.1f deg",
                                 (int)s_fixSlope, s_under.gx, s_under.gz, s_rise * 100.0f, s_slopeLift * 100.0f, s_shDy[0] * 100.0f, s_shDy[1] * 100.0f, s_shDy[2] * 100.0f,
                                 std::atan(s_shAlong[0]) * 57.3f, std::atan(s_shAlong[1]) * 57.3f, std::atan(s_shAlong[2]) * 57.3f);
        if (std::sscanf(args.c_str(), "tune %31s %f", word, &f) == 2)
        {
            // follow tune NAME VALUE
            const std::string n = word;
            if (n == "upm") s_upm = f; else if (n == "gap0") s_gap0 = f; else if (n == "tgap") s_tgap = f;
            else if (n == "cammargin") s_camMargin = f; else if (n == "camback") s_camBack = f;
            else if (n == "rmon") s_rMon = f; else if (n == "k") s_k = f; else if (n == "adec") s_adec = f;
            else if (n == "aacc") s_aacc = f; else if (n == "run") s_runSpeed = f; else if (n == "yawcap") s_yawCap = f;
            else if (n == "frwalk") s_frWalk = f; else if (n == "frrun") s_frRun = f; else if (n == "legk") s_legK = f;
            else if (n == "damp") s_damp = f; else if (n == "bits") s_animBits = (u32)f; else if (n == "rate") s_rateOn = f != 0;
            else if (n == "stopgap") s_stopGap = f; else if (n == "passmb") s_passMb = f; else if (n == "trailhold") s_trailBlockHold = f; else if (n == "rtime") s_recallTime = f; else if (n == "ctime") s_comeTime = f; else if (n == "hold") s_holdOff = f;
            else if (n == "rbody") s_rBody = f; else if (n == "stride") s_stride = f; else if (n == "lead") s_lead = f;
            else if (n == "bigr") s_bigR = f; else if (n == "sidek") s_sideK = f;
            else if (n == "hangk") s_hangK = f;
            else if (n == "settle") { s_settleOn = f != 0; s_settled = false; s_setStep = -1; }
            else if (n == "settleafter") s_settleAfter = f; else if (n == "restdepth") s_restDepth = f; else if (n == "restmargin") s_restMargin = f;
            else if (n == "intentmin") s_intentMin = f;
            else if (n == "probeevery") s_probeEvery = f;
            else if (n == "bigh") s_bigH = f; else if (n == "bigw") s_bigW = f; else if (n == "maxdim") s_sizeMaxDim = f;
            else if (n == "knee") s_sizeKnee = f; else if (n == "room") s_sizeRoom = f; else if (n == "ease") s_sizeEase = f;
            else return "follow: tune upm|gap0|tgap|rmon|k|adec|aacc|run|yawcap|frwalk|frrun|legk|damp|bits|rate|rtime|ctime|hold|rbody|stride|lead|knee|room|ease|settle|settleafter|restdepth|restmargin|intentmin VALUE";
            return Utils::Format("follow: %s = %.3f", word, f);
        }
        if (std::sscanf(args.c_str(), "anims %d %d %d", &a, &b, &c) == 3) { s_animIdle = a; s_animWalk = b; s_animRun = c; s_curAnim = -1; return "follow: anims set"; }
        if (std::sscanf(args.c_str(), "shj %d %d", &a, &b) == 2)
        {
            const u32 mgr = s_shadowMgr, eff = mgr ? ShadowModelOf(mgr, (u32)a) : 0, n = eff ? ShadowJointCount(eff) : 0;
            if (!eff || (u32)b >= n) return Utils::Format("follow: shadow mgr %08lX kind %d model %08lX joints %lu (hooked %d, frames %lu)", mgr, a, eff, n, (int)s_shadowHooked, s_shadowFrames);
            const u32 j = ShadowJoint(eff, (u32)b);
            float f[10]; std::memcpy(f, (const void *)(j + 0x20), sizeof f);
            return Utils::Format("follow: kind %d joint %d/%lu at %08lX: pos %.1f %.1f %.1f size %.3f %.3f %.3f q %.3f %.3f %.3f %.3f flags %08lX | player kind %lu size %.3f, ours joint %lu",
                                 a, b, n, j, f[0], f[1], f[2], f[3], f[4], f[5], f[6], f[7], f[8], f[9], Read32(j + 0x78), s_playerKind, s_playerShadowSize, s_shadowJoint);
        }
        if (std::sscanf(args.c_str(), "shadowk %d %f", &a, &f) == 2) { s_shadowKind = a; s_shadowK = f; return "follow: shadow kind/size set"; }
        {
            float t[4];
            if (std::sscanf(args.c_str(), "tint %f %f %f %f", &t[0], &t[1], &t[2], &t[3]) == 4)
            { for (int i = 0; i < 4; i++) s_tintNone[i] = t[i]; s_tintReq = true; return "follow: tint set"; }
            if (std::sscanf(args.c_str(), "tintfx %d", &a) == 1) { s_tintFx = a != 0; return "follow: tint effect set (next recall)"; }
        }
        if (args == "shadow on" || args == "shadow off") { s_shadowOn = args == "shadow on"; return "follow: shadow " + args.substr(7); }
        if (args == "prof" || args == "prof reset")
        {
            static const char *names[9] = { "frame", "shadow", "clearance", "actors", "pushout", "mapblocked", "lineblocked", "sideblocked", "trailynear" };
            const u32 frames = s_prof[0].n ? s_prof[0].n : 1;
            std::string o = Utils::Format("follow prof: %lu frames;", (unsigned long)s_prof[0].n);
            for (u32 k = 0; k < 9; k++)
                o += Utils::Format(" %s %.3f ms/frame (%lu calls)", names[k], (double)s_prof[k].t / frames / (SYSCLOCK_ARM11 / 1000.0), (unsigned long)s_prof[k].n);
            if (args == "prof reset") { for (u32 k = 0; k < 9; k++) s_prof[k] = ProfAcc{ 0, 0 }; o += " (reset)"; }
            return o;
        }
        if (args == "fstat")
            return Utils::Format("follow: s_f %.2f head %.2f d %.2f vf %.2f vPlayer %.2f m/s (%.0f u/s) drawn %.2f yaw %.2f anim %ld (changes %lu) trail %lu respawns %lu passes %lu path-falls %lu back %lu/%lu/%lu/%lu/%lu ahead-mb %.3f",
                                 s_f, s_headS, s_dist, s_vf, s_vPlayer, s_vPlayer * s_upm, s_drawnSpeed, s_yaw, (long)s_curAnim, (unsigned long)s_animMade,
                                 (unsigned long)s_trailCount, (unsigned long)s_respawns, (unsigned long)s_passes, (unsigned long)s_trailFalls,
                                 (unsigned long)s_fBack[0], (unsigned long)s_fBack[1], (unsigned long)s_fBack[2], (unsigned long)s_fBack[3], (unsigned long)s_fBack[4], (double)s_aheadMb)
                   + Utils::Format("\nfollow: anim speed %.2f rate %.2f (model %.2f) walk %.2f run %.2f height %.2f", s_animSpeed, s_rate, s_stepRead, s_vWalk, s_vRun, s_fp.height)
                   + Utils::Format("\nfollow: calib %.0f units in %.2f s moving = %.0f u/s", s_moveDist, s_moveTime, s_moveTime > 0 ? s_moveDist / s_moveTime : 0.0f);
        if (args == "calib0") { s_moveDist = 0; s_moveTime = 0; return "follow: calib reset"; }
        if (std::sscanf(args.c_str(), "motions %d", &a) == 1)
        {
            // The PokeModel's own motion table: +0x12AC count, +0x12B0 resources (0 = missing), +0x12B8 current.
            const u32 m = trial ? SlotModelOf(trial, (u32)a) : 0, pm = m ? Read32(m + 0x20) : 0;
            if (!pm || !Readable(pm + 0x12AC, 0x10)) return "follow: no model";
            const u32 n = Read32(pm + 0x12AC), tab = Read32(pm + 0x12B0);
            std::string out = Utils::Format("follow: motions %lu (current %d):", (unsigned long)n, (int)(s8)*(const u8 *)(pm + 0x12B8));
            for (u32 i = 0; i < n && i < 128 && tab && Readable(tab + i * 4); i++)
                if (Read32(tab + i * 4)) out += Utils::Format(" %lu", (unsigned long)i);
            return out;
        }
        if (args == "untrack") { s_track = false; return "follow: untracked"; }
        if (std::sscanf(args.c_str(), "pos %d", &a) == 1)
        {
            const u32 m = trial ? SlotModelOf(trial, (u32)a) : 0, pm = m ? Read32(m + 0x20) : 0, node = pm ? Read32(pm + 4) : 0;
            if (!node || !Readable(node, 0x80)) return "follow: no node";
            float p[3]; std::memcpy(p, (const void *)(node + 0x20), 12);
            return Utils::Format("follow: slot %d pokemodel %08lX node %08lX pos %.1f %.1f %.1f flags %08lX", a, (unsigned long)pm, (unsigned long)node, p[0], p[1], p[2], (unsigned long)Read32(node + 0x78));
        }
        if (args == "unload") { s_op = Op::UnLoad; return "follow: unload queued"; }
        if (args == "heaps") { s_heapCount = 0; s_op = Op::Heaps; return "follow: heaps queued"; }
        if (args == "heaplist")
        {
            std::string out = Utils::Format("follow trial heap %08lX free %lu KB\n", (unsigned long)s_trialHeap, (unsigned long)(s_trialFree / 1024));
            out += Utils::Format("follow heaps: %lu (table %08lX count %lu)", (unsigned long)s_heapCount, (unsigned long)Read32(HeapTable), (unsigned long)Read32(HeapTable + 4));
            for (u32 i = 0; i < s_heapCount; i++)
                out += Utils::Format("\n id %ld heap %08lX vt %06lX free %lu KB largest %lu KB", (long)s_heaps[i].id, (unsigned long)s_heaps[i].heap,
                                     (unsigned long)Read32(s_heaps[i].heap), (unsigned long)(s_heaps[i].free / 1024), (unsigned long)(s_heaps[i].largest / 1024));
            return out;
        }
        if (std::sscanf(args.c_str(), "dump %d %x", &a, &b) >= 1)
        {
            // follow dump SLOT [OFFSET]: the slot's model object (and the object at +OFFSET in it)
            const u32 m = trial ? SlotModelOf(trial, (u32)a) : 0;
            std::string out = Utils::Format("follow dump slot %d: model %08lX", a, (unsigned long)m);
            u32 base = m;
            if (b != 0 && m != 0) { base = Read32(m + (u32)b); out += Utils::Format(" [+%X] %08lX", b, (unsigned long)base); }
            if (base != 0 && Readable(base, 0x200))
                for (u32 k = 0; k < 0x200; k += 4)
                {
                    if (k % 32 == 0) out += Utils::Format("\n%03lX:", (unsigned long)k);
                    const u32 v = Read32(base + k);
                    float fv; std::memcpy(&fv, &v, 4);
                    if (fv > 100.0f && fv < 60000.0f) out += Utils::Format(" %08lX(%.0f)", (unsigned long)v, fv);
                    else if (fv < -100.0f && fv > -60000.0f) out += Utils::Format(" %08lX(%.0f)", (unsigned long)v, fv);
                    else out += Utils::Format(" %08lX", (unsigned long)v);
                }
            return out;
        }
        const WhereState w = ReadWhere();
        std::string out = Utils::Format("follow: event heap %08lX (id %ld, free %lu KB, seen %lu frames)\n", (unsigned long)s_eventHeap, (long)s_eventHeapId,
                                        (unsigned long)(s_eventHeapFree / 1024), (unsigned long)s_eventHeapFrames);
        if (s_opLog[0]) out += std::string("follow: ") + s_opLog + "\n";
        out += "follow: states stepped:";
        for (u32 i = s_histPos > 16 ? s_histPos - 16 : 0; i < s_histPos; i++) out += Utils::Format(" %u", (unsigned)s_hist[i % 16]);
        out += Utils::Format(" (steps left %lu, lent %d)\n", (unsigned long)s_steps, s_lent ? 1 : 0);
        out += Utils::Format("follow: trial %08lX state %u (last %u) ticks %lu, game frames %lu, player %.0f %.0f %.0f yaw %d",
                                        (unsigned long)trial, trial ? (unsigned)*(const u8 *)(trial + TrialState) : 0, (unsigned)s_lastState,
                                        (unsigned long)s_ticks, (unsigned long)s_gameFrames, w.x, w.y, w.z, w.yaw);
        if (trial && Readable(trial, 0x50))
        {
            out += "\n raw:";
            for (u32 k = 0; k < 0x50; k += 4) out += Utils::Format(" %08lX", (unsigned long)Read32(trial + k));
        }
        return out;
    }
}
