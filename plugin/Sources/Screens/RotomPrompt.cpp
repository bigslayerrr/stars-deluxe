#include "SceneStack.hpp"
#include "Screens/RotomPrompt.hpp"
#include "Screens/SubScreens.hpp"
#include "Widescreen.hpp"
#include "Screens/Notice.hpp"

#include <algorithm>
#include <cstring>
#include <new>

#include <CTRPluginFramework.hpp>

#include "Actions.hpp"
#include "AutoPanel.hpp"
#include "Buttons.hpp"
#include "Cursor.hpp"
#include "Panel.hpp"
#include "Scene.hpp"
#include "Screens/Map.hpp"
#include "Screens/RotomPromptView.hpp"
#include "Screens/RotomStyled.hpp"
#include "Screens/Dialogue.hpp"
#include "Lang.hpp"
#include "Settings.hpp"
#include "UI/Design.hpp"
#include "UI/Record.hpp"
#include "UI/Device.hpp"
#include "UI/SpeakerColors.hpp"
#include "UI/Assets.hpp"
#include "UI/GameAssets.hpp"
#include "UI/Layer.hpp"
#include "UI/Theme.hpp"
#include "UI/ScreenBuffer.hpp"

namespace OneScreen
{
    using namespace CTRPluginFramework;

    // USUM v1.2. Found and checked as described in docs/ROTOM-FIELD.md.
    // Rotom's applet: a FieldMenu CRO object on the scene manager's stack.
    static const u32 ManagerSlots = SceneStackSlots;
    static const u32 VtRotomApplet = 0x18284;       // FieldMenu-relative
    static const u32 RotomTable = 0x164DC;          // FieldMenu-relative: chat table, 0x9A x 16 bytes
    static const u32 PowerTable = 0x1645C;          // FieldMenu-relative: Roto Loto powers, 11 x 8 bytes
    static const u32 PowerEntries = 11, PowerEntryBytes = 8, PowerDescription = 4;
    static const u16 FirstQuestion = 961;           // entry 0's question, checked once per module
    static const u32 AppletMyStatus = 0xA0;         // Savedata::MyStatus
    static const u32 AppletMsgData = 0xC4;          // message file 89, full load
    static const u32 AppletAnswers = 0xC8;          // 2 answers up, 1 picked, 0 none
    static const u32 AppletAnimation = 0xF0;        // 0x5C: Rotom wants to talk
    static const u32 AppletEntry = 0xF8;            // chat table entry, 0 none
    static const u32 AppletLoto = 0x100;            // u8 Roto Loto state
    static const u32 AppletPower = 0x104;           // Roto Loto power table entry
    // Its Roto Loto part: +4 the save's Rotom block. Byte +0x2E bit 0 or 1 there: a Roto Loto is
    // waiting (what the game itself asks at a tap on an eye, FieldMenu 0x7F7D1C -> 0x45D434 / 0x45D4C8).
    static const u32 AppletLotoPart = 0xE8, LotoPartSave = 4;
    static const u32 VtRotomSave = 0x64F510, RotomSaveFlags = 0x2E;
    static const u32 ReadyAnimation = 0x5C;
    static const u32 VtMyStatus = 0x64F460;
    static const u32 MyStatusName = 0x40;           // 13 UTF-16 units
    static const u32 VtMsgData = 0x64B104;
    static const u32 RotomLines = 1488;
    // Roto Loto's lines in file 89 (docs/ROTOM-FIELD.md).
    static const u16 LotoIntroLine = 1470, LotoResultLine = 1469;

    // Keys the prompt takes from the game while a box shows. The circle pad
    // and B stay with the game, so the player can keep walking (and run).
    static const u32 TalkKey = Key::DPadUp;
    static const char *const TalkKeyName = "Up";
    static const u32 ChoiceKeys = Key::A | Key::DPadUp | Key::DPadDown | Key::DPadLeft | Key::DPadRight;
    static const u32 LotoKeys = Key::A;
    // Rotom's reply shows this long after an answer.
    static const u32 ReplyFrames = 300;
    // After an answer's (or a Roto Loto) tap, wait this long for the applet to move on.
    static const u32 AnswerWait = 60;
    // Look for the applet this often while it isn't found.
    static const u32 ScanEvery = 15;

    // --- Shared with the OSD callback (game thread) ---
    static volatile bool s_shown = false;
    static RotomView     s_views[2];
    static volatile u32  s_viewSlot = 0;
    static volatile u32  s_viewVersion = 0;
    // The boxes borrow UI::ScreenBuffer. The badge has its own small buffer:
    // it shows on the field next to other screens (over the map).
    static const char *const Owner = "rotom";
    static u8            s_badgePixels[RotomBadge.w * RotomBadge.h * 4];

    // --- Plugin thread ---
    static bool s_enabled = true;
    static u32  s_frames = 0;
    static u32  s_applet = 0;               // the applet object, 0 if not found
    static u32  s_module = 0;               // its FieldMenu module
    static bool s_tableOk = false;          // the chat table checked out for s_module
    static u32  s_lastScan = 0;
    static RotomReading s_reading;
    static RotomView s_view;                // what is shown (published to the OSD)
    static int  s_entry = -1;               // the chat entry the Choice is for
    static RotomEntry s_entryLines;
    static int  s_picked = -1;              // the answer being / last tapped
    static u32  s_busyUntil = 0;            // answer / Roto Loto tap: wait for the applet until here
    static u32  s_lotoTapped = 0;           // the Roto Loto state the last tap was made in
    static u32  s_replyUntil = 0;
    static u64  s_replyUntilMs = 0;         // Alola Edge and Honeycomb: long enough to read (osGetTime)
    static std::string s_replyText;
    static bool s_talkPending = false;      // the talk tap ran; waiting for what Rotom does
    static u32  s_talkAt = 0;               // frame a talk used up Rotom's ready flag (0: settled)
    static const u32 TalkSettleFrames = 60;
    static u32  s_readySince = 0;           // frame the badge first came up (0: not up)
    static u32 s_fieldFrames = 0;           // frames the field has been up (walking freely)
    static const u32 BadgeSettleFrames = 60;
    static bool s_forcedOff = false;
    static bool s_yield = false;            // the player turned the panel on: stay hidden until the box goes
    static bool s_capturing = false;
    static u32  s_captureMask = 0;
    static bool s_reopenMap = false;        // the map was open when a box came: open it again after
    static std::string s_lastLog;           // the last "rotom: <view>" line, so each view is logged once
    // Up or a click while Rotom isn't ready did nothing at all, with
    // no sign why (Rotom is only ready about every 5 minutes, and never in the first minutes after
    // Continue: docs/ROTOM-FIELD.md:121-124). A short notice says so. "rotom hint on|off".
    static bool s_notReadyHint = true;
    static u32  s_hintAt = 0;               // frame of the last hint (0: none yet)
    static const u32 HintEvery = 150;       // at most one hint per 5 s
    static bool s_inFieldNow = false, s_menuNow = false;
    // A Roto Loto state the plugin doesn't know (not 3, 5-9) left the Loto waiting on
    // the hidden bottom screen with nothing shown and A not taken. With this on, such a state that
    // holds LotoWaitFrames shows a Roto Loto box whose A taps the text box. Off by default (the
    // unknown states were never seen); "rotom lotoany on|off". The log line below is always on.
    static bool s_lotoAny = false;
    static u32  s_lotoSince = 0;            // frame the Roto Loto state last changed
    static u32  s_lotoLogged = 0;           // the unknown state last logged as held (0: none)
    static const u32 LotoWaitFrames = 30, LotoStuckFrames = 300;

