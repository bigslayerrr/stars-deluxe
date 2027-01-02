#include "SceneStack.hpp"
#include "Screens/RidePager.hpp"
#include "Lang.hpp"
#include "Settings.hpp"
#include "UI/Design.hpp"
#include "UI/Record.hpp"
#include <cstdio>
#include <string>

#ifdef __3DS__
#include <CTRPluginFramework.hpp>
#include "Scene.hpp"
#endif

namespace OneScreen
{
    bool RidePagerValid(const RidePagerState &s)
    {
        if (!s.object || !s.count || s.count > RidePagerRows || s.cursor >= s.count
            || (s.current != 0xFF && s.current >= RidePagerRows))
            return false;
        unsigned seen = 0;
        for (unsigned r = 0; r < s.count; ++r)
        {
            if (s.ids[r] >= RidePagerRows || (seen & (1u << s.ids[r])))
                return false;
            seen |= 1u << s.ids[r];
        }
        return true;
    }

    const char *RidePagerName(unsigned id)
    {
        // No Ride Pager message-file/line mapping has been located yet.
        static const char *const names[] = { "Tauros Charge", "Stoutland Search", "Mudsdale Gallop",
            "Machamp Shove", "Lapras Paddle", "Sharpedo Jet", "Charizard Glide" };
        return id < RidePagerRows ? names[id] : "Unknown ride";
    }

    // The same as the player reads it (RidePagerName stays English, for the log).
    static std::string RideWord(unsigned id)
    {
        switch (id)
        {
        case 0: return TR("ride.name.tauros", "Tauros Charge", "Ride Pager row: the ride's name as the game writes it in your language, or just the Pokémon's name. Max 20");
        case 1: return TR("ride.name.stoutland", "Stoutland Search", "Ride Pager row: the ride's name as the game writes it in your language, or just the Pokémon's name. Max 20");
        case 2: return TR("ride.name.mudsdale", "Mudsdale Gallop", "Ride Pager row: the ride's name as the game writes it in your language, or just the Pokémon's name. Max 20");
        case 3: return TR("ride.name.machamp", "Machamp Shove", "Ride Pager row: the ride's name as the game writes it in your language, or just the Pokémon's name. Max 20");
        case 4: return TR("ride.name.lapras", "Lapras Paddle", "Ride Pager row: the ride's name as the game writes it in your language, or just the Pokémon's name. Max 20");
        case 5: return TR("ride.name.sharpedo", "Sharpedo Jet", "Ride Pager row: the ride's name as the game writes it in your language, or just the Pokémon's name. Max 20");
        case 6: return TR("ride.name.charizard", "Charizard Glide", "Ride Pager row: the ride's name as the game writes it in your language, or just the Pokémon's name. Max 20");
        default: return RidePagerName(id);
        }
    }

    // The game's line under its list for the highlighted ride (English, read off the game's
    // screen 7 Dec). Lapras and Sharpedo's own lines only show on water: until they are read
    // there, the header just says RIDE for them.
    const char *RidePagerHint(unsigned id, bool available)
    {
        if (!available)
            return TR("ride.no_call", "You can't call this Pokémon here.", "Ride Pager line. Max 44");
        switch (id)
        {
        case 0: return TR("ride.hint.tauros", "This Tauros's charge can break rocks.", "Ride Pager line. Max 48");
        case 1: return TR("ride.hint.stoutland", "This Stoutland can search for buried items.", "Ride Pager line. Max 48");
        case 2: return TR("ride.hint.mudsdale", "This Mudsdale can run over rocky terrain.", "Ride Pager line. Max 48");
        case 3: return TR("ride.hint.machamp", "This Machamp can move heavy boulders.", "Ride Pager line. Max 48");
        case 4: return TR("ride.hint.lapras", "This Lapras allows you to fish on the water.", "Ride Pager line. Max 48");
        case 5: return TR("ride.hint.sharpedo", "This Sharpedo's tackle can break rocks.", "Ride Pager line. Max 48");
        case 6: return TR("ride.hint.charizard", "This Charizard flies you to other places.", "Ride Pager line. Max 48");
        default: return nullptr;
        }
    }

