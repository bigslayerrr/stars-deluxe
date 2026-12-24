#include "Screens/Dialogue.hpp"
#include "Lang.hpp"

#include <algorithm>
#include <array>
#include <vector>

#include "ActionQueue.hpp"
#include "Screens/DexStyled.hpp"
#include "Screens/Pokedex.hpp"
#include "UI/Design.hpp"
#include "UI/Device.hpp"
#include "UI/Layer.hpp"
#include "UI/Record.hpp"
#include "UI/StyleD.hpp"
#include "UI/Theme.hpp"
#include "Widescreen.hpp"

namespace OneScreen
{
    using namespace CTRPluginFramework;
    namespace T = UI::Theme;

    // Stars Deluxe: a Pokedex entry's text (category, height, weight, description) is on the
    // game's bottom screen, which the player does not see. The host shows it in a card on the
    // right of the top screen, beside the game's 3D model.
    struct Entry { std::string category, height, weight, description; bool on = false; };
    static Entry s_now, s_draw;
    static Mutex s_lock;
    static bool s_dirty = false;
    static UI::Layer s_layer;
    // The right column: category / height / weight in the top corner, the entry text in the
    // bottom corner (one card down the side crowded wide models: Mankey's fist, Zubat's wing).
    static constexpr UI::Rect Area = { 262, 4, 134, 232 };

    // --- Alola Edge and Hau'oli Honeycomb (Screens/DexStyled.hpp) ---
    // Under s_lock:
    static DexCards s_cards;
    static bool s_cardsOn = false;
    static u64 s_enterAt = 0, s_infoAt = 0;     // osGetTime (0: long ago)

    static float Since(u64 ms, u64 now) { return ms != 0 && now >= ms ? (float)(now - ms) / 1000.f : 100.f; }

    // The cards of the entry that is up; they come in once per page. False: the look is Current.
    static bool StyledUpdate(bool page)
    {
        static const int Gap = 12;              // frames the game's text may be away while it goes to another entry
        static u32 s_drawn = 0;
        static int s_away = 0;
        const PartyLook look = DexLookFor(GetSettings().uiStyle, UI::Record::HostActive() && UI::Record::HostDrawsSlices());
        if (look == PartyLook::Current && !s_cardsOn) return false;
        DexCards now = s_cards;
        bool on = false;
        if (page && look != PartyLook::Current)
        {
            Entry text;
            text.on = DexEntryText(text.category, text.height, text.weight, text.description);
            s_away = text.on ? 0 : s_away + 1;
            on = text.on || (s_cardsOn && s_away <= Gap);
            if (text.on) now.category = text.category, now.height = text.height, now.weight = text.weight, now.text = text.description;
            now.hidden = PokedexInfoHidden();
        }
        static bool s_came = false;             // on this page
        if (!page) s_came = false;
        now.look = look;
        const u32 drawn = UI::Design::FontEpoch() * 31u + (u32)UI::StyleD::CurrentMotion();
        const DexCards &was = s_cards;
        if (on != s_cardsOn || drawn != s_drawn || now.look != was.look || now.hidden != was.hidden || now.category != was.category
            || now.height != was.height || now.weight != was.weight || now.text != was.text)
        {
            const u64 at = osGetTime();
            s_lock.Lock();
            if (on && !s_came)
            {
                s_enterAt = at;
                s_infoAt = 0;
            }
            else if (on && now.hidden != was.hidden) s_infoAt = at;
            s_came = s_came || on;
            s_cards = now;
            s_cardsOn = on;
            s_dirty = true;
            s_lock.Unlock();
            s_drawn = drawn;
        }
        return look != PartyLook::Current;
    }

    void DexEntryUpdate(const std::string &scene)
    {
        if (StyledUpdate(UI::Record::HostActive() && scene == SceneDex && PokedexEntryShown()))
        {
            if (s_now.on)
            {
                s_lock.Lock();
                s_draw = s_now = Entry();
                s_lock.Unlock();
            }
            return;
        }
        Entry now;
        if (UI::Record::HostActive() && scene == SceneDex && PokedexEntryShown() && !PokedexInfoHidden())
            now.on = DexEntryText(now.category, now.height, now.weight, now.description);
        if (!now.on) now = Entry();
        if (now.on != s_now.on || now.category != s_now.category || now.height != s_now.height
            || now.weight != s_now.weight || now.description != s_now.description)
        {
            s_lock.Lock();
            s_draw = s_now = now;
            s_dirty = true;
            s_lock.Unlock();
        }
    }