    // Alola Edge / Honeycomb (Screens/RotomStyled.cpp).
    static bool Styled(void) { return GetSettings().uiStyle != UiStyle::Current && UI::Record::HostDrawsSlices(); }

    // --- OSD callback ---

    static UI::Layer s_layer;
    static u32 s_drawnVersion = ~0u;
    static UI::Rect s_drawnArea = { 0, 0, 0, 0 };
    static bool s_drawnGameFont = false;    // the game font was loaded when last drawn

    static UI::Layer s_plateLayer, s_talkLayer, s_answerLayer;
    // As last drawn (400 x 240), for taps: the answers, the plate.
    static volatile float s_rowX = 0.f, s_rowY = 0.f, s_rowW = 0.f, s_rowPitch = 0.f;
    static volatile s32 s_plateX = 0, s_plateY = 0, s_plateW = 0, s_plateH = 0;

    static void HideStyled(void)
    {
        s_plateLayer.Hide(); s_talkLayer.Hide(); s_answerLayer.Hide();
        s_rowPitch = 0.f;
        s_plateW = 0;
    }

    // Ready to draw; `fresh` also when its place is another one. False: no layer free.
    static bool Place(UI::Layer &layer, const UI::Surface &fb, const UI::Rect &area, bool &fresh)
    {
        const UI::Rect at = layer.Area();
        if (layer.Matches(fb) && at.x == area.x && at.y == area.y && at.w == area.w && at.h == area.h) return true;
        fresh = true;
        return layer.Setup(fb, area, 0, nullptr, 0);
    }

    static void StyledOnScreen(const Screen &screen, const RotomView &view)
    {
        // Only the size of the buffer matters: recording layers never write to it.
        const UI::Surface fb = SurfaceFromScreen(screen);
        const bool honey = GetSettings().uiStyle == UiStyle::Honeycomb, off = GetSettings().menuMotion == 2;
        // The look, the font or the picture's shape changed in the Stars menu: all of it again.
        static u32 s_look = 0;
        const u32 look = (u32)GetSettings().uiStyle | (UI::Theme::UsingGameFont() ? 8u : 0u) | (u32)GetSettings().rotomStyle << 20
                         | (u32)(UI::Design::PictureLeft() * 8.f + 8000.f) << 4 | (UI::GetGameAssets() != nullptr ? 1u << 23 : 0u);
        static u32 s_version = ~0u;
        const u32 version = s_viewVersion;
        bool fresh = look != s_look || version != s_version;
        const bool relook = look != s_look;
        s_look = look;
        s_version = version;

        if (view.mode == RotomMode::Ready)
        {
            s_talkLayer.Hide(); s_answerLayer.Hide();
            s_rowPitch = 0.f;
            if (!Place(s_plateLayer, fb, Screens::RotomPlateBox(), fresh)) return;
            if (fresh)
            {
                UI::Canvas canvas = s_plateLayer.Begin();
                if (canvas.Recording())
                {
                    Screens::DrawRotomPlate(canvas, view.small, honey);
                    const Screens::Spot spot = Screens::RotomSpot(view.small, honey);
                    DrawRotomSmall(canvas, spot.x, spot.y, spot.w, spot.h);
                }
                const UI::Rect plate = Screens::RotomPlateRect(view.small, honey);
                s_plateX = plate.x; s_plateY = plate.y; s_plateW = plate.w; s_plateH = plate.h;
            }
            s_plateLayer.Present(fb);
            return;
        }
        s_plateLayer.Hide();
        s_plateW = 0;

        // The text box, with Rotom at its corner as in the field's own.
        static Screens::TalkView s_talk;
        static Screens::TalkTyping s_typing;
        static RotomMotion s_motion;
        static std::string s_line;
        static u32 s_seenMs = 0, s_shownMs = 0, s_doneMs = 0;
        static int s_letters = -1, s_bob = 0;
        static s32 s_lift = 0;
        static bool s_blink = false, s_moved = false;
        const u32 now = std::max<u32>(1, (u32)osGetTime());
        const bool anew = now - s_seenMs > 300;     // not drawn for a while: it comes up anew
        s_seenMs = now;
        // Anew, it types anew too: the same line twice (a second Roto Loto's intro) stood there whole.
        if (anew) { s_shownMs = now; s_line.clear(); s_typing = Screens::TalkTyping(); }
        if (fresh)
        {
            Screens::TalkView next = Screens::RotomTalk(view);
            // A step of the Roto Loto without a line of its own (the wheel fading away) leaves the last one up.
            if (view.mode == RotomMode::Loto && next.flow.empty() && !s_line.empty())
            {
                next = s_talk;
                next.choosing = true;       // A does nothing there: no arrow
            }
            s_talk = next;
            s_talk.tag = UI::Theme::SpeakerDefaultFill; s_talk.ink = UI::Theme::SpeakerDefaultText;
            for (const UI::Theme::SpeakerColor &c : UI::Theme::SpeakerColors)
                if (std::strcmp(c.name, "Rotom") == 0) { s_talk.tag = c.fill; s_talk.ink = c.text; }
        }
        // Rotom and its tag move right where the picture's side would cut it, as in the field's box.
        s_talk.rotomIn = RotomIn(Screens::TalkPlate().x);
        std::string line;
        for (const std::string &l : s_talk.flow) line += l;
        if (line.empty() && view.mode != RotomMode::Choice)     // no line, no box: no Rotom without it either
        {
            s_talkLayer.Hide(); s_answerLayer.Hide();
            s_rowPitch = 0.f;
            s_line.clear();
            return;
        }
        const bool said = line != s_line;
        s_line = line;
        s_motion.Step(said, said);
        Screens::TalkClock c;
        c.reduced = GetSettings().reducedMotion;
        if (!off) c.shown = (float)(now - s_shownMs) / 1000.f;
        c.letters = s_typing.Step(line, "", now, off ? 0 : Screens::TalkTyping::PerSecond(UI::Record::TextSpeed()));
        const bool moving = Screens::TalkMoving(s_talk, c);
        if (moving || s_talk.choosing) s_doneMs = now;
        else if (!off && !c.reduced) c.waiting = (float)(now - s_doneMs) / 1000.f;
        const int bob = Screens::TalkBob(c.waiting);
        const s32 lift = off || c.reduced ? 0 : s_motion.lift;
        const bool blink = !off && s_motion.blink;
        bool draw = fresh || moving || s_moved || c.letters != s_letters || bob != s_bob || lift != s_lift || blink != s_blink;
        s_moved = moving; s_letters = c.letters; s_bob = bob; s_lift = lift; s_blink = blink;
        if (!Place(s_talkLayer, fb, Screens::TalkBox(true), draw)) return;
        if (draw)
        {
            UI::Canvas canvas = s_talkLayer.Begin();
            if (canvas.Recording())
            {
                Screens::DrawTalk(canvas, s_talk, honey, c);
                Screens::DrawRotomChip(canvas, view, s_talk);
                const UI::Rect box = Screens::TalkPlate();
                DrawRotomBeside(canvas, box.x + s_talk.rotomIn, box.y, lift, blink);
            }
        }
        s_talkLayer.Present(fb);

        // The answers, as the field's choice list.
        static std::string s_asked;
        static u32 s_askMs = 0, s_moveMs = 0;
        static int s_cursor = 0, s_from = -1;
        static bool s_listMoved = false;
        if (view.mode != RotomMode::Choice)
        {
            s_answerLayer.Hide();
            s_rowPitch = 0.f;
            s_asked.clear();
            return;
        }
        Screens::ChoiceView list;
        list.labels = { view.answer[0], view.answer[1] };
        list.cursor = view.cursor;
        const std::string asked = list.labels[0] + "\n" + list.labels[1];
        if (anew || asked != s_asked) { s_askMs = now; s_from = -1; }
        else if (view.cursor != s_cursor) { s_from = s_cursor; s_moveMs = now; }
        s_asked = asked;
        s_cursor = view.cursor;
        Screens::ChoiceClock clock;
        clock.reduced = c.reduced;
        if (!off)
        {
            clock.shown = (float)(now - s_askMs) / 1000.f;
            clock.moved = (float)(now - s_moveMs) / 1000.f;
            clock.from = s_from;
        }
        const bool sliding = Screens::ChoicesMoving(list, clock);
        bool again = fresh || relook || sliding || s_listMoved;
        s_listMoved = sliding;
        if (!Place(s_answerLayer, fb, Screens::ChoiceBox(false), again)) return;
        if (again)
        {
            UI::Canvas canvas = s_answerLayer.Begin();
            if (canvas.Recording()) Screens::DrawChoices(canvas, list, honey, clock);
            const Screens::ChoiceRows rows = Screens::ChoiceRowsFor(list, honey);
            s_rowX = rows.x; s_rowY = rows.y; s_rowW = rows.w; s_rowPitch = rows.pitch;
        }
        s_answerLayer.Present(fb);
    }