    const char *RidePagerRowButton(unsigned row)
    {
        static const char *const buttons[] = { "ride_pager.row_0", "ride_pager.row_1", "ride_pager.row_2",
            "ride_pager.row_3", "ride_pager.row_4", "ride_pager.row_5", "ride_pager.row_6" };
        return row < RidePagerRows ? buttons[row] : nullptr;
    }

#ifdef __3DS__
    RidePagerState ReadRidePager(u32 sceneManager, const std::string &scene)
    {
        using namespace CTRPluginFramework;
        RidePagerState s;
        if (scene != "FieldRo")
            return s;
        const auto read = [](u32 at) { u32 value = 0; Process::Read32(at, value); return value; };
        const auto readable = [](u32 at, u32 bytes) {
            return at && at <= ~0u - bytes && Process::CheckAddress(at, MEMPERM_READ)
                && Process::CheckAddress(at + bytes - 1, MEMPERM_READ);
        };
        const u32 manager = readable(sceneManager, 4) ? read(sceneManager) : 0;
        if (!readable(manager, 4 * SceneStackSlots))
            return s;
        for (u32 i = 0; i < SceneStackSlots; ++i)
        {
            const u32 object = read(manager + 4 * i);
            if (!readable(object, 0x18))
                continue;
            const u32 vt = read(object), module = CroModuleOf(vt);
            if (!module || vt != module + 0x18420 || CroModuleName(module) != "FieldMenu")
                continue;
            const u32 list = read(object + 0x14);
            if (!readable(list, 0x65) || read(list) != module + 0x1848C)
                continue;
            s.object = list;
            s.count = read(list + 0x54);
            s.cursor = read(list + 0x4C);
            Process::Read8(list + 0x0C, s.current);
            u8 dialog = 0;
            Process::Read8(list + 0x64, dialog);
            s.dialog = dialog != 0;
            for (unsigned r = 0; r < RidePagerRows; ++r)
                Process::Read8(list + 0x59 + r, s.ids[r]);
            // The object's first bytes, for the usable-flag learner.
            if (readable(list, RidePagerState::RawBytes))
            {
                for (u32 i = 0; i < RidePagerState::RawBytes; i += 4)
                {
                    const u32 w = read(list + i);
                    for (u32 k = 0; k < 4; k++) s.raw[i + k] = (u8)(w >> (8 * k));
                }
                s.rawValid = true;
            }
            return RidePagerValid(s) ? s : RidePagerState{};
        }
        return s;
    }
#endif

    void RidePagerScreen::Begin(std::vector<std::string> &)
    {
        ++m_begins;
        m_state = RidePagerState{};
        m_ready = m_busy = false;
        m_glitch = 0;
        m_usable = m_registered = m_stable = 0;
        m_candidate = ~0u;
        m_opened = m_calling = false;
        m_tapTarget = -1;
        m_from = -1;
        ++m_version;
        // The learner keeps what it learned across openings; a new game session
        // starts it again.
    }

    void RidePagerScreen::SetState(const RidePagerState &s)
    {
        // What is listed, not where: at 60 fps the list's object was read at two addresses in
        // turn, and each switch reset the screen.
        bool structure = s.count != m_state.count || s.dialog != m_state.dialog;
        for (unsigned r = 0; r < RidePagerRows; ++r)
            structure = structure || s.ids[r] != m_state.ids[r];
        // Even while the old picture is kept for a transient reread, a queued
        // selection must not keep walking or confirm a different list.
        if (structure || !RidePagerValid(s)) m_tapTarget = -1;
        // While the game redraws its list after a cursor move, a few frames read as a different
        // or invalid list; resetting on them made the HD pager vanish for a second on every
        // move. A change has to last ~half a second before it counts (closing is caught by
        // SubScreens, which drops the screen once the list is gone).
        if ((structure || !RidePagerValid(s)) && !s.dialog && m_ready && ++m_glitch < 30)
            return;
        if (!structure && RidePagerValid(s))
            m_glitch = 0;
        if (structure || !RidePagerValid(s))
        {
            m_glitch = 0;
            if (m_ready) ++(structure ? m_structResets : m_invalidResets);
            m_ready = false;
            m_stable = m_usable = m_registered = 0;
            m_candidate = ~0u;
        }
        if (structure || s.cursor != m_state.cursor || s.current != m_state.current)
        {
            ++m_version;
            m_refusedRow = -1;
            m_from = structure || !m_ready || s.cursor == m_state.cursor ? -1 : (int)m_state.cursor;
            m_movedMs = m_now;
        }
        m_state = s;
    }

    const std::vector<SamplePoint> &RidePagerScreen::Samples() const
    {
        static const std::vector<SamplePoint> points = [] {
            std::vector<SamplePoint> p;
            for (int r = 0; r < RidePagerRows; ++r)
            {
                p.push_back({ 290, (s16)(30 * r + 15) });
                p.push_back({ 44, (s16)(30 * r + 15) });
            }
            // Then, per row, points along the ride's name: a usable ride's name is black, a
            // ride that can't be called here is grey (darkest pixel ~85 at x 110-240).
            for (int r = 0; r < RidePagerRows; ++r)
                for (int i = 0; i < RidePagerTextPoints; ++i)
                    p.push_back({ (s16)(112 + 6 * (i % 8)), (s16)(30 * r + 13 + 3 * (i / 8)) });
            return p;
        }();
        return points;
    }

