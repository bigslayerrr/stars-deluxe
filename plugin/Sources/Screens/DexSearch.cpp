#include "Screens/Dialogue.hpp"

#include <algorithm>
#include <cctype>
#include <vector>
#include <string>

#include "Buttons.hpp"
#include "Cursor.hpp"
#include "Lang.hpp"
#include "Panel.hpp"
#include "Scene.hpp"
#include "Screens/DexStyled.hpp"
#include "Screens/DrawnTaps.hpp"
#include "Screens/NativeScreen.hpp"
#include "UI/Assets.hpp"
#include "UI/Design.hpp"
#include "UI/Device.hpp"
#include "UI/Layer.hpp"
#include "UI/Layout.hpp"
#include "UI/Record.hpp"
#include "UI/StyleD.hpp"
#include "UI/Theme.hpp"
#include "Widescreen.hpp"

namespace OneScreen
{
    using namespace CTRPluginFramework;
    namespace T = UI::Theme;

    // Stars Deluxe: the Pokedex search (Y in the list) is a form on the game's bottom screen:
    // Sort, Name, Type 1, Type 2, Color, Shape (and a top row that is unused here), with Reset
    // and Confirm. The host draws it at the right of the top screen, beside the icon grid;
    // the game keeps the input, its cursor and its pickers.
    struct Search
    {
        std::string labels[7], values[7];
        bool usable[7] = {};
        int cursor = -1;
        bool on = false;
        // A picker (A on a row): its title and rows top to bottom; a row's type (0xFF none)
        // when the list is the types (they show as icons, the text is a placeholder).
        bool picker = false;
        u8 type1 = 0xFF, type2 = 0xFF;   // the form's chosen types (see s_chosenType)
        std::string title;
        std::string rows[7];
        u8 rowType[7] = {};
        u8 rowAlpha[7] = {};
        int rowCount = 0, pickCursor = -1;
        // The game's question over the form (B with changes: "Do you want to exit without
        // changing your settings?") and its Yes / No.
        bool ask = false;
        std::string ask1, ask2;
        std::vector<std::string> choices;
        int choice = -1;
        bool operator!=(const Search &o) const
        {
            if (ask != o.ask || ask1 != o.ask1 || ask2 != o.ask2 || choices != o.choices || choice != o.choice) return true;
            if (on != o.on || cursor != o.cursor || picker != o.picker || title != o.title || rowCount != o.rowCount
                || pickCursor != o.pickCursor || type1 != o.type1 || type2 != o.type2) return true;
            for (int i = 0; i < rowCount; i++)
                if (rows[i] != o.rows[i] || rowType[i] != o.rowType[i] || rowAlpha[i] != o.rowAlpha[i]) return true;
            for (int i = 0; i < 7; i++)
                if (labels[i] != o.labels[i] || values[i] != o.values[i] || usable[i] != o.usable[i]) return true;
            return false;
        }
    };
    static Search s_now, s_draw;
    // The types chosen in the pickers ("Type 1", "Type 2"; 0xFF none): the form shows a set
    // type as an icon over a hidden placeholder, so it is remembered from the picker (A on a
    // type row) and cleared by Reset (X) or "—".
    static u8 s_chosenType[2] = { 0xFF, 0xFF };
    static u8 s_pickType = 0xFF;
    static int s_pickSlot = -1;
    // The Shape row: the game shows the chosen shape as a picture with no text, so the HD form read
    // "-" with a shape set (seen on the Thor, 28 Nov). Tracked from its picker: "—" row or not.
    static bool s_shapeSet = false, s_shapePickDash = true, s_shapeWasUp = false;
    static u32 s_shapeA = 0;
    static u32 s_pickA = 0, s_formX = 0;
    static bool s_pickWasUp = false, s_pickDash = false;
    static Mutex s_lock;
    static bool s_dirty = false;
    static bool s_hidden = false;
    static UI::Layer s_layer;
    static constexpr UI::Rect Area = { 212, 20, 184, 216 };