    static bool RotomOnScreen(const Screen &screen)
    {
        if (!screen.IsTop)
            return false;
        const RotomView view = s_views[s_viewSlot];
        const bool badge = view.mode == RotomMode::Ready;
        if (UI::Record::HostActive() && Styled())
        {
            UI::ScreenBuffer::GiveBack(Owner);
            s_layer.Hide();
            // The plate steps aside for the game's bottom screen, as the pill does.
            if (!s_shown || view.mode == RotomMode::None || (badge && GetPanelMode() != PanelMode::Off))
                HideStyled();
            else
            {
                UiInitFont();
                StyledOnScreen(screen, view);
            }
            return false;
        }
        HideStyled();
        if (!s_shown || badge)
            UI::ScreenBuffer::GiveBack(Owner);
        // The "Rotom" pill steps aside while the game's bottom screen is shown (L + R): it sat on
        // the window's top-right corner (seen on the Thor, 28 Nov). Rotom's own boxes still show.
        if (!s_shown || (badge && GetPanelMode() != PanelMode::Off))
        {
            s_layer.Hide();
            return false;
        }
        u8 *pixels = s_badgePixels;
        size_t bytes = sizeof(s_badgePixels);
        if (!badge)
        {
            bool fresh = false;
            pixels = UI::ScreenBuffer::Borrow(Owner, fresh);
            bytes = UI::ScreenBuffer::Bytes;
            if (pixels == nullptr)
            {
                s_layer.Hide();
                return false;
            }
            if (fresh)
                s_drawnArea = UI::Rect{ 0, 0, 0, 0 };
        }
        UiInitFont();
        const UI::Surface fb = SurfaceFromScreen(screen);
        const u32 version = s_viewVersion;
        RotomSetCompact(UI::Record::HostActive());
        UI::Rect area = RotomArea(view);
        // Rotom itself beside the box while it talks (owner, 5 Dec: the random chats are "kinda
        // the whole point"), with the same gentle motion as in the field's dialogue: the layer
        // reaches up and left for it. The HD look only (the native look keeps the game's box).
        const UI::Rect textBox = RotomTextBox(view);
        const bool buddy = !badge && UI::Record::HostActive() && !textBox.Empty();
        static RotomMotion s_motion;
        static std::string s_motionText;
        bool moved = false;
        if (buddy)
        {
            std::string text;
            for (int i = 0; i < view.lines; i++)
                text += view.text[i];
            const bool fresh = text != s_motionText;
            s_motionText = text;
            moved = s_motion.Step(fresh, fresh);
            const s32 left = std::max<s32>(0, textBox.x + 12 - 58), top = textBox.y + 7 - 58 - 8;
            const s32 right = area.Right(), bottom = area.Bottom();
            area.x = std::min(area.x, left);
            area.y = std::min(area.y, top);
            area.w = right - area.x;
            area.h = bottom - area.y;
        }
        else
            s_motionText.clear();
        if (area.Empty())
        {
            s_layer.Hide();
            return false;
        }
        // Also once the game's font and icons have loaded.
        const bool gameFont = UI::Theme::UsingGameFont();
        bool redraw = version != s_drawnVersion || gameFont != s_drawnGameFont || moved;
        // The badge and the boxes have different areas, so a switch between
        // them always sets up again (onto the other buffer).
        if (!s_layer.Matches(fb) || area.x != s_drawnArea.x || area.y != s_drawnArea.y || area.w != s_drawnArea.w
            || area.h != s_drawnArea.h)
        {
            const int radius = badge ? area.h / 2 : RotomRadius;
            if (!s_layer.SetupHiRes(fb, area, radius, UI::RotomSlot, pixels, bytes))
                return false;
            s_drawnArea = area;
            redraw = true;
        }
        if (redraw)
        {
            UI::Canvas canvas = s_layer.Begin();
            DrawRotomPrompt(canvas, view);
            if (buddy)
            {
                canvas.Group(70);
                DrawRotomBeside(canvas, textBox.x, textBox.y, s_motion.lift, s_motion.blink);
                canvas.Group(0);
            }
            s_drawnVersion = version;
            s_drawnGameFont = gameFont;
        }
        return s_layer.Present(fb);
    }