    static bool RowBright(const Sample &s)
    {
        // Usable rows are white-blue; the selected one pulses toward cyan (seen 146-163,
        // 221-232, 218-231 on the Thor at 60 fps), so anything light counts. Unusable rows
        // are the grey below (green under 190), which this never takes.
        return (s.r >= 185 && s.r <= 230 && s.g >= 235 && s.b >= 240) || (s.r >= 120 && s.g >= 205 && s.b >= 205);
    }
    static bool RowGrey(const Sample &s)
    {
        return s.r >= 85 && s.r <= 130 && s.g >= 140 && s.g <= 190 && s.b >= 190 && s.b <= 235;
    }
    static SamplePoint ButtonPoint(unsigned r) { return { 290, (s16)(30 * r + 15) }; }
    static SamplePoint PlusPoint(unsigned r) { return { 44, (s16)(30 * r + 15) }; }
    static SamplePoint TextPoint(unsigned r, int i) { return { (s16)(112 + 6 * (i % 8)), (s16)(30 * r + 13 + 3 * (i / 8)) }; }

    RidePagerReading RidePagerRead(const RidePagerState &state, const Match::Source &src, bool tolerant)
    {
        RidePagerReading out;
        bool valid = RidePagerValid(state) && !state.dialog;
        int ink[RidePagerRows];
        bool bright[RidePagerRows] = {}, grey[RidePagerRows] = {};
        for (unsigned r = 0; valid && r < state.count && r < (unsigned)RidePagerRows; ++r)
        {
            const SamplePoint bp = ButtonPoint(r), pp = PlusPoint(r);
            const Sample s = Match::At(src, bp.x, bp.y), plus = Match::At(src, pp.x, pp.y);
            // Tolerant: wider ranges for a darker GPU, kept apart by green (grey rows below 195).
            bright[r] = tolerant ? s.r >= 110 && s.g >= 195 && s.b >= 195 : RowBright(s);
            grey[r] = tolerant ? s.r >= 75 && s.r <= 135 && s.g >= 125 && s.g < 195 && s.b >= 170 && s.b <= 240 : RowGrey(s);
            // Tolerant: a GPU that shades the UI darker (or a blur) moves the flat plus box a
            // little; the ranges widen, still apart from each other and from the buttons.
            const bool orange = tolerant ? plus.r >= 200 && plus.g >= 105 && plus.g <= 185 && plus.b <= 50
                                         : plus.r >= 235 && plus.g >= 125 && plus.g <= 180 && plus.b <= 30;
            const bool empty = tolerant ? plus.r >= 170 && plus.r <= 235 && plus.g >= 170 && plus.g <= 235
                                          && plus.b >= 170 && plus.b <= 235
                                        : plus.r >= 190 && plus.r <= 230 && plus.g >= 190 && plus.g <= 230
                                          && plus.b >= 190 && plus.b <= 230;
            valid = (bright[r] || grey[r]) && (orange || empty);
            // Usable from the name's ink, not the button: a greyed row that is also selected
            // pulses into the "bright" range (123,216,216 read on the Thor), so it counted
            // as usable and A on it did nothing. Tolerant: the darkest pixel of a 1 px window
            // around each point (a blurred stroke's centre is between the points).
            ink[r] = 255;
            const int reach = tolerant ? 1 : 0;
            for (int i = 0; i < RidePagerTextPoints; ++i)
            {
                const SamplePoint tp = TextPoint(r, i);
                for (int dy = -reach; dy <= reach; dy++)
                    for (int dx = -reach; dx <= reach; dx++)
                    {
                        Sample t;
                        if (!src.read(src.ctx, tp.x + dx, tp.y + dy, t)) continue;
                        const int l = (t.r + t.g + t.b) / 3;
                        if (l < ink[r]) ink[r] = l;
                    }
            }
            if (orange) out.registered |= 1u << r;
        }
        out.valid = valid;
        if (!valid) return out;
        const unsigned count = state.count < (unsigned)RidePagerRows ? state.count : (unsigned)RidePagerRows;
        if (!tolerant)
        {
            for (unsigned r = 0; r < count; ++r)
                if ((bright[r] || grey[r]) && ink[r] < 50) out.usable |= 1u << r;
            out.known = (1u << count) - 1;
            return out;
        }
        // Rows off the cursor: the button says it (flat colour). Their names calibrate the
        // cursor row's ink threshold: between the darkest grey name and the lightest black one.
        int blackMax = -1, greyMin = 256;
        for (unsigned r = 0; r < count; ++r)
        {
            if (r == state.cursor) continue;
            if (bright[r]) { out.usable |= 1u << r; if (ink[r] > blackMax) blackMax = ink[r]; }
            else if (grey[r] && ink[r] < greyMin) greyMin = ink[r];
            out.known |= 1u << r;
        }
        int cut = 50;
        if (blackMax >= 0 && greyMin < 256 && greyMin > blackMax) cut = (blackMax + greyMin + 1) / 2;
        else if (blackMax >= 0) cut = blackMax + 25 > 50 ? blackMax + 25 : 50;   // blur lifted black: follow it
        else if (greyMin < 256) cut = greyMin - 20 < 50 ? greyMin - 20 : 50;
        out.inkCut = cut;
        if (state.cursor < count && (bright[state.cursor] || grey[state.cursor]) && ink[state.cursor] < cut)
            out.usable |= 1u << state.cursor;
        return out;
    }