    static void Draw(UI::Canvas &canvas, const Entry &e)
    {
        const s32 x = Area.x + 10, w = Area.w - 20;
        // Top corner: category, height, weight.
        const UI::Rect top = { Area.x, Area.y, Area.w, 58 };
        T::DrawSolidSurface(canvas, top, 12);
        T::TextStyle cat;
        cat.size = T::TextSize::Small;
        cat.color = T::SunGold;
        cat.fit = true;
        T::DrawText(canvas, e.category, UI::Rect{ x, top.y + 5, w, 16 }, cat);
        T::TextStyle label;
        label.size = T::TextSize::Small;
        label.color = UI::Rgb(0xA8, 0xB6, 0xCC);
        T::TextStyle value = label;
        value.color = T::WindowText;
        value.align = UI::Align::Right;
        const std::string height = TR("dex.height", "Height", "Info row label. Max 10"), weight = TR("dex.weight", "Weight", "Info row label. Max 10");
        T::DrawText(canvas, height, UI::Rect{ x, top.y + 22, 60, 16 }, T::Fitted(label, height, 60));
        T::DrawText(canvas, e.height, UI::Rect{ x + 44, top.y + 22, w - 44, 16 }, value);
        T::DrawText(canvas, weight, UI::Rect{ x, top.y + 38, 60, 16 }, T::Fitted(label, weight, 60));
        T::DrawText(canvas, e.weight, UI::Rect{ x + 44, top.y + 38, w - 44, 16 }, value);

        // Bottom corner: the entry text, or a note while the Pokémon is only seen (the game's
        // category is "?????" then).
        // Wrapped to 88% of the width: the HD font runs ~10% wider than the measure ("...long, long"
        // ran past the card's edge).
        std::vector<std::string> lines = T::WrapText(e.description, w * 88 / 100, T::TextSize::Small, 16);
        const bool unknown = lines.empty() && e.category.find('?') != std::string::npos;
        if (unknown)
            lines = T::WrapText(TR("dex.not_caught", "Not caught yet.", "Pokédex entry: instead of the text of one only seen. Max 26"), w * 88 / 100, T::TextSize::Small, 2);
        if (lines.empty())
            return;
        const size_t maxLines = 9;
        if (lines.size() > maxLines)
        {
            lines.resize(maxLines);
            std::string &last = lines.back();
            while (!last.empty() && T::MeasureText(last + "...", T::TextSize::Small) > w)
                last.pop_back();
            last += "...";
        }
        const s32 h = (s32)lines.size() * 15 + 12;
        const UI::Rect body = { Area.x, Area.Bottom() - h, Area.w, h };
        T::DrawSolidSurface(canvas, body, 12);
        T::TextStyle text = label;
        text.color = unknown ? UI::Rgb(0x8A, 0x9B, 0xB4) : T::WindowText;
        for (size_t i = 0; i < lines.size(); i++)
            T::DrawText(canvas, lines[i], UI::Rect{ x, body.y + 5 + (s32)i * 15, w, 16 }, text);
    }

    bool DexEntryOnScreen(const Screen &screen)
    {
        if (!screen.IsTop)
            return false;
        if (!UI::Record::HostActive())
        {
            s_layer.Hide();
            return false;
        }
        if (!s_lock.TryLock())
        {
            static bool s_styled = false, s_moving = false;
            DexClock clock;
            if (s_cardsOn)
            {
                const u64 now = osGetTime();
                clock.still = UI::StyleD::CurrentMotion() != UI::Entrance::Motion::Full;
                clock.shown = Since(s_enterAt, now);
                clock.info = Since(s_infoAt, now);
            }
            const bool moving = s_cardsOn && DexCardsMoving(s_cards, clock);
            if (s_cardsOn && (!s_cards.hidden || moving))
            {
                const UI::Surface fb = SurfaceFromScreen(screen);
                bool fresh = s_dirty || moving || s_moving;
                if (!s_styled || !s_layer.Matches(fb))
                {
                    s_layer.Setup(fb, UI::Rect{ 0, 0, 359, 240 }, 0, nullptr, 0);   // 359: the model stays bright (Pokedex.cpp)
                    s_styled = fresh = true;
                }
                if (fresh)
                {
                    UI::Canvas canvas = s_layer.Begin();
                    if (canvas.Recording())
                        DrawDexCards(canvas, s_cards, clock);
                }
                s_moving = moving;
                s_layer.Present(fb);
            }
            else if (!s_draw.on)
                s_layer.Hide();
            else
            {
                const UI::Surface fb = SurfaceFromScreen(screen);
                bool fresh = s_dirty;
                if (s_styled || !s_layer.Matches(fb))
                {
                    s_styled = false;
                    s_layer.Setup(fb, Area, 0, nullptr, 0);
                    fresh = true;
                }
                if (fresh)
                {
                    UI::Canvas canvas = s_layer.Begin();
                    if (canvas.Recording())
                        Draw(canvas, s_draw);
                }
                s_layer.Present(fb);
            }
            s_dirty = false;
            s_lock.Unlock();
        }
        return false;
    }
}