    void StartRotomPrompt(void)
    {
        OSD::Run(RotomOnScreen);
    }

    // --- Plugin thread: reading the applet ---

    static u32 Read32(u32 address)
    {
        u32 v = 0;
        Process::Read32(address, v);
        return v;
    }

    static u16 Read16(u32 address)
    {
        u16 v = 0;
        Process::Read16(address, v);
        return v;
    }

    static u8 Read8(u32 address)
    {
        u8 v = 0;
        Process::Read8(address, v);
        return v;
    }

    static bool Readable(u32 address, u32 size)
    {
        return address != 0 && Process::CheckAddress(address, MEMPERM_READ)
            && Process::CheckAddress(address + size - 1, MEMPERM_READ);
    }

    static void FindApplet(u32 sceneManager, std::vector<std::string> &log)
    {
        s_applet = 0;
        const u32 manager = Read32(sceneManager);
        for (u32 i = 0; manager != 0 && i < ManagerSlots; i++)
        {
            const u32 object = Read32(manager + i * 4);
            if (object == 0)
                break;
            const u32 vtable = Read32(object);
            const u32 module = CroModuleOf(vtable);
            if (module == 0 || vtable != module + VtRotomApplet || CroModuleName(module) != "FieldMenu")
                continue;
            s_applet = object;
            if (module != s_module)
            {
                s_module = module;
                s_tableOk = Read16(module + RotomTable) == FirstQuestion;
                log.push_back(Utils::Format("rotom: applet %08lX, FieldMenu at %08lX, chat table %s", object,
                                            module, s_tableOk ? "ok" : "NOT FOUND"));
            }
            return;
        }
    }

    static RotomReading Read(u32 sceneManager, std::vector<std::string> &log)
    {
        RotomReading r;
        const bool stillThere = s_applet != 0 && s_module != 0 && Read32(s_applet) == s_module + VtRotomApplet;
        if (!stillThere && (s_applet != 0 || s_frames - s_lastScan >= ScanEvery))
        {
            s_lastScan = s_frames;
            FindApplet(sceneManager, log);
        }
        if (s_applet == 0 || !Readable(s_applet, AppletPower + 4))
            return r;
        r.applet = true;
        r.entry = s_tableOk ? RotomEntryIndex(s_module + RotomTable, Read32(s_applet + AppletEntry)) : -1;
        r.answers = Read32(s_applet + AppletAnswers);
        r.ready = Read32(s_applet + AppletAnimation) == ReadyAnimation;
        r.loto = Read8(s_applet + AppletLoto);
        const u32 part = Read32(s_applet + AppletLotoPart);
        const u32 save = Readable(part, LotoPartSave + 4) ? Read32(part + LotoPartSave) : 0;
        r.lotoWaiting = Readable(save, RotomSaveFlags + 1) && Read32(save) == VtRotomSave
                        && (Read8(save + RotomSaveFlags) & 3) != 0;
        const u32 power = Read32(s_applet + AppletPower);
        const u32 powers = s_module + PowerTable;
        if (power >= powers && (power - powers) % PowerEntryBytes == 0 && (power - powers) / PowerEntryBytes < PowerEntries)
            r.lotoPower = (int)((power - powers) / PowerEntryBytes);
        return r;
    }

    // Line `line` of Rotom's message file, as text; "" if it can't be read.
    static std::string Line(u32 line)
    {
        const u32 msg = Read32(s_applet + AppletMsgData);
        if (!Readable(msg, 0x30) || Read32(msg) != VtMsgData || Read8(msg + 0x08) != 1)
            return "";
        const u32 header = Read32(msg + 0x14), section = Read32(msg + 0x18);
        if (!Readable(header, 4) || !Readable(section, 4) || Read16(header + 2) != RotomLines || line >= RotomLines)
            return "";
        const u32 size = Read32(section);
        if (4 + line * 8 + 8 > size)
            return "";
        const u32 offset = Read32(section + 4 + line * 8);
        const u32 length = Read16(section + 4 + line * 8 + 4);
        if (length == 0 || length > 512 || offset + length * 2 > size || !Readable(section + offset, length * 2))
            return "";
        std::vector<u16> encrypted(length);
        for (u32 i = 0; i < length; i++)
            encrypted[i] = Read16(section + offset + i * 2);

        std::string name;
        const u32 status = Read32(s_applet + AppletMyStatus);
        if (Readable(status, MyStatusName + 26) && Read32(status) == VtMyStatus)
        {
            u16 units[14] = {};
            for (u32 i = 0; i < 13; i++)
                units[i] = Read16(status + MyStatusName + i * 2);
            char utf8[3 * 13 + 1];
            Utf16ToUtf8(units, 13, utf8, sizeof(utf8));
            name = utf8;
        }
        return RotomLineText(encrypted.data(), length, line, name);
    }

    // --- Plugin thread: actions ---

    // One tap on Rotom's screen each. Built once: the action layer keeps a
    // pointer to the running one.
    enum TapId { TapAnswer1, TapAnswer2, TapLotoNext, TapLotoStop, TapTalk, TapCount };