    // --- The usable-flag learner ---

    void RideUsableLearner::Reset(void)
    {
        m_alive.clear();
        m_mixed = m_distinct = 0;
        m_lastMask = ~0u;
    }

    bool RideUsableLearner::UsableAt(const RidePagerState &st, u32 o, Kind kind, unsigned row, bool &ok) const
    {
        ok = true;
        const u32 n = RidePagerState::RawBytes;
        const auto word = [&st, o, &ok](u32 bytes) -> u32 {
            if (o + bytes > RidePagerState::RawBytes) { ok = false; return 0; }
            u32 v = 0;
            for (u32 i = 0; i < bytes; i++) v |= (u32)st.raw[o + i] << (8 * i);
            return v;
        };
        switch (kind)
        {
        case RowNonZero: if (o + row >= n) { ok = false; return false; } return st.raw[o + row] != 0;
        case RowZero:    if (o + row >= n) { ok = false; return false; } return st.raw[o + row] == 0;
        case BitRow8:  return (word(1) >> row) & 1;
        case BitRow16: return (word(2) >> row) & 1;
        case BitRow32: return (word(4) >> row) & 1;
        case BitId8:   if (st.ids[row] >= 8) { ok = false; return false; } return (word(1) >> st.ids[row]) & 1;
        case BitId16:  if (st.ids[row] >= 16) { ok = false; return false; } return (word(2) >> st.ids[row]) & 1;
        case BitId32:  if (st.ids[row] >= 32) { ok = false; return false; } return (word(4) >> st.ids[row]) & 1;
        default: ok = false; return false;
        }
    }

    bool RideUsableLearner::Holds(const RidePagerState &st, u32 o, Kind kind, unsigned row) const
    {
        bool ok = true;
        (void)UsableAt(st, o, kind, row, ok);
        return ok;
    }

    void RideUsableLearner::Observe(const RidePagerState &st, unsigned usable, unsigned known)
    {
        if (!st.rawValid || known == 0) return;
        const u32 n = RidePagerState::RawBytes;
        if (m_alive.empty()) m_alive.assign(n * Kinds, 1);
        // The cursor, count and ids live in the object too: never take those for the flag.
        static const u32 own[] = { 0x0C, 0x4C, 0x4D, 0x4E, 0x4F, 0x54, 0x55, 0x56, 0x57, 0x64 };
        for (u32 o : own) for (u32 k = 0; k < Kinds; k++) m_alive[o * Kinds + k] = 0;
        for (u32 o = 0x59; o < 0x59 + RidePagerRows; o++) for (u32 k = 0; k < Kinds; k++) m_alive[o * Kinds + k] = 0;
        for (u32 o = 0; o < n; o++)
            for (u32 k = 0; k < Kinds; k++)
            {
                u8 &alive = m_alive[o * Kinds + k];
                if (!alive) continue;
                for (unsigned r = 0; r < st.count && r < (unsigned)RidePagerRows; r++)
                {
                    if (!(known & (1u << r))) continue;
                    bool ok = true;
                    const bool u = UsableAt(st, o, (Kind)k, r, ok);
                    if (!ok || u != ((usable >> r) & 1)) { alive = 0; break; }
                }
            }
        const unsigned mask = usable & known;
        if ((mask != 0) && (mask != known)) m_mixed++;
        if (mask != m_lastMask) { m_distinct++; m_lastMask = mask; }
    }

    bool RideUsableLearner::Learned(void) const
    {
        if (m_mixed < 3 || m_distinct < 3 || m_alive.empty()) return false;   // and it keeps checking: a known row that disagrees drops the layout
        unsigned left = 0;
        for (u8 a : m_alive) left += a;
        return left == 1;
    }

    unsigned RideUsableLearner::Predict(const RidePagerState &st) const
    {
        unsigned mask = 0;
        if (!Learned() || !st.rawValid) return 0;
        for (u32 i = 0; i < m_alive.size(); i++)
        {
            if (!m_alive[i]) continue;
            for (unsigned r = 0; r < st.count && r < (unsigned)RidePagerRows; r++)
            {
                bool ok = true;
                if (UsableAt(st, i / Kinds, (Kind)(i % Kinds), r, ok) && ok) mask |= 1u << r;
            }
        }
        return mask;
    }

    std::string RideUsableLearner::Describe(void) const
    {
        static const char *names[] = { "byte per row, non-zero", "byte per row, zero", "u8 bit per row", "u16 bit per row",
                                       "u32 bit per row", "u8 bit per ride id", "u16 bit per ride id", "u32 bit per ride id" };
        unsigned left = 0;
        std::string first;
        for (u32 i = 0; i < m_alive.size(); i++)
            if (m_alive[i])
            {
                if (left++ < 4)
                {
                    char b[64];
                    std::snprintf(b, sizeof b, "%slist+0x%X %s", first.empty() ? "" : "; ", (unsigned)(i / Kinds), names[i % Kinds]);
                    first += b;
                }
            }
        char head[96];
        std::snprintf(head, sizeof head, "ride-pager: usable flag %s (%u left, %u mixed readings): ",
                      Learned() ? "learned" : "learning", left, m_mixed);
        return head + first;
    }

