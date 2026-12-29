#pragma once

// Stars Deluxe, following Pokémon: the follower's lifecycle decisions that don't
// need the game, so they can be host tested (tests/follower_rules_test.cpp). Follower.cpp feeds
// them what it read from the game; nothing here touches memory.
//
// Switches (Settings.hpp, [display]; also "follow fix NAME 0|1" while testing):
//   follower_safety  on (default): undo flags left over when our model is gone from under us
//                    (soft reset, the game emptying the loader), and stop asking for a model
//                    (and decoding the party) every frame in Festival Plaza.
//   follower_ball    off (default): it goes back into its ball before the lead changes, and comes
//                    out of its ball whenever it appears (after a door, battle or talk).
//   "slope" (no setting, on): height, shadow and a small lift from the slope of the ground.
//   follower_fainted walk (default) or skip: a fainted lead stays in its ball; the first Pokémon
//                    that can still battle follows instead.

#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace OneScreen
{
    namespace FollowerRules
    {
        // The model slot as read from the trial loader (+0x14 state, +0x15 ready) and what
        // Follower.cpp believes about it.
        struct Slot
        {
            uint8_t state = 0;      // 0 idle, 1-6 loading, 7+ tearing down
            bool ready = false;     // a model is loaded
            bool owned = false;     // we loaded it (s_owned)
            bool shown = false;     // we showed it (s_shown)
            bool ticking = false;   // our load / unload is being stepped (s_tick)
        };

        // Our flags say a model of ours is out, but the loader is empty and nobody of ours is
        // stepping it: the model went with the loader (a soft reset to the title, or the game
        // cleared the slot). Left alone, the next load never shows (s_shown blocks the display:
        // an invisible follower with a shadow) and a stale `owned` makes the follower finish and
        // tear down the next scene's own Pokémon (the 14 Dec freeze).
        inline bool StaleFlags(const Slot &s)
        {
            if (s.ticking) return false;
            // A load is running that we aren't stepping: a scene's own, begun in the slot ours was in.
            if (s.state >= 1 && s.state <= 6) return s.owned || s.shown;
            if (s.state != 0 || s.ready) return false;
            return s.owned || s.shown;
        }

        // The field is quiet and the loader holds something a scene loaded, not us. May it be emptied for the follower?
        // models: how many of its two slots hold a Pokémon. One that still stands there belongs to the scene (they may be
        // meant to walk up to it, and its script moves it later): it stays, and the follower waits for the next door or
        // battle, which empties the loader. A teardown the scene began is stepped to its end: nobody else does.
        // actor: something else wants the slot for its own Pokémon.
        constexpr uint32_t QuietFrames = 20;
        inline bool MayClearLeftover(uint8_t state, int models, uint32_t quiet, bool actor)
        {
            if (quiet <= QuietFrames) return false;
            return state >= 7 || (state == 0 && (models == 0 || actor));
        }

        // Festival Plaza: StartLoad refuses there. Instead of asking again (a CRO walk, and a
        // party decode every 15 frames) every frame, ask again only every PlazaRetry frames once
        // refused, or at once in another zone (it left the Plaza). Zones are never remembered for
        // good: a false "Plaza" read just after leaving it must not cost that place its follower.
        constexpr uint32_t PlazaRetry = 120;   // about 2-4 s at 30-60 game frames a second
        struct PlazaMemo
        {
            uint16_t zone = 0;           // zone of the last refusal (0: unknown)
            uint32_t refusedAt = 0;      // game frame of the last refusal (0: none)
        };
        inline void PlazaRemember(PlazaMemo &m, uint16_t zone, uint32_t frame)
        {
            m.zone = zone;
            m.refusedAt = frame == 0 ? 1 : frame;
        }
        // Whether Life may try a load this frame.
        inline bool PlazaMayTry(const PlazaMemo &m, uint16_t zone, uint32_t frame)
        {
            if (m.refusedAt == 0) return true;
            if (zone != 0 && m.zone != 0 && zone != m.zone) return true;
            return frame - m.refusedAt >= PlazaRetry;
        }

        // Whether they ride: the player's move table (WhereState::player + 0x168) is an object of its own kind
        // on foot and one per ride (Tauros, Mudsdale, Machamp, Lapras: read on the Thor, 23 Dec). Lapras's
        // first move needs more than 320 KB of the pool the model is in; when the follower left it 20 KB, Lapras
        // stood still for as long as it was out. Nobody has measured what the land rides ask for. So none on any ride.
        constexpr uint32_t MoveTable = 0x168, VtOnFoot = 0x0064C3D8;

        // Only when the table can't be read: the ground under them, at +0x314. It isn't the ride: 0 in tall grass,
        // 1 on a road, 5 at Paniola Ranch on foot as on a ride, 0x15 on the water. Taking 5 for a ride sent the
        // follower away all over the ranch.
        constexpr uint32_t GroundMask = 0x314, GroundWater = 0x10, GroundRide = 0x04;
        inline bool OnWater(uint32_t mask) { return mask < 0x100 && (mask & GroundWater) != 0; }
        inline bool OnRide(uint32_t mask) { return mask < 0x100 && (mask & GroundRide) != 0; }

        // table: the first word of the move table, 0 when unread. water / land: which half of the rule is on.
        inline bool Rides(uint32_t table, uint32_t mask, bool water, bool land)
        {
            if (table == VtOnFoot) return false;
            if (OnWater(mask)) return water;
            return land && (table != 0 || OnRide(mask));
        }

        // The same, steadied: asked every frame, during events too (getting on is one, so the answer is ready when it ends).
        // One odd read must not send the follower away: a ride counts from the third frame on, a table that can't be read
        // leaves things as they were, and only when it stays unreadable the ground is asked.
        constexpr uint32_t RideSteady = 3, RideUnread = 30;
        struct Ride { bool on = false; uint32_t run = 0, unread = 0; };
        inline bool RideNow(Ride &r, uint32_t table, uint32_t mask, bool water, bool land)
        {
            r.unread = table == 0 ? r.unread + 1 : 0;
            if (table == 0 && r.unread <= RideUnread) return r.on;
            const bool now = Rides(table, mask, water, land);
            if (now == r.on) { r.run = 0; return r.on; }
            if (now && ++r.run < RideSteady) return false;
            r.on = now; r.run = 0;
            return r.on;
        }

        // --- Slopes. Lengths in metres; a slope is the rise per metre. ---
        // The game drops every moving model onto the map once it has moved (0x3AB108) and keeps there, in the move model:
        // +0x310 there is ground, +0x320 its height, +0x328 the way it faces (up on flat ground). Its feet go 4 units above
        // that, its shadow 3 units (0x3B7760), turned with the ground from about 8 degrees on (below that a disc as small as
        // the player's hardly touches the ground). The follower knew only the player's height at the nearest point of their trail, and a
        // shadow three times as long, lying flat. Now each point of their trail keeps the slope they felt there: no lookup of
        // our own, and flat ground gives exactly the old numbers.
        constexpr uint32_t GroundHit = 0x310, GroundNormal = 0x328;
        constexpr float SlopeMax = 1.0f;      // 45 degrees: anything steeper is a step or a ledge, not a slope
        constexpr float SlopeReach = 1.2f;    // so far off their trail its slope is believed
        constexpr float SlopeRise = 0.45f;    // and never more than this up or down
        constexpr float SlopeLiftMax = 0.06f; // of the follower's height
        constexpr float DiscLift = 0.10f;     // a shadow over a hollow: this far above its middle at most

        // The ground's normal as a slope toward +x and +z; 0, 0 when it is no ground (or can't be read).
        inline void SlopeOf(const float n[3], float &gx, float &gz)
        {
            gx = gz = 0;
            const float l2 = n[0] * n[0] + n[1] * n[1] + n[2] * n[2];
            if (!(l2 > 0.9f && l2 < 1.1f) || !(n[1] > 0.7f)) return;
            gx = -n[0] / n[1]; gz = -n[2] / n[1];
        }
        // How much higher the ground is (dx, dz) from a place with this slope, which goes on for reach metres.
        inline float RiseAt(float gx, float gz, float dx, float dz, float reach = SlopeReach)
        {
            const float d2 = dx * dx + dz * dz;
            const float k = d2 > reach * reach ? reach / std::sqrt(d2) : 1.0f;
            const float r = (gx * dx + gz * dz) * k;
            return r > SlopeRise ? SlopeRise : r < -SlopeRise ? -SlopeRise : r == r ? r : 0.0f;
        }

        // A point of the player's trail: where they stood, how far along the trail (s), the slope there.
        struct TrailPoint { float x, y, z, s; float gx = 0, gz = 0; };
        // The ground at a spot, from the nearest place on the player's trail: y there, rise from there to the spot.
        struct Ground { bool ok = false; float y = 0, rise = 0, s = 0, gx = 0, gz = 0; float Height() const { return y + rise; } };
        // trail: a ring of size points, head = the next one written, count in use. Looks between s0 and s1 along it.
        inline Ground GroundNear(const TrailPoint *trail, uint32_t size, uint32_t head, uint32_t count, float x, float z, float s0, float s1)
        {
            Ground g;
            if (count == 0 || size == 0) return g;
            auto at = [&](uint32_t i) -> const TrailPoint & { return trail[(head + size - 1 - i) % size]; };   // 0: the newest
            const TrailPoint &newest = at(0), &oldest = at(count - 1);
            if (s0 > newest.s) s0 = newest.s;
            if (s1 < oldest.s) s1 = oldest.s;
            float best = 9e18f, ox = 0, oz = 0;
            auto look = [&](const TrailPoint &a, const TrailPoint &b)
            {
                const float dx = b.x - a.x, dz = b.z - a.z, l2 = dx * dx + dz * dz;
                float t = l2 > 1e-8f ? ((x - a.x) * dx + (z - a.z) * dz) / l2 : 0.0f;
                t = t < 0 ? 0 : t > 1 ? 1 : t;
                const float ex = x - (a.x + dx * t), ez = z - (a.z + dz * t), d2 = ex * ex + ez * ez;
                if (!(d2 < best)) return;
                best = d2; ox = ex; oz = ez; g.ok = true;
                g.y = a.y + (b.y - a.y) * t; g.s = a.s + (b.s - a.s) * t;
                g.gx = a.gx + (b.gx - a.gx) * t; g.gz = a.gz + (b.gz - a.gz) * t;
            };
            if (count == 1) look(newest, newest);
            for (uint32_t i = 0; i + 1 < count; i++)
            {
                const TrailPoint &b = at(i), &a = at(i + 1);
                if (a.s > s1) continue;
                if (b.s < s0) break;
                look(a, b);
            }
            if (g.ok) g.rise = RiseAt(g.gx, g.gz, ox, oz);
            return g;
        }

        // A height difference over a distance that no slope makes (a step, a ledge, not a number): the other one instead.
        inline float SlopeOr(float dy, float dist, float other) { return dy <= dist * SlopeMax && dy >= -dist * SlopeMax ? dy : other; }

        // Its body stays upright, so on a slope its uphill side would go in: up by as much as the ground rises under it, but
        // no more than a little of its height (its downhill side is off the ground by the same). front, back: the ground
        // reach ahead and behind, over the ground under its middle; across: the slope to its side, over halfWidth.
        inline float SlopeLift(float front, float back, float reach, float across, float halfWidth, float height)
        {
            front = SlopeOr(front, reach, 0); back = SlopeOr(back, reach, 0);
            float up = front > back ? front : back;
            if (up < 0) up = 0;
            up += (across < 0 ? -across : across) * halfWidth;
            const float most = SlopeLiftMax * height;
            return up > most ? most : up > 0 ? up : 0;
        }

        // Its motions are lifted to where its idle stands, but that is only known once it has stood still for a moment. Someone
        // who runs on right after Continue, with it circling at every short stop, had it half in the ground for as long
        // (Rowlet's run drops the whole body). Till then: up to the ground (its root), never down. All in model units: low is
        // the lowest joint over the root now, motionLow over the whole motion (0 when not known yet).
        inline void LiftBeforeIdle(float low, float motionLow, float height, float &target, float &floorLift)
        {
            target = motionLow < 0 ? -motionLow : 0;
            floorLift = -low - 0.02f * height;
        }

        // A shadow disc of radius r along the body: laid on the ground at its two ends, never under its middle, so neither
        // a slope nor the foot of one cuts it. Heights over the ground under the body; along, across: the slope at its middle.
        struct Disc { float y = 0, along = 0, across = 0; };
        inline Disc DiscOn(float mid, float front, float back, float r, float along, float across)
        {
            Disc d;
            const float f = SlopeOr(front - mid, r, along * r), b = SlopeOr(back - mid, r, -along * r);
            float up = (f + b) * 0.5f;
            up = up < 0 ? 0 : up > DiscLift ? DiscLift : up;
            d.y = mid + up; d.along = (f - b) / (2.0f * r); d.across = across;
            return d;
        }

        // The rotation (x, y, z, w) of something turned by yaw and then laid on a slope, as the game does it for its shadows.
        inline void TiltedYaw(float yaw, float gx, float gz, float q[4])
        {
            const float sy = std::sin(yaw * 0.5f), cy = std::cos(yaw * 0.5f);
            q[0] = 0; q[1] = sy; q[2] = 0; q[3] = cy;
            if (gx == 0 && gz == 0) return;
            const float c = 1.0f / std::sqrt(1.0f + gx * gx + gz * gz), w = std::sqrt(0.5f * (1.0f + c)), k = c / (2.0f * w);
            const float tx = -gz * k, tz = gx * k;
            q[0] = tx * cy - tz * sy; q[1] = w * sy; q[2] = tz * cy + tx * sy; q[3] = w * cy;
        }

        // Toward a value by a share of the way; the last tenth of a millimetre at once, so flat ground ends at exactly 0.
        inline void EaseTo(float &v, float to, float share)
        {
            v += (to - v) * share;
            if (!(v - to > 1e-4f || to - v > 1e-4f)) v = to;
        }

        // --- Calm: how long it stays out and how long it stays away, in seconds. ---
        // The owner's rule (23 Dec): better away a little longer than blinking. After a door, a battle or a talk it comes
        // as soon as there is room, as ever. In every other case (a tight place, a ride, a script too short to notice)
        // one put-away is one put-away: it stays until nothing has been in its way for a while, and longer while they
        // run than when they stand.
        constexpr float CalmMinOut = 1.5f;       // once out it isn't put away for a tight place before this
        constexpr float CalmGap = 2.5f;          // from one coming out to the next, at least
        constexpr float CalmStanding = 1.0f;     // nothing in its way for this long and they stand: it comes
        constexpr float CalmMoving = 2.0f;       // the same while they walk or run
        constexpr float CalmAgain = 4.0f;        // ...when it was out for less than CalmShort the last time
        constexpr float CalmShort = 5.0f;
        constexpr float CalmStill = 0.5f, CalmStillR = 0.10f;   // they stand: within 10 cm for half a second
        constexpr float CalmEvent = 0.75f;       // an event this long was a door, a battle or a talk; a shorter one they didn't notice
        constexpr float CalmLost = 1.0f;         // a frame this long: the field was gone in between
        struct CalmIn
        {
            float dt = 0;            // since the last frame, s
            float x = 0, z = 0;      // where they are, m
            uint16_t zone = 0;
            bool event = false;      // an event or a scene's script runs, or there is no field
            bool ride = false;       // none here at all
            bool blocked = false;    // in its ball: no room for it behind them
            bool out = false;        // it is to be seen
        };
        struct Calm
        {
            bool fresh = true;       // its next coming out follows a door, a battle, a talk, or the switch in Options
            bool out = false, again = false, event = false;
            uint16_t zone = 0;
            float sinceShown = 1000, outFor = 0, clear = 0, still = 0, eventFor = 0;
            float ax = 0, az = 0;    // where they were when `still` began
        };
        // Once a frame, first thing.
        inline void CalmStep(Calm &c, const CalmIn &in)
        {
            const float dt = in.dt > 0 ? in.dt : 0;
            c.sinceShown += dt;
            // What happened to it since the last frame.
            if (in.out && !c.out) { c.sinceShown = 0; c.outFor = 0; c.fresh = false; }
            else if (in.out) c.outFor += dt;
            else if (c.out) { c.again = c.outFor < CalmShort; c.clear = 0; }
            c.out = in.out;
            // A door, a battle, a talk: long enough, or another zone after it, or no field for a while.
            if (in.event)
            {
                if (!c.event) c.eventFor = 0;
                c.eventFor += dt;
                if (c.eventFor >= CalmEvent) c.fresh = true;
            }
            else
            {
                if (c.event && in.zone != c.zone) c.fresh = true;
                c.zone = in.zone;
            }
            if (dt >= CalmLost) c.fresh = true;
            c.event = in.event;
            if (c.out) c.fresh = false;   // what is out can't be about to come out
            // Do they stand? Within a small circle, so neither a shaking stick nor a frame without a new position counts.
            const float dx = in.x - c.ax, dz = in.z - c.az;
            if (!(dx * dx + dz * dz <= CalmStillR * CalmStillR)) { c.ax = in.x; c.az = in.z; c.still = 0; }
            else c.still += dt;
            if (in.event || in.ride || in.blocked) c.clear = 0;
            else c.clear += dt;
        }
        // Loaded, and it starts in its ball: after a door, a battle or a talk the room behind the player counts from here.
        inline void CalmInBall(Calm &c) { if (c.fresh) c.clear = 0; }
        // A tight place would like it gone: may it be?
        inline bool CalmMayGo(const Calm &c) { return c.outFor >= CalmMinOut; }
        // May it come out? freshHold: how long there must have been room after a door, a battle or a talk.
        // early: asked this much ahead of time (its model still has to be loaded).
        inline bool CalmMayCome(const Calm &c, float freshHold, float early = 0)
        {
            if (c.out) return false;   // it went only just now (a warp): first counted as gone
            if (c.fresh) return c.clear >= freshHold;
            if (c.sinceShown + early < CalmGap) return false;
            const float need = c.still >= CalmStill ? CalmStanding : c.again ? CalmAgain : CalmMoving;
            return c.clear + early >= need;
        }

        // --- The safety net: no wait on our side may last for good. All in game frames. ---
        // Loader state 1 only makes the model's heap; HeapGuard saw room for it a moment ago, so it takes a
        // frame. Past this it never will: nothing has been read yet, so the load can be called off.
        constexpr uint32_t HeapWaitMax = 60;
        // States 2-6 read files (a slow phone's storage takes its time). Past this it counts as stuck: it can't be
        // called off safely, so it is only stepped on, and nothing waits for it any more.
        constexpr uint32_t LoadMax = 600;
        // A teardown normally ends within a few frames. Past this it gets one step a frame, not 40, and nothing waits
        // for it any more.
        constexpr uint32_t TeardownMax = 120;
        // Whether a script or an event may wait for our model at all (then HoldOn counts the frames). Not for one that
        // never ends: a stuck load, or a teardown past its time, would hold every talk and scene from then on.
        // tearFrames: how long the teardown has run (0: none).
        inline bool WorthWaiting(bool loadStuck, uint32_t tearFrames) { return !loadStuck && tearFrames < TeardownMax; }
        // Such a teardown came to its end after all: its memory is back, so there may be a follower again. Not the third
        // time (each one costs a talk or a battle its wait), and not after a load that never ended.
        constexpr uint32_t StuckTearsMax = 3;
        inline bool MayTryAgain(uint32_t tearFrames, uint32_t stuckTears, uint32_t stuckLoads)
        {
            return tearFrames >= TeardownMax && stuckTears < StuckTearsMax && stuckLoads == 0;
        }
        // A scene's script waits for our model at most this long, once.
        constexpr uint32_t HoldMax = 600;
        // Frames without a question after which the next script gets a hold of its own.
        constexpr uint32_t HoldGap = 30;

        enum class LoadFate { GoOn, CallOff, Stuck };
        // framesInState1 / frames: since the load began. busy: a scene or battle is starting now.
        inline LoadFate JudgeLoad(uint8_t state, uint32_t frames, bool busy)
        {
            if (state == 1) return busy || frames > HeapWaitMax ? LoadFate::CallOff : LoadFate::GoOn;
            if (state >= 2 && state <= 6 && frames > LoadMax) return LoadFate::Stuck;
            return LoadFate::GoOn;
        }

        // A scene's script asks every frame whether to wait for us.
        struct Hold { uint32_t run = 0, last = 0; };
        inline bool HoldOn(Hold &h, uint32_t frame)
        {
            if (h.run != 0 && frame - h.last > HoldGap) h.run = 0;   // another script, later
            if (h.run == 0 || frame != h.last) h.run++;              // two scripts in one frame count once
            h.last = frame;
            return h.run <= HoldMax;
        }

        // Holding a script (its Update, 0x363950): one more frame on its own wait count (+0x84), which Update counts
        // down instead of running it. A script that has not run yet has state 0 (+0x88; 12 = asleep), and the game
        // takes 0 after an Update for "finished": held on its first frame, a talk or a scene ended there, unread
        // (23 Dec). So such a one is put to sleep for the frame, with a count no script waits for, and is
        // as good as new before the next: AMX runs a script from its start on 0, and goes on with it on 12.
        constexpr uint32_t HeldNew = 0x5D000000;
        constexpr uint16_t ScriptAsleep = 12;
        inline void WakeHeldNew(uint32_t &count, uint16_t &state)
        {
            if (count == HeldNew && state == ScriptAsleep) { count = 0; state = 0; }
        }
        inline void HoldScriptFrame(uint32_t &count, uint16_t &state)
        {
            if (state == 0 && count == 0) { state = ScriptAsleep; count = HeldNew; }
            count += 1;
        }

        // The player pushes the stick and doesn't move. Nearly always a wall: a line in the log, nothing more. But a move that
        // needs memory can wait for it and try again: with 20 KB of the pool left Lapras stood still under the stick, and
        // swam off once the follower was unloaded (Thor, 23 Dec). Most requests don't wait, they end the game
        // (0x3FD518), so this is a net under the ride rule, not instead of it. It acts only while the pool is short:
        // under PushShort in one piece, with our model in it. The one need measured is Lapras's, just over 320 KB, so
        // 400 KB is that and a margin; with LendSize lent 824 KB are left, so at a wall nothing happens.
        constexpr uint32_t PushMax = 90;           // 1.5 to 3 s
        constexpr float PushStick = 60.0f, PushMove = 2.0f;   // stick (about +-155), game units (171 = 1 m)
        constexpr uint32_t PushShort = 400 * 1024;
        constexpr uint32_t PushUnknown = 0xFFFFFFFF;          // what is left can't be read, or our model isn't in the pool
        enum class PushDo { Nothing, Say, PutAway };
        // x, z: where they stand still. said / away: said, or put away, at atX, atZ, until they are half a metre from there.
        struct Push { uint32_t frames = 0; float x = 0, z = 0, atX = 0, atZ = 0; bool said = false, away = false; };
        // left: the pool's largest piece, bytes.
        inline PushDo PushStep(Push &p, float x, float z, float stickX, float stickY, bool out, uint32_t left)
        {
            const float dx = x - p.x, dz = z - p.z, d2 = dx * dx + dz * dz;
            const float ax = x - p.atX, az = z - p.atZ;
            if ((p.said || p.away) && !(ax * ax + az * az < 85.0f * 85.0f)) p.said = p.away = false;
            if (p.away) return PushDo::Nothing;
            const bool pushing = stickX * stickX + stickY * stickY >= PushStick * PushStick;
            if (!out || !pushing || !(d2 < PushMove * PushMove))
            {
                p.frames = 0; p.x = x; p.z = z;
                return PushDo::Nothing;
            }
            if (++p.frames < PushMax) return PushDo::Nothing;
            p.frames = 0;                          // still short of memory after another PushMax: judged again then
            if (left < PushShort) { p.away = true; p.atX = x; p.atZ = z; return PushDo::PutAway; }
            if (p.said) return PushDo::Nothing;
            p.said = true; p.atX = x; p.atZ = z;
            return PushDo::Say;
        }

        // What a heap says its largest piece is, in bytes. The game takes 32 off for a block's header, also from the 0 of
        // a heap without any free piece (0x361004), so a full one said 4 GB. 1: nothing left; 0 stays "can't be read".
        inline uint32_t LargestPiece(uint32_t answer) { return answer >= 0xF0000000 ? 1 : answer; }

        // Following calls the game at addresses found in Ultra Sun. In Ultra Moon those between 0x39C774 and 0x49E7F0
        // lie 4 bytes higher: every call would land one instruction too early.
        inline bool GameFits(uint64_t titleId) { return titleId != 0x00040000001B5100ull; }

        // Whether the model that is out still looks like the Pokémon that should be. The personality value shows in one
        // species only: Spinda's spots.
        struct Look { uint16_t species = 0; uint8_t form = 0, sex = 0; bool shiny = false; uint32_t pid = 0; };
        constexpr uint16_t Spinda = 327;
        inline bool SameLook(const Look &a, const Look &b)
        {
            return a.species == b.species && a.form == b.form && a.shiny == b.shiny && a.sex == b.sex && (a.species != Spinda || a.pid == b.pid);
        }

        // Held back: more than HeldGap behind and not HeldMove further along their trail in HeldTime. The player ran
        // through a gap its body doesn't fit; Follower.cpp lets it skip the tight place once it is out of the picture.
        constexpr float HeldGap = 3.0f, HeldMove = 0.5f, HeldTime = 0.7f;
        struct Held { float at = 0, t = 0; };
        // The same close by: the player stands just past the gap, so it never gets HeldGap behind. Longer, as it is in the
        // picture: back into its ball and out beside them. Again only once they are NearAgain from where that was.
        constexpr float NearGap = 0.8f, NearTime = 1.2f, NearAgain = 3.0f;
        inline bool HeldStep(Held &h, float s, float behind, float dt, float gap = HeldGap, float time = HeldTime, float again = 0.1f)
        {
            if (behind <= gap || s > h.at + HeldMove || s < h.at - HeldMove) { h.at = s; h.t = 0; return false; }
            h.t += dt;
            if (h.t < time) return false;
            h.t = time - again; return true;   // asked again until it has moved
        }

        // A model we can ask the game for at all (a misread party must not send its loader after a file that isn't there).
        constexpr uint16_t SpeciesMax = 807;
        inline bool Loadable(uint16_t species, uint8_t form) { return species >= 1 && species <= SpeciesMax && form < 32; }

        // printf for the game thread, without the C library's number-to-text code for %f: that keeps shared lists
        // (HeapGuard.hpp) which the plugin's own thread uses too. Knows %d %u %x %s %c %% with l, 0, + and a width,
        // and %.Nf (N up to 3). Always ends the text.
        inline int Text(char *out, size_t size, const char *fmt, va_list ap)
        {
            size_t n = 0;
            if (size == 0) return 0;
            auto put = [&](char c) { if (n + 1 < size) out[n++] = c; };
            for (const char *f = fmt; *f; f++)
            {
                if (*f != '%') { put(*f); continue; }
                f++;
                bool zero = false, plus = false, lng = false;
                for (;; f++) { if (*f == '0') zero = true; else if (*f == '+') plus = true; else break; }
                int width = 0, prec = 6;
                while (*f >= '0' && *f <= '9') width = width * 10 + (*f++ - '0');
                if (*f == '.') { f++; prec = 0; while (*f >= '0' && *f <= '9') prec = prec * 10 + (*f++ - '0'); }
                while (*f == 'l') { lng = true; f++; }
                char num[24]; int k = 0; char sign = 0;
                auto digits = [&](unsigned long v, unsigned base, bool upper) {
                    do { const unsigned d = (unsigned)(v % base); num[k++] = (char)(d < 10 ? '0' + d : (upper ? 'A' : 'a') + d - 10); v /= base; } while (v != 0 && k < 22);
                };
                if (*f == 0) break;
                if (*f == '%') { put('%'); continue; }
                if (*f == 'c') { put((char)va_arg(ap, int)); continue; }
                if (*f == 's')
                {
                    const char *s = va_arg(ap, const char *);
                    for (s = s ? s : "(null)"; *s; s++) put(*s);
                    continue;
                }
                if (*f == 'f')
                {
                    const double v = va_arg(ap, double);
                    if (prec > 3) prec = 3;
                    const double a = v < 0 ? -v : v;
                    if (!(a < 1000000.0)) { put('?'); continue; }   // also not a number
                    const unsigned long scale = prec == 0 ? 1 : prec == 1 ? 10 : prec == 2 ? 100 : 1000;
                    unsigned long t = (unsigned long)(a * (double)scale + 0.5);
                    if (v < 0) sign = '-'; else if (plus) sign = '+';
                    for (int i = 0; i < prec; i++) { num[k++] = (char)('0' + t % 10); t /= 10; }
                    if (prec > 0) num[k++] = '.';
                    digits(t, 10, false);
                }
                else if (*f == 'd' || *f == 'i')
                {
                    const long v = lng ? va_arg(ap, long) : (long)va_arg(ap, int);
                    if (v < 0) sign = '-'; else if (plus) sign = '+';
                    digits(v < 0 ? 0ul - (unsigned long)v : (unsigned long)v, 10, false);
                }
                else if (*f == 'u' || *f == 'x' || *f == 'X')
                    digits(lng ? va_arg(ap, unsigned long) : (unsigned long)va_arg(ap, unsigned), *f == 'u' ? 10 : 16, *f == 'X');
                else { put('?'); continue; }
                const int pad = width - k - (sign ? 1 : 0);
                if (sign && zero) put(sign);
                for (int i = 0; i < pad; i++) put(zero ? '0' : ' ');
                if (sign && !zero) put(sign);
                while (k > 0) put(num[--k]);
            }
            out[n] = 0;
            return (int)n;
        }

        // Lines for the log, written on the game thread and taken by the plugin's own. One of each; full: the new line is dropped.
        struct LogRing
        {
            static constexpr uint32_t Lines = 8, Len = 160;
            char line[Lines][Len] = {};
            volatile uint32_t written = 0, taken = 0;
            void Say(const char *fmt, ...)
            {
                if (written - taken >= Lines) return;
                va_list ap; va_start(ap, fmt); Text(line[written % Lines], Len, fmt, ap); va_end(ap);
                __sync_synchronize();
                written = written + 1;
            }
            bool Take(char *out)   // Len bytes
            {
                if (taken == written) return false;
                __sync_synchronize();
                std::memcpy(out, line[taken % Lines], Len);
                __sync_synchronize();
                taken = taken + 1;
                return true;
            }
        };

        // The lead changed while the follower is out.
        enum class Swap { UnloadNow, Recall, Wait };
        // recState: 0 out, 1 going back, 2 in its ball, 3 coming out (Follower.cpp's Rec).
        // waited: frames since the change was first seen.
        constexpr uint32_t SwapWaitMax = 90;   // the recall takes 0.4 s; never hold the new lead long
        inline Swap LeadSwap(bool ball, bool following, int recState, uint32_t waited)
        {
            if (!ball || !following || recState == 2 || waited >= SwapWaitMax) return Swap::UnloadNow;
            if (recState == 0) return Swap::Recall;
            return Swap::Wait;   // going back, or still coming out (it goes back once it is out)
        }

        // The lead: index of the Pokémon that follows, or -1.
        struct Member { bool present = false, egg = false, statsKnown = false; uint16_t hp = 0, maxHp = 0; };
        inline int PickLead(const Member *m, int count, bool skipFainted)
        {
            int first = -1;
            for (int i = 0; i < count && i < 6; i++)
            {
                if (!m[i].present || m[i].egg) continue;
                if (first < 0) first = i;
                const bool fainted = m[i].statsKnown && m[i].maxHp > 0 && m[i].hp == 0;
                if (!skipFainted || !fainted) return i;
            }
            // Everyone fainted (can't really be in the field like that): the first, as before.
            return first;
        }
    }
}