    // --- Alola Edge and Hau'oli Honeycomb (Screens/DexStyled.hpp) ---
    // Under s_lock:
    static DexForm s_form;
    static bool s_formOn = false;
    static u64 s_enterAt = 0, s_cursorAt = 0;   // osGetTime (0: long ago)
    static int s_cursorFrom = -1;
    static bool s_takesTaps = false;
    static std::string s_shapeRow;              // the Shape row's name, from its choice's title

    static float Since(u64 ms, u64 now) { return ms != 0 && now >= ms ? (float)(now - ms) / 1000.f : 100.f; }
    static PartyLook Look(void) { return DexLookFor(GetSettings().uiStyle, UI::Record::HostActive() && UI::Record::HostDrawsSlices()); }

    // "Type 1" as the game's languages have it: Type, Typ, Tipo. The Current look knows only the English.
    static bool TypeRow(const std::string &text, bool styled)
    {
        return text.find("Type") != std::string::npos || (styled && (text.find("Typ") != std::string::npos || text.find("Tipo") != std::string::npos));
    }
    // The Shape choice in every language: nothing on it reads but its "\xE2\x80\x94" row, and it isn't the types.
    static bool ShapeChoice(const std::string &title, const std::vector<DexPickerRow> &rows)
    {
        if (TypeRow(title, true)) return false;
        for (const DexPickerRow &r : rows)
            if (r.shown && !r.text.empty() && r.text != "-" && r.text.find("\xE2\x80\x94") == std::string::npos) return false;
        return true;
    }

    static DexForm FormOf(const Search &s, PartyLook look)
    {
        DexForm f;
        f.look = look;
        f.mode = s.picker ? DexForm::Choice : s.ask ? DexForm::Ask : DexForm::Form;
        if (s.picker)
        {
            f.title = s.title;
            for (int i = 0; i < s.rowCount; i++)
            {
                if (s.rowAlpha[i] < 200) continue;      // half shown: the list goes on
                if (i == s.pickCursor) f.cursor = (int)f.rows.size();
                f.rows.push_back({ "", s.rows[i], s.rowType[i] });
            }
        }
        else if (s.ask)
        {
            f.ask[0] = s.ask1;
            f.ask[1] = s.ask2;
            for (const std::string &c : s.choices) f.rows.push_back({ "", c, 0xFF });
            f.cursor = s.choice;
        }
        else
            for (int i = 0; i < 7; i++)
            {
                if (s.labels[i].empty() || !s.usable[i]) continue;
                const bool type = TypeRow(s.labels[i], true);
                if (i == s.cursor) f.cursor = (int)f.rows.size();
                f.rows.push_back({ s.labels[i], s.values[i].empty() || s.values[i] == "?" ? std::string("\xE2\x80\x94") : s.values[i],
                                   !type ? (u8)0xFF : s.labels[i].find('2') != std::string::npos ? s.type2 : s.type1 });
            }
        return f;
    }

    static bool SameRows(const DexForm &a, const DexForm &b)
    {
        if (a.mode != b.mode || a.rows.size() != b.rows.size()) return false;
        for (size_t i = 0; i < a.rows.size(); i++)
            if (a.rows[i].label != b.rows[i].label || (a.mode != DexForm::Form && (a.rows[i].value != b.rows[i].value || a.rows[i].type != b.rows[i].type))) return false;
        return true;
    }

    static TapSheet s_sheet;                    // the Current look's page as drawn (under s_lock); a row by its place in FormOf's rows

    static DexTap TapAt(const DexForm &f, int x, int y)
    {
        if (f.look != PartyLook::Current) return DexFormHitTest(f, x, y);
        s_lock.Lock();
        const TapSheet sheet = s_sheet;
        s_lock.Unlock();
        DexTap t;
        T::Button b;
        const int row = T::HitRow(sheet.rows, x, y);
        if (T::HitPrompt(sheet.hints, x, y, b)) { t.kind = DexTap::Key; t.index = (int)DrawnTaps::KeyOf(b); }
        else if (row >= 0 && row < (int)f.rows.size()) { t.kind = DexTap::Row; t.index = row; }
        return t;
    }