    // --- The screen's readings ---

    void RidePagerScreen::Sampled(const Sample *samples, std::vector<std::string> &log)
    {
        char dbg[128];
        std::snprintf(dbg, sizeof(dbg), "samples %u: %d,%d,%d / %d,%d,%d, state %d dialog %d count %u", ++m_samples,
                      samples[0].r, samples[0].g, samples[0].b, samples[1].r, samples[1].g, samples[1].b,
                      (int)RidePagerValid(m_state), (int)m_state.dialog, (unsigned)m_state.count);
        m_debug = dbg;
        std::snprintf(dbg, sizeof(dbg), " | begins %u struct %u invalid %u samples %u", m_begins, m_structResets,
                      m_invalidResets, m_sampleResets);
        m_debug += dbg;
        const std::vector<SamplePoint> &points = Samples();
        const Match::PointSamples ps = { points.data(), samples, (u32)points.size() };
        Apply(RidePagerRead(m_state, Match::FromPoints(ps), false), log);
    }

    void RidePagerScreen::SampledFrom(const Match::Source &src, const Sample *centres, std::vector<std::string> &log)
    {
        (void)centres;
        RidePagerReading read = RidePagerRead(m_state, src, true);
        if (read.valid)
        {
            m_learner.Observe(m_state, read.usable, read.known);
            // Once learned, memory decides; the pixels only had to agree on the rows they knew.
            if (m_learner.Learned())
            {
                const unsigned mem = m_learner.Predict(m_state);
                if (!m_learnLogged) { m_learnLogged = true; log.push_back(m_learner.Describe()); }
                read.usable = mem;
            }
        }
        Apply(read, log);
    }

    void RidePagerScreen::Apply(const RidePagerReading &read, std::vector<std::string> &log)
    {
        if (!read.valid)
        {
            // A stale bottom-screen buffer at 60 fps reads as invalid on some frames: stay
            // ready through a few of those.
            // Once ready, the pager's own state (SetState) says when it closes: a colour read
            // mid-pulse is not a reason to drop it.
            if (m_ready || ++m_badSamples < 8)
                return;
            if (m_ready) ++m_sampleResets;
            m_ready = false;
            m_stable = 0;
            m_candidate = ~0u;
            return;
        }
        m_badSamples = 0;
        const unsigned usable = read.usable, registered = read.registered;
        const unsigned candidate = usable | (registered << RidePagerRows);
        if (candidate != m_candidate)
        {
            // A new reading must hold before it counts; the pager stays up meanwhile (the
            // selected row's pulse changed the reading every few frames at 60 fps).
            m_candidate = candidate;
            m_stable = 0;
        }
        if (m_stable < 3) ++m_stable;
        if (m_stable == 3 && (!m_ready || usable != m_usable || registered != m_registered))
        {
            m_usable = usable;
            m_registered = registered;
            m_ready = true;
            if (!m_opened) { m_opened = true; m_shownMs = m_now; }
            ++m_version;
            log.push_back(Status());
        }
    }

    bool RidePagerScreen::Ready() const { return m_ready && RidePagerValid(m_state) && !m_state.dialog; }
    bool RidePagerScreen::Available(unsigned row) const { return Ready() && row < m_state.count && (m_usable & (1u << row)); }
    bool RidePagerScreen::Registered(unsigned row) const { return Ready() && row < m_state.count && (m_registered & (1u << row)); }
    u32 RidePagerScreen::CaptureKeys() const
    {
        return Ready() ? ScreenKey::DPad | ScreenKey::A | ScreenKey::B | (1u << 11) : 0; // Y also selects/dismounts
    }

    static const ActionDef &PagerTap(unsigned row)
    {
        static const std::vector<ActionDef> defs = [] {
            std::vector<ActionDef> out;
            for (unsigned r = 0; r <= RidePagerRows; ++r)
                out.push_back({ r == RidePagerRows ? "ride-pager-back" : RidePagerRowButton(r), "Ride Pager tap",
                    InScene(SceneField), { StepTap(r == RidePagerRows ? "ride_pager.back" : RidePagerRowButton(r)), StepWait(60) } });
            return out;
        }();
        return defs[row];
    }