    static const ActionDef &TapAction(TapId id)
    {
        static const struct { const char *name, *button; } taps[TapCount] = {
            { "rotom-answer-1", "rotom_chat.answer_1" },
            { "rotom-answer-2", "rotom_chat.answer_2" },
            { "rotom-loto-next", "rotom_loto.text_box" },
            { "rotom-loto-stop", "rotom_loto.reel" },
            { "rotom-talk", "field.rotom_eye_left" },
        };
        static std::vector<ActionDef> defs;
        if (defs.empty())
            for (const auto &tap : taps)
                defs.push_back(ActionDef{ tap.name, "taps Rotom's screen", InScene(SceneField),
                                          { StepTap(tap.button), StepWait(ActionGapFrames) } });
        return defs[id];
    }

    static bool Tap(TapId id, u32 sceneManager, std::vector<std::string> &log)
    {
        const ActionDef &def = TapAction(id);
        const std::string problem = CheckAction(def);
        if (!problem.empty())
        {
            log.push_back(std::string("rotom: ") + def.name + " not available: " + problem);
            return false;
        }
        return ActionStart(def, sceneManager, log);
    }

    static void Answer(const RotomView &view, int i, u32 sceneManager, std::vector<std::string> &log)
    {
        log.push_back(Utils::Format("rotom: answer %d \"%s\"", i + 1, view.answer[i]));
        if (!Tap(i == 0 ? TapAnswer1 : TapAnswer2, sceneManager, log))
            return;
        s_picked = i;
        s_busyUntil = s_frames + AnswerWait;
    }

    static void LotoNext(const RotomView &view, u32 sceneManager, std::vector<std::string> &log)
    {
        const bool spinning = view.loto == RotoLotoStep::Spinning;
        log.push_back(spinning ? "rotom: roto loto stop" : "rotom: roto loto next");
        if (!Tap(spinning ? TapLotoStop : TapLotoNext, sceneManager, log))
            return;
        s_lotoTapped = s_reading.loto;
        s_busyUntil = s_frames + AnswerWait;
    }

    static void Talk(const char *how, u32 sceneManager, std::vector<std::string> &log)
    {
        log.push_back(std::string("rotom: talk (") + how + ")");
        if (Tap(TapTalk, sceneManager, log))
        {
            s_talkPending = true;
            s_readySince = 0;       // Rotom may answer with a waiting Roto Loto: its badge comes up full
        }
    }

    // --- Plugin thread: the view ---

    static void Publish(void)
    {
        const u32 next = s_viewSlot ^ 1;
        s_views[next] = s_view;
        s_viewSlot = next;
        s_viewVersion = s_viewVersion + 1;
    }

    // The text of the box, read and wrapped only when what it shows changes.
    static RotomView s_text;
    static int s_textKey = -1;

    static const RotomView &Text(int key, RotomMode mode, const std::string &text)
    {
        if (key != s_textKey || s_text.mode != mode)
        {
            s_text = RotomView();
            s_text.mode = mode;
            RotomSetText(s_text, text);
            s_textKey = key;
        }
        return s_text;
    }

    static void CopyText(RotomView &to, const RotomView &from)
    {
        to.lines = from.lines;
        std::memcpy(to.text, from.text, sizeof(to.text));
        std::memcpy(to.whole, from.whole, sizeof(to.whole));
    }

    // The full "Rotom wants to talk" badge shows this long (frames), then a small pill.
    static const u32 BadgeFullFrames = 300;

    // Rotom is there, the field is free (no box, badge, menu, map, HD screen, action or other
    // speaker's message) and Rotom simply isn't ready: the case where Up or a click did nothing.
    // Rotom has something for the player: a chat, or a Roto Loto. The talk tap (an eye) starts
    // either. A chat's tap often only wakes the Roto Loto (its eyes glow green) and a second one
    // starts it; the badge went away after the first, so nothing seemed to happen (satoshimarius).
    static bool WantsToTalk(const RotomReading &r)
    {
        return r.loto == 0 && r.entry < 0 && (r.ready || r.lotoWaiting);
    }

    // Rotom's reply is up: 300 frames, in the two looks also as long as it takes to read (their box shows all of it).
    static bool ReplyUp(void)
    {
        return s_replyUntil != 0 && (s_frames < s_replyUntil || (Styled() && osGetTime() < s_replyUntilMs));
    }

    static bool NotReadyNow(void)
    {
        const RotomReading &r = s_reading;
        if (!s_enabled || !s_inFieldNow || s_menuNow || !r.applet || WantsToTalk(r) || r.entry >= 0 || r.loto != 0)
            return false;
        if (ReplyUp() || MapIsOpen() || ActionRunning() || SubScreenUp() || s_fieldFrames < BadgeSettleFrames)
            return false;
        std::string l1, l2, who;
        return !FieldDialogueLines(l1, l2, who);
    }

    static void NotReadyHint(const char *how, std::vector<std::string> &log)
    {
        if (!s_notReadyHint || (s_hintAt != 0 && s_frames - s_hintAt < HintEvery))
            return;
        s_hintAt = s_frames;
        log.push_back(std::string("rotom: not ready, hint shown (") + how + ")");
        ShowNotice(TR("notice.rotom_not_ready", "Rotom isn't ready to chat yet",
                      "Notice when the player presses Up or clicks to talk to Rotom before Rotom wants to talk. Max 40"),
                   NoticeKind::Done, 120);
    }