    // A tap on a row walks the game's cursor there (Up / Down), one on the chosen row is A; a chip is its
    // key. The row is kept by what it says: the game's list scrolls under its cursor.
    static void Taps(const DexForm &f, bool on)
    {
        static bool s_was = false;
        static DexForm::Row s_row;
        static bool s_walks = false;
        static DexForm::Mode s_mode = DexForm::Form;
        static u32 s_frame = 0, s_next = 0, s_presses = 0;
        static TapGuard s_guard;
        s_frame++;
        const bool take = on && UI::Record::HostTapsOnPicture() && GetPanelMode() == PanelMode::Off;
        if (take || s_takesTaps) CursorHideTouch(1u << 27, take);   // 16384 is the sell card's (ShopScreen.cpp)
        s_takesTaps = take;
        u32 tx = 0, ty = 0;
        const bool touching = take && CaptureRealTouch(tx, ty), began = touching && !s_was;
        s_was = touching;
        if (!take || f.mode != s_mode) s_walks = false;
        s_mode = f.mode;
        if (!take) { s_guard.Forget(); return; }
        // The second half of a double tap is not for what has just come up.
        const bool settled = s_guard.Settled(TapGuard::Of(f.title + f.ask[0] + f.ask[1], (u32)f.mode), (u32)osGetTime());
        if (began && settled)
        {
            float x = 0.f, y = 0.f;
            TouchToLayer(tx, ty, x, y);
            const DexTap t = TapAt(f, (int)x, (int)y);
            if (t.kind != DexTap::None) s_walks = false;
            if (t.kind == DexTap::Key) ButtonsPress((u32)t.index, 3);
            else if (t.kind == DexTap::Row && t.index == f.cursor) ButtonsPress(DexKeyA, 3);
            else if (t.kind == DexTap::Row)
            {
                s_row = f.rows[t.index];
                s_walks = true;
                s_presses = 0;
            }
        }
        if (!s_walks || s_frame < s_next || f.cursor < 0) return;
        int at = -1;
        for (size_t i = 0; i < f.rows.size(); i++)
            if (f.rows[i].label == s_row.label && f.rows[i].value == s_row.value && f.rows[i].type == s_row.type) at = (int)i;
        if (at < 0 || at == f.cursor || ++s_presses > 12)
        {
            s_walks = false;
            return;
        }
        ButtonsPress(at > f.cursor ? DexKeyDown : DexKeyUp, 3);
        s_next = s_frame + 8;
    }

    static void StyledUpdate(const Search &s, PartyLook look)
    {
        static const u32 Gap = 20;              // frames between the form and a choice of its own: no new entrance
        static u32 s_frame = 0, s_lastOn = 0, s_drawn = 0;
        s_frame++;
        const bool on = s.on && look != PartyLook::Current;
        if (!on && !s_formOn) return;
        const DexForm now = on ? FormOf(s, look) : s_form;
        const u32 drawn = UI::Design::FontEpoch() * 31u + (u32)UI::StyleD::CurrentMotion();
        if (on != s_formOn || !(now == s_form) || drawn != s_drawn)
        {
            const u64 at = osGetTime();
            s_lock.Lock();
            if (on && !s_formOn && (s_lastOn == 0 || s_frame - s_lastOn > Gap))
            {
                s_enterAt = at;
                s_cursorAt = 0;
                s_cursorFrom = -1;
            }
            else if (on && now.cursor != s_form.cursor)
            {
                const bool stands = s_formOn && SameRows(s_form, now) && now.cursor >= 0;
                s_cursorFrom = stands ? s_form.cursor : -1;
                s_cursorAt = stands ? at : 0;
            }
            s_form = now;
            s_formOn = on;
            s_dirty = true;
            s_lock.Unlock();
            s_drawn = drawn;
        }
        if (on) s_lastOn = s_frame;
    }

    bool DexSearchTakesTaps(void) { return s_takesTaps; }