    const ActionDef *RidePagerScreen::Key(u32 key, std::vector<std::string> &log)
    {
        if (!Ready() || m_busy) return nullptr;
        const ActionDef *def = nullptr;
        if (key == ScreenKey::B) def = &PagerTap(RidePagerRows);
        else if (key == ScreenKey::Up || key == ScreenKey::Down)
            def = &ScreenPressAction(key == ScreenKey::Up ? "ride-pager-up" : "ride-pager-down", SceneField, key, 24);
        else if (key == ScreenKey::A || key == (1u << 11))
        {
            // A tapped row the cursor is still walking to: its own A comes when it's there. Pressed on the way, A
            // called the Pokemon it was just passing (Machamp for a tap on Charizard).
            if (m_tapTarget >= 0) return nullptr;
            if (!Available(m_state.cursor))
            {
                log.push_back("ride-pager: unavailable row, no input sent");
                // Say why, as the game does on its touch screen (that message was never seen).
                m_refusedRow = (int)m_state.cursor;
                ++m_version;
                return nullptr;
            }
            const ActionDef &tap = PagerTap(m_state.cursor);
            // Rows 1/2/4/5 are measured, not tap-verified. Keep the queue's
            // verification rule: the game's A selects its memory cursor.
            def = CheckAction(tap).empty() ? &tap : &ScreenPressAction("ride-pager-select", SceneField, ScreenKey::A, 60);
        }
        if (def) { m_busy = true; m_moving = key == ScreenKey::Up || key == ScreenKey::Down; m_calling = !m_moving && key != ScreenKey::B; ++m_version; }
        return def;
    }

    // A tap on a row (phones, Mac): on the highlighted one, as A; on another, the cursor walks
    // there with the game's own Up / Down (PendingKey, one press per settled reading) and then A.
    u32 RidePagerScreen::Tap(s32 x, s32 y, std::vector<std::string> &log)
    {
        if (!Ready() || m_busy) return 0;
        const UI::Rect a = Area();
        for (unsigned r = 0; r < m_state.count && r < RidePagerRows; ++r)
        {
            const UI::Rect row = Styled() ? Screens::RideRowBox((int)r, GetSettings().uiStyle == UiStyle::Honeycomb)
                                          : UI::Rect{ a.x + 6, a.y + 22 + (s32)(26 * r), a.w - 12, 26 };
            if (x < row.x || x >= row.Right() || y < row.y || y >= row.Bottom()) continue;
            log.push_back("ride-pager: tap on row " + std::to_string(r));
            if (r == m_state.cursor) { m_tapTarget = -1; return ScreenKey::A; }
            m_tapTarget = (int)r;
            return 0;
        }
        return 0;
    }

    u32 RidePagerScreen::PendingKey(void)
    {
        if (m_tapTarget < 0 || !Ready() || m_busy || m_stable < 3) return 0;
        if ((unsigned)m_tapTarget >= m_state.count || (unsigned)m_tapTarget >= RidePagerRows)
        {
            m_tapTarget = -1;
            return 0;
        }
        if ((int)m_state.cursor < m_tapTarget) return ScreenKey::Down;
        if ((int)m_state.cursor > m_tapTarget) return ScreenKey::Up;
        m_tapTarget = -1;
        return ScreenKey::A;
    }

    void RidePagerScreen::ActionDone(std::vector<std::string> &)
    {
        // After a cursor move it stays ready (the next stable reading updates which rows are
        // usable): dropping m_ready hid the HD pager for about a second after every move.
        m_busy = false;
        if (!m_moving)
        {
            m_ready = false;    // a ride or Back: the pager closes now (it lingered 5 s after a ride)
            m_tapTarget = -1;
        }
        m_moving = m_calling = false;
        m_stable = 0;
        m_candidate = ~0u;
        ++m_version;
    }

    std::string RidePagerScreen::Status() const
    {
        return std::string("ride-pager: ") + (Ready() ? "ready" : "waiting") + ", row "
            + std::to_string(m_state.cursor) + ", current " + (m_state.current == 0xFF ? "on foot" : RidePagerName(m_state.current))
            + ", usable " + std::to_string(m_usable) + ", registered " + std::to_string(m_registered) + " | " + m_debug
            + [this] { char b[24]; std::snprintf(b, sizeof(b), " | list %08lX", (unsigned long)m_state.object); return std::string(b); }();
    }

    // --- Alola Edge and Honeycomb ---

    bool RidePagerScreen::Styled(void) { return GetSettings().uiStyle != UiStyle::Current && UI::Record::HostDrawsSlices(); }

    void RidePagerScreen::SetIcons(const u16 *icons)
    {
        for (unsigned i = 0; i < (unsigned)RidePagerRows; ++i)
        {
            if (icons[i] == m_icons[i]) continue;
            m_icons[i] = icons[i];
            ++m_version;
        }
    }