    static RotomView MakeView(bool inField, bool menu)
    {
        RotomView view;
        std::snprintf(view.key, sizeof(view.key), "%s", TalkKeyName);
        const RotomReading &r = s_reading;
        if (!s_enabled || !inField || menu || !r.applet)
            return view;
        // The game's own message window comes first: Rotom's box (and its hold on A) waits
        // while it is up. A repel running out under Rotom's question left both waiting on each
        // other, with A going to Rotom's box and the game's Yes/No never answered.
        {
            std::string l1, l2, who;
            if (FieldDialogueLines(l1, l2, who) && who.find("Rotom") == std::string::npos
                && (!l1.empty() || !l2.empty()))
            {
                s_replyUntil = 0;       // Rotom's reply is over then: it came back over the shop's list
                return view;
            }
        }

        if (r.entry >= 0 && r.answers == 2)
        {
            view.mode = RotomMode::Choice;
            if (r.entry != s_textKey || s_text.mode != RotomMode::Choice)
            {
                u16 words[8];
                for (u32 i = 0; i < 8; i++)
                    words[i] = Read16(s_module + RotomTable + r.entry * RotomEntryBytes + i * 2);
                RotomEntryFromWords(words, s_entryLines);
                Text(r.entry, RotomMode::Choice, Line(s_entryLines.question));
                std::snprintf(s_text.answer[0], sizeof(s_text.answer[0]), "%s", Line(s_entryLines.answer[0]).c_str());
                std::snprintf(s_text.answer[1], sizeof(s_text.answer[1]), "%s", Line(s_entryLines.answer[1]).c_str());
            }
            CopyText(view, s_text);
            std::memcpy(view.answer, s_text.answer, sizeof(view.answer));
            view.cursor = r.entry == s_entry ? s_view.cursor : 0;
            view.busy = s_frames < s_busyUntil;
            return view;
        }

        RotoLotoStep step = s_lotoAny ? RotoLotoStepLoose(r.loto) : RotoLotoStepFrom(r.loto);
        if (step == RotoLotoStep::Waiting && s_frames - s_lotoSince < LotoWaitFrames)
            step = RotoLotoStep::None;      // a state passed through on the way: leave it to the game
        if (step != RotoLotoStep::None)
        {
            view.mode = RotomMode::Loto;
            view.loto = step;
            view.busy = s_frames < s_busyUntil && r.loto == s_lotoTapped;
            const int key = 1000 + (int)step * 16 + (r.lotoPower + 1) + (Styled() ? 512 : 0);
            if (key != s_textKey || s_text.mode != RotomMode::Loto)
            {
                std::string text;
                if (step == RotoLotoStep::Intro)
                    text = Line(LotoIntroLine);
                else if (step == RotoLotoStep::Result)
                    text = Line(LotoResultLine);
                else if (step == RotoLotoStep::Power && r.lotoPower >= 0)
                    text = Line(Read16(s_module + PowerTable + r.lotoPower * PowerEntryBytes + PowerDescription));
                else if (step == RotoLotoStep::Spinning)
                    text = Styled() ? TR("rotom.reel_spinning", "The reel is spinning!", "Rotom's text box while the Roto Loto's reel spins. Max 40")
                                    : "The reel is spinning!";
                else if (step == RotoLotoStep::Waiting)
                    text = UI::Theme::KeyText(TR("rotom.loto_waiting", "Roto Loto: press {a} to go on.",
                              "Rotom's box when the Roto Loto waits for a tap the plugin doesn't know; {a} is the button A. Max 60"));
                Text(key, RotomMode::Loto, text);
            }
            CopyText(view, s_text);
            return view;
        }

        if (ReplyUp() && !s_replyText.empty())
        {
            view.mode = RotomMode::Reply;
            CopyText(view, Text(2000 + (int)(s_replyUntil % 1000), RotomMode::Reply, s_replyText));
            return view;
        }

        // The "Rotom wants to talk" badge: not over the black of a transition, so only once
        // the field has been up a moment (it floated alone on the fade after a battle).
        if (WantsToTalk(r) && !MapIsOpen() && !ActionRunning() && s_fieldFrames >= BadgeSettleFrames && !NoticeShowing()
            && !SubScreenUp())
        {
            view.mode = RotomMode::Ready;
            if (s_readySince == 0)
                s_readySince = s_frames;
            view.small = s_frames - s_readySince > BadgeFullFrames;
        }
        else if (!WantsToTalk(r))
            s_readySince = 0;
        return view;
    }

    // Clicks and taps on Rotom's boxes (PC and Mac: a click; phones: a tap; host flag 8). The
    // answers look like buttons but only took the D-pad and A (a player, Windows, 7 Dec: "cant click
    // on rotom dialogue options"): a click on an answer now picks it, and a click on a Roto Loto box
    // goes on, as A does. While a box takes keys the game sees no touch (its touch screen spans the
    // picture and would get Rotom's face under the click), and the host passes clicks on instead of
    // keeping them for "talk to Rotom". A little after, too: the host's block comes back within a
    // few frames.
    static bool s_takesTaps = false;
    bool RotomPromptTakesTaps(void) { return s_takesTaps; }
    bool RotomLotoUp(void) { return s_enabled && s_reading.applet && s_reading.loto != 0; }
    // While the badge shows, the host blocks touches (main.cpp SetTouchBlock) and only
    // the PC/Mac host turns a blocked click into "rotom talk"; Android drops the touch, so tapping
    // Rotom's badge on a phone did nothing. With this on, the badge takes taps itself (the game still
    // sees none). Off by default; "rotom badgetaps on|off".
    static bool s_badgeTaps = false;

    static void RotomTaps(RotomView &view, u32 mask, u32 sceneManager, std::vector<std::string> &log)
    {
        static bool s_was = false;
        static u32 s_after = 0;
        const bool badge = s_badgeTaps && view.mode == RotomMode::Ready && GetPanelMode() == PanelMode::Off;
        const bool take = (mask != 0 || badge) && UI::Record::HostActive() && UI::Record::HostTapsOnPicture();
        if (take)
            s_after = 12;
        else if (s_after > 0)
            s_after--;
        s_takesTaps = take;
        CursorHideTouch(4096, take || s_after > 0);
        u32 tx = 0, ty = 0;
        const bool touching = CaptureRealTouch(tx, ty);
        const bool began = touching && !s_was;
        s_was = touching;
        if (!take || !began || ActionRunning())
            return;
        float fx, fy;
        TouchToLayer(tx, ty, fx, fy);
        if (badge)
        {
            // Phones (the host that follows the ini's aspect, Android) only on the badge: a stray
            // touch shouldn't start a chat. PC and Mac anywhere, as their host's click did.
            const bool anywhere = !UI::Record::HostFollowsAspect();
            const s32 slop = RotomBadgeSlop;
            const bool talk = Styled() && !anywhere ? s_plateW > 0 && fx >= s_plateX - slop && fx < s_plateX + s_plateW + slop
                                                          && fy >= s_plateY - slop && fy < s_plateY + s_plateH + slop
                                                    : RotomBadgeTap(view, (int)fx, (int)fy, anywhere) == RotomKey::Talk;
            if (talk)
                Talk("tap", sceneManager, log);
            return;
        }
        int answer = -1;
        const RotomKey tapped = Styled() ? Screens::RotomStyledTap(view, Screens::ChoiceRows{ s_rowX, s_rowY, s_rowW, s_rowPitch },
                                                                   Screens::TalkPlate(), fx, fy, answer)
                                         : RotomTap(view, (int)fx, (int)fy, answer);
        switch (tapped)
        {
        case RotomKey::Answer:
            log.push_back(Utils::Format("rotom: tap %d,%d on answer %d", (int)fx, (int)fy, answer + 1));
            view.cursor = answer;
            Answer(view, answer, sceneManager, log);
            view.busy = s_busyUntil != 0;
            break;
        case RotomKey::Next:
            log.push_back(Utils::Format("rotom: tap %d,%d on Roto Loto", (int)fx, (int)fy));
            LotoNext(view, sceneManager, log);
            view.busy = s_busyUntil != 0;
            break;
        default:
            break;
        }
    }