    void DexSearchUpdate(const std::string &scene)
    {
        const PartyLook look = Look();
        const bool styled = look != PartyLook::Current;
        Search now;
        const bool host = UI::Record::HostActive() && scene == SceneDex;
        if (host)
            now.on = DexSearchRows(now.labels, now.values, now.usable, now.cursor);
        std::string title;
        std::vector<DexPickerRow> rows;
        int pickCursor = -1;
        // The Shape picker's options are pictures with no text (only its "—" row reads): drawn
        // as rows they came out blank. It stays the game's own picker.
        const bool picker = host && !now.on && DexPicker(title, rows, pickCursor);
        const bool shapeUp = picker && (title.find("Shape") != std::string::npos || (styled && ShapeChoice(title, rows)));
        if (shapeUp)
        {
            s_shapeRow = title;
            if (!s_shapeWasUp)
                s_shapeA = ButtonsAPresses();
            // Frozen once A is pressed (the picker stays a frame or two while it closes).
            if (ButtonsAPresses() == s_shapeA && pickCursor >= 0 && pickCursor < (int)rows.size())
                s_shapePickDash = rows[pickCursor].text.find("\xE2\x80\x94") != std::string::npos
                                  || rows[pickCursor].text == "-";
        }
        else if (s_shapeWasUp && ButtonsAPresses() != s_shapeA)
            s_shapeSet = !s_shapePickDash;
        s_shapeWasUp = shapeUp;
        if (picker && !shapeUp)
        {
            // Type lists ("—" then the 18 types in the game's order) show icons: a row's entry
            // from its place, the scroll slider giving the first full row (106 at the top,
            // -106 at the bottom; 14 steps over 19 entries, 5 rows in full view).
            const bool types = TypeRow(title, styled);
            const int top = (int)((106.f - DexPickerSlider()) / (212.f / 14.f) + .5f);
            bool any = false;
            now.picker = true;
            now.title = title;
            now.pickCursor = pickCursor;
            for (const DexPickerRow &row : rows)
            {
                if (now.rowCount >= 7) break;
                const int i = now.rowCount++;
                now.rowAlpha[i] = row.alpha;
                now.rowType[i] = 0xFF;
                const int entry = top + (int)((93.f - row.y) / 42.f + (row.y <= 93.f ? .5f : -.5f));
                if (row.shown)
                    now.rows[i] = row.text;
                else if (types && entry >= 1 && entry <= 18)
                {
                    now.rowType[i] = (u8)(entry - 1);
                    now.rows[i] = UI::AssetTypeName((u8)(entry - 1));
                }
                any = any || !now.rows[i].empty();
            }
            now.on = any;
            if (!any)
                now.picker = false;
        }
        if (!now.on)
            now = Search();
        if (now.on && !now.picker && CommandQuestion(now.ask1, now.ask2, now.choices, now.choice))
            now.ask = true;
        else
            now.ask1.clear(), now.ask2.clear(), now.choices.clear(), now.choice = -1;
        // A picker closing with A: its row under the cursor is the new value.
        if (now.picker)
        {
            if (!s_pickWasUp)
                s_pickA = ButtonsAPresses();
            // Frozen once A is pressed: the picker stays up a frame or two while it closes,
            // without its cursor.
            if (ButtonsAPresses() == s_pickA && now.pickCursor >= 0)
            {
                s_pickSlot = now.title.find("2") != std::string::npos ? 1 : TypeRow(now.title, styled) ? 0 : -1;
                s_pickType = now.rowType[now.pickCursor];
                s_pickDash = now.rowType[now.pickCursor] == 0xFF;
            }
        }
        else if (s_pickWasUp && ButtonsAPresses() != s_pickA && s_pickSlot >= 0)
            s_chosenType[s_pickSlot] = s_pickDash ? (u8)0xFF : s_pickType;
        s_pickWasUp = now.picker;
        if (now.on && !now.picker)
        {
            if (ButtonsXPresses() != s_formX)
            {
                s_chosenType[0] = s_chosenType[1] = 0xFF;   // Reset
                s_shapeSet = false;
            }
        }
        s_formX = ButtonsXPresses();
        if (!host || scene != SceneDex)
        {
            s_chosenType[0] = s_chosenType[1] = 0xFF;
            s_shapeSet = false;
        }
        // Shape set: the row says so (the game's own row has only a picture).
        for (int i = 0; i < 7 && s_shapeSet; i++)
            if (now.labels[i] == "Shape")
                now.values[i] = TR("dex.set", "Set", "Pokédex search, Shape row: a shape is chosen (its picture isn't shown). Max 10");
        for (int i = 0; i < 7 && s_shapeSet && styled; i++)
            if (!now.labels[i].empty() && now.labels[i] == s_shapeRow)
                now.values[i] = TR("dex.set", "Set", "Pok\xC3\xA9" "dex search, Shape row: a shape is chosen (its picture isn't shown). Max 10");
        now.type1 = s_chosenType[0];
        now.type2 = s_chosenType[1];
        StyledUpdate(now, look);
        if (now.on || s_takesTaps) Taps(FormOf(now, look), now.on);
        if (now != s_now)
        {
            s_lock.Lock();
            s_draw = s_now = now;
            s_dirty = true;
            s_lock.Unlock();
        }
        if (now.on != s_hidden)
        {
            SetDexSearchHidden(now.on);
            s_hidden = now.on;
        }
    }