    Screens::RideView RidePagerScreen::View(void) const
    {
        Screens::RideView v;
        v.title = TR("ride.title", "RIDE", "Ride Pager heading. Max 14");
        v.riding = TR("ride.riding", "Riding", "Ride Pager row: you are on this one now. Max 10");
        v.cursor = (int)m_state.cursor;
        for (unsigned r = 0; r < m_state.count && r < (unsigned)RidePagerRows; ++r)
        {
            const unsigned id = m_state.ids[r];
            Screens::RideRow row;
            row.name = RideWord(id);
            row.type = Screens::RideType(id);
            row.icon = id < (unsigned)RidePagerRows ? m_icons[id] : 0;
            row.usable = Available(r);
            row.ridden = m_state.current == id;
            row.refused = m_refusedRow == (int)r;
            row.plus = Registered(r);
            const char *line = row.usable ? RidePagerHint(id, true)
                : row.ridden ? TR("ride.no_down", "You can't get down from this Pokémon here.", "Ride Pager line. Max 48")
                : r == m_state.cursor ? RidePagerHint(id, false)
                : TR("ride.not_here", "Not here", "Ride Pager row: it can't be called here. Max 12");
            row.line = line != nullptr ? line : "";
            v.rows.push_back(row);
        }
        v.can = Available(m_state.cursor);
        v.ask = m_calling ? TR("ride.wait", "Wait", "Ride Pager, button hint beside A while it is called. Max 10")
            : m_state.cursor < m_state.count && m_state.current == m_state.ids[m_state.cursor] ? TR("ride.get_down", "Get down", "Ride Pager, button hint beside A: get off the Pokémon. Max 12")
            : TR("ride.ride", "Ride", "Ride Pager, button hint beside A: call it and ride. Max 12");
        return v;
    }

    Screens::RideClock RidePagerScreen::Clock(void) const
    {
        Screens::RideClock c;
        c.still = GetSettings().menuMotion == 2;
        c.reduced = GetSettings().reducedMotion;
        if (c.still) return c;
        c.shown = (float)(m_now - m_shownMs) / 1000.f;
        c.moved = (float)(m_now - m_movedMs) / 1000.f;
        c.from = m_from;
        return c;
    }

    u32 RidePagerScreen::DrawKey() const
    {
        if (!Styled()) return m_version;
        // On its way out, before the screen is taken down: what stood there last, not a list gone grey.
        if (!Ready()) return m_drawKey;
        if (Screens::RidesMoving(View(), Clock())) return m_drawKey = 0x80000000u | m_now;
        return m_drawKey = (((m_version * 31u + UI::Design::FontEpoch()) * 4u) | (u32)GetSettings().uiStyle) & 0x7FFFFFFFu;
    }