    void RotomPromptUpdate(u32 sceneManager, const std::string &scene, int fieldState, std::vector<std::string> &log)
    {
        s_frames++;
        const bool inField = scene == SceneField;
        const bool menu = inField && fieldState == FieldStateMenu;
        s_inFieldNow = inField;
        s_menuNow = menu;
        s_fieldFrames = inField && fieldState == 0 ? s_fieldFrames + 1 : 0;
        const RotomReading before = s_reading;
        s_reading = inField && s_enabled ? Read(sceneManager, log) : RotomReading();
        const RotomReading &r = s_reading;

        // The answer was taken: Rotom replies (if the chat has a reply).
        if (before.entry >= 0 && before.answers == 2 && !(r.entry == before.entry && r.answers == 2))
        {
            if (s_picked >= 0 && before.entry == s_entry)
            {
                log.push_back(Utils::Format("rotom: answered %d", s_picked + 1));
                const u16 reply = s_entryLines.reply[s_picked];
                s_replyText = reply != RotomNoLine ? Line(reply) : "";
                s_replyUntil = s_replyText.empty() ? 0 : s_frames + ReplyFrames;
                s_replyUntilMs = osGetTime() + Screens::RotomReplyMs(s_replyText);
            }
            else
                log.push_back("rotom: the chat ended without the native prompt");
            s_picked = -1;
            s_busyUntil = 0;
        }
        if (s_busyUntil != 0 && s_frames >= s_busyUntil && !ActionRunning())
        {
            if (r.entry >= 0 && r.answers == 2 && s_picked >= 0)
                log.push_back(Utils::Format("rotom: answer %d not taken yet, A again", s_picked + 1));
            s_busyUntil = 0;
        }
        if (r.loto != before.loto)
        {
            log.push_back(Utils::Format("rotom: roto loto state %u", r.loto));
            s_busyUntil = 0;
            s_lotoSince = s_frames;
        }
        if (r.loto != 0 && RotoLotoStepFrom(r.loto) == RotoLotoStep::None && s_frames - s_lotoSince >= LotoStuckFrames
            && s_lotoLogged != r.loto)
        {
            s_lotoLogged = r.loto;
            log.push_back(Utils::Format("rotom: roto loto state %u (word %08lX) held %lu frames, not mapped%s", r.loto,
                                        Read32(s_applet + AppletLoto), s_frames - s_lotoSince,
                                        s_lotoAny ? "" : " (\"rotom lotoany on\" lets A go on)"));
        }
        else if (r.loto == 0)
            s_lotoLogged = 0;
        if (s_talkPending && !ActionRunning())
        {
            s_talkPending = false;
            if (!r.ready || r.entry >= 0 || r.loto != 0)
                log.push_back(r.loto == 0 && r.entry < 0 && r.lotoWaiting ? "rotom: talk started, a roto loto is waiting"
                                                                         : "rotom: talk started");
            s_talkAt = r.ready ? 0 : s_frames;
        }

        // The talk may only count towards the next Roto Loto (20 of the 20 to 50 it takes, by
        // friendship): Rotom's face on the bottom screen smiles and says nothing. Say so here.
        if (s_talkAt != 0)
        {
            if (!inField || r.entry >= 0 || r.answers != 0 || r.loto != 0 || r.lotoWaiting || r.ready)
                s_talkAt = 0;
            else if (s_frames - s_talkAt >= TalkSettleFrames)
            {
                s_talkAt = 0;
                log.push_back("rotom: the talk only counted towards the roto loto, notice shown");
                ShowNotice(TR("notice.rotom_loto_soon", "Rotom is happy! Roto Loto soon",
                              "Notice after talking to Rotom when it says nothing: the talk counts towards the next Roto Loto. Max 40"),
                           NoticeKind::Done, 150);
            }
        }

        RotomView view = MakeView(inField, menu);
        if (view.mode == RotomMode::Choice)
            s_entry = r.entry;
        else if (r.entry < 0)
            s_entry = -1;

        // A box (not the badge) takes the screen: the map steps aside and
        // comes back after; the panel is held off unless the player turns it on.
        const bool box = view.mode == RotomMode::Choice || view.mode == RotomMode::Loto || view.mode == RotomMode::Reply;
        if (box && MapIsOpen())
        {
            MapClose("Rotom", log);
            s_reopenMap = true;
        }
        if (!box && s_reopenMap)
        {
            s_reopenMap = false;
            if (inField && !menu)
                MapRequestOpen("Rotom");
        }
        if (!box)
            s_yield = false;
        bool holdOff = box && !s_yield;
        if (holdOff && s_forcedOff && GetPanelMode() != PanelMode::Off)
        {
            s_yield = true;
            holdOff = false;
            log.push_back("rotom: panel turned on by hand, prompt hidden until it ends");
        }
        if (holdOff)
        {
            if (GetPanelMode() != PanelMode::Off)
            {
                SetPanelMode(PanelMode::Off);
                log.push_back("rotom: prompt up -> " + PanelStatus());
            }
            AutoPanelManualOverride();
            s_forcedOff = true;
        }
        else if (s_forcedOff)
        {
            s_forcedOff = false;
            if (!menu)
                AutoPanelSetEnabled(AutoPanelEnabled());
        }
        if (s_yield)
            view.mode = RotomMode::None;

        // Keys.
        const u32 mask = view.mode == RotomMode::Choice ? ChoiceKeys : view.mode == RotomMode::Loto ? LotoKeys : 0;
        if (mask != 0 && !ActionRunning())
        {
            u32 pressed = CaptureRealPressed();
            if (Controller::IsKeysPressed(TalkKey) && !InputModalBlocks())
                pressed |= TalkKey;
            switch (RotomKeys(view, pressed, TalkKey))
            {
            case RotomKey::Up:     view.cursor = 0; break;
            case RotomKey::Down:   view.cursor = 1; break;
            case RotomKey::Answer: Answer(view, view.cursor, sceneManager, log); view.busy = s_busyUntil != 0; break;
            case RotomKey::Next:   LotoNext(view, sceneManager, log); view.busy = s_busyUntil != 0; break;
            default: break;
            }
        }
        else if (view.mode == RotomMode::Ready && !ActionRunning())
        {
            u32 pressed = CaptureRealPressed();
            if (Controller::IsKeysPressed(TalkKey) && !InputModalBlocks())
                pressed |= TalkKey;
            if (RotomKeys(view, pressed, TalkKey) == RotomKey::Talk)
                Talk(TalkKeyName, sceneManager, log);
        }
        else if (view.mode == RotomMode::None && s_notReadyHint)
        {
            // Up is free in the field (docs/ROTOM-FIELD.md:139-145): only a real press, not held.
            // The press first: NotReadyNow (map, sub-screen, dialogue capture) only on that frame,
            // not every frame Rotom isn't ready (most of the game).
            u32 pressed = CaptureRealPressed();
            if (Controller::IsKeysPressed(TalkKey) && !InputModalBlocks())
                pressed |= TalkKey;
            if ((pressed & TalkKey) == TalkKey && NotReadyNow())
                NotReadyHint(TalkKeyName, log);
        }

        // Up is the badge's key: the game opened a Poke Ride registered on it (Charizard Glide's map)
        // on the same press, and Rotom never got the tap.
        ButtonsSetTalkKey(view.mode == RotomMode::Ready ? TalkKey : 0);

        RotomTaps(view, mask, sceneManager, log);

        // Input capture: only while a box takes keys. The action layer
        // captures everything while it runs and gives ours back after.
        if (mask != 0 && !ActionRunning())
        {
            if (!s_capturing || s_captureMask != mask)
            {
                InputCaptureBegin(mask, false, false);
                s_capturing = true;
                s_captureMask = mask;
            }
        }
        else if (s_capturing && mask == 0 && !ActionRunning())
        {
            if (InputCaptureRequest() == s_captureMask)
                InputCaptureEnd();
            s_capturing = false;
        }

        // Log each new view once (not cursor moves, which log on their own).
        if (view.cursor != s_view.cursor && view.mode == RotomMode::Choice && s_view.mode == RotomMode::Choice)
            log.push_back(Utils::Format("rotom: cursor %d", view.cursor + 1));
        RotomView logged = view;
        logged.cursor = 0;
        logged.busy = false;
        const std::string line = DescribeRotomView(logged);
        if (line != s_lastLog)
        {
            s_lastLog = line;
            log.push_back("rotom: " + line);
        }

        if (view != s_view || s_viewVersion == 0)
        {
            s_view = view;
            Publish();
        }
        const bool shown = view.mode != RotomMode::None;
        if (shown && !s_shown)
            UI::RequestAssets();   // the game's font and icons; normally loaded at the first field already
        if (shown != s_shown)
        {
            log.push_back(shown ? "rotom: drawing" : "rotom: hidden");
            log.push_back(UI::ScreenBuffer::HeapLog(shown ? "rotom shown" : "rotom hidden"));
        }
        s_shown = shown;

    }