    bool DexSearchShown(void) { return s_now.on; }
    std::string DexSearchDebug(void)
    {
        return Utils::Format("chosen %u %u, pick slot %d type %u dash %d, A %lu/%lu, was up %d", s_chosenType[0], s_chosenType[1],
                             s_pickSlot, s_pickType, (int)s_pickDash, ButtonsAPresses(), s_pickA, (int)s_pickWasUp);
    }

    static std::string SearchTitle(void) { return T::Upper(TR("dex.search", "Search", "Pokédex: the search, as a title and beside Y. Max 14")); }
    static std::string ChooseWord(void) { return TR("prompt.choose", "Choose", "Button hint beside A: choose this. Max 10"); }
    static std::string BackWord(void) { return TR("prompt.back", "Back", "Button hint beside B: go back. Max 10"); }

    // One line of button prompts from `x`, no further than the panel's edge.
    static void Prompts(UI::Canvas &canvas, s32 x, s32 y, const T::PromptLabels &prompts)
    {
        const std::vector<s32> widths = T::PromptWidths(prompts, Area.Right() - 8 - x - 6 * ((s32)prompts.size() - 1));
        for (size_t i = 0; i < prompts.size(); i++)
            x += T::DrawButtonPrompt(canvas, x, y, prompts[i].first, prompts[i].second, T::TextSize::Body, widths[i]) + 6;
    }

    static void DrawPicker(UI::Canvas &canvas, const Search &s)
    {
        T::DrawSurface(canvas, Area, 14);
        T::TextStyle head;
        head.size = T::TextSize::Small;
        head.color = UI::Rgb(0xA8, 0xB6, 0xCC);
        const std::string title = T::Upper(s.title);
        T::DrawText(canvas, title, UI::Rect{ Area.x + 12, Area.y + 6, 160, 16 }, head);
        // The game's rows, 42 px apart on its screen: here 26 px; the half-shown top and
        // bottom rows (the list scrolling) are left out.
        s32 y = Area.y + 26;
        int row = 0;
        const s32 x = Area.x + 8, w = Area.w - 16;
        for (int i = 0; i < s.rowCount; i++)
        {
            if (s.rowAlpha[i] < 200)
                continue;
            const UI::Rect r = { x, y, w, 24 };
            T::AddRowHit(r, row++);
            canvas.FillRoundRect(r, 9, T::SurfaceRaised);
            canvas.StrokeRoundRect(r, 9, T::SurfaceEdge, 1);
            if (i == s.pickCursor)
            {
                canvas.Tag(599, 110);
                canvas.StrokeRoundRect(UI::Inset(r, -1), 10, T::SunGold, 2);
            }
            if (s.rowType[i] != 0xFF)
                T::DrawTypePlate(canvas, UI::Rect{ r.x + (r.w - 72) / 2, r.y + 4, 72, 16 }, s.rowType[i], s.rows[i]);
            else
            {
                T::TextStyle text;
                text.size = T::TextSize::Small;
                text.align = UI::Align::Center;
                text.color = T::WindowText;
                T::DrawText(canvas, s.rows[i], UI::Rect{ r.x + 6, r.y + 4, r.w - 12, 16 }, text);
            }
            y += 28;
        }
        const s32 py = Area.Bottom() - 6 - T::PromptHeight;
        const s32 px = Area.x + 10;
        Prompts(canvas, px, py, { { T::Button::A, ChooseWord() }, { T::Button::B, BackWord() } });
    }