    void RidePagerScreen::Draw(UI::Canvas &canvas) const
    {
        using namespace UI::Theme;
        if (Styled())
        {
            Screens::DrawRides(canvas, View(), GetSettings().uiStyle == UiStyle::Honeycomb, Clock());
            return;
        }
        const UI::Rect a = Area();
        const bool dock = a.w < 300;
        if (dock)
        {
            // Stars Deluxe: a dock on the right with compact rows; a ride that cannot be used
            // now is dimmed, the one being ridden says so, a registered one has a gold +.
            DrawSurface(canvas, a, 14);
            TextStyle head;
            head.size = TextSize::Small;
            head.color = UI::Rgb(0xA8, 0xB6, 0xCC);
            // The highlighted ride's line from the game (no room under a full list), else RIDE.
            // The ride you're on, greyed (on water): the game says you can't get down here.
            const bool riddenHere = m_state.cursor < m_state.count && m_state.current == m_state.ids[m_state.cursor]
                && !Available(m_state.cursor);
            const std::string title = TR("ride.title", "RIDE", "Ride Pager heading. Max 14");
            const char *hint = riddenHere ? TR("ride.no_down", "You can't get down from this Pokémon here.", "Ride Pager line. Max 48")
                : m_state.cursor < m_state.count ? RidePagerHint(m_state.ids[m_state.cursor], Available(m_state.cursor)) : nullptr;
            const UI::Rect headBox = { a.x + 12, a.y + 4, a.w - 20, 16 };
            const std::string line = hint ? std::string(hint) : title;
            DrawText(canvas, line, headBox, Fitted(head, line, headBox.w));
            for (unsigned r = 0; r < m_state.count && r < RidePagerRows; ++r)
            {
                const UI::Rect row = { a.x + 6, a.y + 22 + (s32)(26 * r), a.w - 12, 24 };
                const bool available = Available(r);
                canvas.Group((u16)(80 + r));   // the rows come in one after another
                canvas.FillRoundRect(row, 10, available ? SurfaceRaised : UI::Rgb(0x1B, 0x2C, 0x47, 0x70));
                canvas.StrokeRoundRect(row, 10, SurfaceEdge, 1);
                if (r == m_state.cursor)
                {
                    DrawSelectionFrame(canvas, row, 10);
                    DrawSelectionCursor(canvas, row.x + 13, row.y + row.h / 2);
                }
                const bool current = m_state.current == m_state.ids[r];
                TextStyle label;
                label.size = TextSize::Small;
                label.color = available ? WindowText : UI::Rgb(0x6A, 0x78, 0x8C);
                const std::string name = RideWord(m_state.ids[r]);
                TextStyle badge = label;
                badge.align = UI::Align::Right;
                // "Riding" or "Not here" at the row's right end; the name keeps clear of it.
                const std::string state = current ? TR("ride.riding", "Riding", "Ride Pager row: you are on this one now. Max 10")
                    : m_refusedRow == (int)r ? TR("ride.not_here", "Not here", "Ride Pager row: it can't be called here. Max 12") : "";
                const s32 most = current ? 44 : 52;
                const s32 room = state.empty() ? row.w - 60 : row.w - 18 - 14 - 5 - std::min(most, MeasureText(state, badge.size));
                DrawText(canvas, name, UI::Rect{ row.x + 18, row.y + 4, room, 16 }, Fitted(label, name, room));
                if (current)
                {
                    badge.color = Lagoon;
                    DrawText(canvas, state, UI::Rect{ row.Right() - 58, row.y + 4, most, 16 }, Fitted(badge, state, most));
                }
                else if (m_refusedRow == (int)r)
                {
                    // Refused here: said in the row (a line under the list ran into the button
                    // prompts with a full pager, seen on the Thor 28 Nov).
                    badge.color = SunGold;
                    DrawText(canvas, state, UI::Rect{ row.Right() - 66, row.y + 4, most, 16 }, Fitted(badge, state, most));
                }
                if (Registered(r))
                {
                    badge.color = SunGold;
                    DrawText(canvas, "+", UI::Rect{ row.Right() - 14, row.y + 4, 10, 16 }, badge);
                }
            }
            canvas.Group(0);
            DrawScreenPrompts(canvas, a, { { Button::B, TR("prompt.back", "Back", "Button hint beside B: go back. Max 10") } },
                { { Button::A, m_busy ? TR("ride.wait", "Wait", "Ride Pager, button hint beside A while it is called. Max 10") : m_state.current == m_state.ids[m_state.cursor] ? TR("ride.get_down", "Get down", "Ride Pager, button hint beside A: get off the Pokémon. Max 12")
                                                       : TR("ride.ride", "Ride", "Ride Pager, button hint beside A: call it and ride. Max 12") } });
            return;
        }
        DrawWaterBackground(canvas, Area());
        for (unsigned r = 0; r < m_state.count && r < RidePagerRows; ++r)
        {
            const UI::Rect row = { 10, (s32)(3 + 30 * r), 380, 27 };
            const bool available = Available(r);
            canvas.Group((u16)(80 + r));   // the rows come in one after another
            DrawRowBackground(canvas, row, RowKind::Option);
            if (!available) canvas.FillRect(row, UI::Rgb(80, 100, 125, 180));
            if (r == m_state.cursor)
            {
                DrawSelectionFrame(canvas, row, std::min(RowRadius, row.h / 2));
                DrawSelectionCursor(canvas, 29, row.y + row.h / 2);
            }
            TextStyle label;
            label.color = available ? RowText(canvas) : (Modern(canvas) ? UI::Rgb(0x7A, 0x88, 0x9C) : UI::Rgb(65, 75, 90));
            const std::string name = RideWord(m_state.ids[r]);
            DrawText(canvas, name, { 34, row.y, 200, row.h }, Fitted(label, name, 200));
            TextStyle badge;
            badge.size = TextSize::Small;
            badge.align = UI::Align::Right;
            const bool current = m_state.current == m_state.ids[r];
            badge.color = label.color;
            const std::string marks = current ? TR("ride.riding", "Riding", "Ride Pager row: you are on this one now. Max 10") : available ? ""
                                    : m_refusedRow == (int)r ? TR("ride.cant_call", "Can't call it here", "Ride Pager row: it can't be called here. Max 22")
                                                             : TR("ride.unavailable", "Unavailable", "Ride Pager row: it can't be called now. Max 18");
            DrawText(canvas, marks, { 226, row.y, 140, row.h }, Fitted(badge, marks, 140));
            if (Registered(r))
            {
                badge.color = UI::Rgb(170, 70, 0);
                DrawText(canvas, "+", { 370, row.y, 18, row.h }, badge);
            }
        }
        canvas.Group(0);
        DrawScreenPrompts(canvas, Area(), { { Button::B, TR("prompt.back", "Back", "Button hint beside B: go back. Max 10") } },
            { { Button::A, m_busy ? TR("ride.please_wait", "Please wait", "Ride Pager, button hint beside A while it is called. Max 16") : m_state.current == m_state.ids[m_state.cursor] ? TR("ride.get_down", "Get down", "Ride Pager, button hint beside A: get off the Pokémon. Max 12")
                                                       : TR("ride.ride", "Ride", "Ride Pager, button hint beside A: call it and ride. Max 12") } });
    }

    UI::Rect RidePagerScreen::Area() const
    {
        if (Styled()) return Screens::RideBox();
        return UI::Record::HostActive() ? UI::Rect{ 216, 4, 180, 232 } : UI::Rect{ 4, 0, 392, 240 };
    }
}