    bool RotomPromptCommand(const std::string &args, u32 sceneManager, std::vector<std::string> &log)
    {
        unsigned n = 0;
        if (args == "on" || args == "off")
        {
            s_enabled = args == "on";
            log.push_back(RotomPromptStatus());
        }
        else if (args == "status")
            log.push_back(RotomPromptStatus());
        else if (args == "hint on" || args == "hint off")
        {
            s_notReadyHint = args == "hint on";
            log.push_back(std::string("rotom: not-ready hint ") + (s_notReadyHint ? "on" : "off"));
        }
        else if (args == "badgetaps on" || args == "badgetaps off")
        {
            s_badgeTaps = args == "badgetaps on";
            log.push_back(std::string("rotom: badge taps ") + (s_badgeTaps ? "on" : "off"));
        }
        else if (args == "lotoany on" || args == "lotoany off")
        {
            s_lotoAny = args == "lotoany on";
            log.push_back(std::string("rotom: unknown Roto Loto states ") + (s_lotoAny ? "shown (A goes on)" : "left to the game"));
        }
        else if (args == "read")
        {
            std::vector<std::string> scan;
            const RotomReading r = Read(sceneManager, scan);
            for (const std::string &l : scan)
                log.push_back(l);
            log.push_back(Utils::Format("rotom: applet %08lX found %d entry %d answers %lu ready %d loto %lu power %d waiting %d",
                                        s_applet, r.applet, r.entry, r.answers, r.ready, r.loto, r.lotoPower, r.lotoWaiting));
        }
        else if (std::sscanf(args.c_str(), "select %u", &n) == 1 && (n == 1 || n == 2))
        {
            if (s_view.mode != RotomMode::Choice)
                log.push_back("rotom: select refused: no question is up");
            else
            {
                s_view.cursor = (int)n - 1;
                Publish();
                log.push_back(Utils::Format("rotom: cursor %u", n));
            }
        }
        else if (args == "answer" || (std::sscanf(args.c_str(), "answer %u", &n) == 1 && (n == 1 || n == 2)))
        {
            if (s_view.mode != RotomMode::Choice || s_view.busy || ActionRunning())
                log.push_back("rotom: answer refused: no question waiting for an answer");
            else
                Answer(s_view, args == "answer" ? s_view.cursor : (int)n - 1, sceneManager, log);
        }
        else if (args == "next")
        {
            if (s_view.mode != RotomMode::Loto || s_view.busy || ActionRunning())
                log.push_back("rotom: next refused: no Roto Loto step waiting");
            else
                LotoNext(s_view, sceneManager, log);
        }
        else if (args == "talk")
        {
            if (s_view.mode != RotomMode::Ready || ActionRunning())
            {
                log.push_back("rotom: talk refused: Rotom doesn't want to talk now");
                if (s_view.mode == RotomMode::None && NotReadyNow())
                    NotReadyHint("click", log);
            }
            else
                Talk("command", sceneManager, log);
        }
        else
            return false;
        return true;
    }

    std::string RotomPromptStatus(void)
    {
        return Utils::Format("rotom: %s, %s%s%s%s | applet %08lX entry %d answers %lu ready %d loto %lu", s_enabled ? "on" : "off",
                             DescribeRotomView(s_view).c_str(), s_shown ? ", shown" : "",
                             s_capturing ? ", input captured" : "", s_forcedOff ? ", holding panel off" : "", s_applet,
                             s_reading.entry, s_reading.answers, s_reading.ready, s_reading.loto);
    }
}