    // The game's question (it hid the form behind its own box): the two lines, then its
    // choices as rows with the cursor.
    static void DrawQuestion(UI::Canvas &canvas, const Search &s)
    {
        T::DrawSurface(canvas, Area, 14);
        T::TextStyle head;
        head.size = T::TextSize::Small;
        head.color = UI::Rgb(0xA8, 0xB6, 0xCC);
        T::DrawText(canvas, SearchTitle(), UI::Rect{ Area.x + 12, Area.y + 6, 120, 16 }, T::Fitted(head, SearchTitle(), 120));
        T::TextStyle text;
        text.size = T::TextSize::Small;
        text.color = T::WindowText;
        const UI::Rect line = { Area.x + 12, Area.y + 30, Area.w - 24, 16 };
        text.fit = T::MeasureText(s.ask1, text.size) > line.w;
        T::DrawText(canvas, s.ask1, line, text);
        text.fit = T::MeasureText(s.ask2, text.size) > line.w;
        T::DrawText(canvas, s.ask2, UI::Rect{ line.x, line.y + 18, line.w, 16 }, text);
        s32 y = Area.y + 82;
        const s32 x = Area.x + 8, w = Area.w - 16;
        for (size_t i = 0; i < s.choices.size(); i++)
        {
            const UI::Rect r = { x, y, w, 24 };
            T::AddRowHit(r, (int)i);
            canvas.FillRoundRect(r, 9, T::SurfaceRaised);
            canvas.StrokeRoundRect(r, 9, T::SurfaceEdge, 1);
            if ((int)i == s.choice)
            {
                canvas.Tag(597, 110);
                canvas.StrokeRoundRect(UI::Inset(r, -1), 10, T::SunGold, 2);
            }
            T::TextStyle t = text;
            t.fit = false;
            t.align = UI::Align::Center;
            T::DrawText(canvas, s.choices[i], UI::Rect{ r.x + 6, r.y + 4, r.w - 12, 16 }, t);
            y += 28;
        }
        const s32 py = Area.Bottom() - 6 - T::PromptHeight;
        Prompts(canvas, Area.x + 10, py, { { T::Button::A, ChooseWord() } });
    }

    static void Draw(UI::Canvas &canvas, const Search &s)
    {
        if (s.picker)
        {
            DrawPicker(canvas, s);
            return;
        }
        if (s.ask)
        {
            DrawQuestion(canvas, s);
            return;
        }
        T::DrawSurface(canvas, Area, 14);
        T::TextStyle head;
        head.size = T::TextSize::Small;
        head.color = UI::Rgb(0xA8, 0xB6, 0xCC);
        T::DrawText(canvas, SearchTitle(), UI::Rect{ Area.x + 12, Area.y + 6, 120, 16 }, T::Fitted(head, SearchTitle(), 120));
        s32 y = Area.y + 24;
        const s32 rowH = 22, pitch = 24, x = Area.x + 8, w = Area.w - 16;
        int row = 0;
        for (int i = 0; i < 7; i++)
        {
            // A faded row is one the game doesn't show: the unused top row ("??????"), or the one
            // just past the end of its five visible rows, faded as a preview (it read as a
            // greyed-out option: Shape, then Name). Every option of the form can be used.
            if (s.labels[i].empty() || !s.usable[i])
                continue;
            const UI::Rect r = { x, y, w, rowH };
            T::AddRowHit(r, row++);
            canvas.Group((u16)(80 + i));     // the rows come in one after another
            canvas.FillRoundRect(r, 9, T::SurfaceRaised);
            canvas.StrokeRoundRect(r, 9, T::SurfaceEdge, 1);
            if (i == s.cursor)
            {
                canvas.Tag(596, 110);        // the gold frame glides to the next row
                canvas.StrokeRoundRect(UI::Inset(r, -1), 10, T::SunGold, 2);
            }
            T::TextStyle label;
            label.size = T::TextSize::Small;
            label.color = s.usable[i] ? UI::Rgb(0xB8, 0xC4, 0xD6) : UI::Rgb(0x6A, 0x78, 0x8C);
            T::DrawText(canvas, s.labels[i], UI::Rect{ r.x + 10, r.y + 3, 70, 16 }, label);
            T::TextStyle value = label;
            value.color = s.usable[i] ? T::WindowText : UI::Rgb(0x6A, 0x78, 0x8C);
            value.align = UI::Align::Right;
            const u8 type = s.labels[i] == "Type 1" ? s.type1 : s.labels[i] == "Type 2" ? s.type2 : (u8)0xFF;
            if (type != 0xFF)
                T::DrawTypePlate(canvas, UI::Rect{ r.Right() - 10 - 64, r.y + 4, 64, 14 }, type, UI::AssetTypeName(type));
            else
            {
                const std::string v = s.values[i].empty() || s.values[i] == "?" ? std::string("-") : s.values[i];
                // From just after the label ("Sort" is short), so "Heaviest->Lightest" fits whole;
                // shrunk only if it still doesn't.
                const s32 x = r.x + 10 + std::min<s32>(64, T::MeasureText(s.labels[i], label.size)) + 10;
                const UI::Rect box = { x, r.y + 3, r.Right() - 10 - x, 16 };
                value.fit = T::MeasureText(v, value.size) > box.w;
                T::DrawText(canvas, v, box, value);
            }
            y += pitch;
        }
        canvas.Group(0);
        // Two prompt lines: the three do not fit the panel's width on one.
        const s32 py = Area.Bottom() - 6 - 2 * T::PromptHeight - 2;
        const s32 px = Area.x + 10;
        Prompts(canvas, px, py, { { T::Button::A, TR("dex.change", "Change", "Pokédex search: button hint beside A. Max 10") },
                                  { T::Button::X, TR("dex.reset", "Reset", "Pokédex search: button hint beside X, clears the form. Max 14") } });
        Prompts(canvas, px, py + T::PromptHeight + 2, { { T::Button::Y, TR("dex.search", "Search", "Pokédex: the search, as a title and beside Y. Max 14") },
                                                        { T::Button::B, BackWord() } });
    }

    bool DexSearchOnScreen(const Screen &screen)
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
            if (s_formOn)
            {
                const u64 now = osGetTime();
                DexClock clock;
                clock.still = UI::StyleD::CurrentMotion() != UI::Entrance::Motion::Full;
                clock.shown = Since(s_enterAt, now);
                clock.cursor = Since(s_cursorAt, now);
                clock.from = s_cursorFrom;
                const bool moving = DexFormMoving(s_form, clock);
                const UI::Surface fb = SurfaceFromScreen(screen);
                bool fresh = s_dirty || moving || s_moving;
                if (!s_styled || !s_layer.Matches(fb))
                {
                    s_layer.Setup(fb, UI::Rect{ 0, 0, 359, 240 }, 0, nullptr, 0);   // 359: the Pokemon behind stay bright (Pokedex.cpp)
                    s_styled = fresh = true;
                }
                if (fresh)
                {
                    UI::Canvas canvas = s_layer.Begin();
                    if (canvas.Recording())
                        DrawDexForm(canvas, s_form, clock);
                }
                s_moving = moving;
                s_layer.Present(fb);
            }
            else if (!s_draw.on)
            {
                s_layer.Hide();
                s_sheet.Clear();
            }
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
                    const TapSheet::Pen pen(s_sheet);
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
