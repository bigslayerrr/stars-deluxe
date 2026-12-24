#pragma once

#include "Screens/AnswerTap.hpp"
#include <CTRPluginFramework.hpp>
#include <string>

#include "UI/Raster.hpp"

namespace OneScreen
{
    // Stars Deluxe: the field's dialogue box, redrawn by the host in HD. The game's own
    // window keeps running (timing, A to continue, choices) and is only hidden; its text is
    // read each frame (Widescreen.cpp, FieldDialogueLines).
    void DialogueUpdate(u32 sceneManager, const std::string &scene);  // plugin thread
    bool DialogueOnScreen(const CTRPluginFramework::Screen &screen);  // OSD callback

    // The place-name banner shown on entering an area, as a small HD tag at the top left.
    void PlaceBannerUpdate(const std::string &scene);                    // plugin thread
    bool PlaceBannerOnScreen(const CTRPluginFramework::Screen &screen);  // OSD callback
    void DexSearchUpdate(const std::string &scene);                      // plugin thread
    bool DexSearchTakesTaps(void);                                       // the search of the two looks hit-tests taps
    bool DexSearchShown(void);                                           // the HD search form is up
    std::string DexSearchDebug(void);
    bool DexSearchOnScreen(const CTRPluginFramework::Screen &screen);    // OSD callback
    // The PC's Marking window, as an HD card over the boxes.
    void PcMarkingUpdate(const std::string &scene);                      // plugin thread
    bool PcMarkingShown(void);
    // What is up over the PC's boxes, for the looks that draw it themselves (Boxes.cpp). Plugin
    // thread. `held`: the list was read a while ago (it drops out while its cursor moves).
    bool PcMarkingNow(u8 marks[6], int &cursor);
    bool FieldChoiceNow(std::vector<std::string> &labels, int &cursor, bool &above, bool &below, bool &held);
    // For taps on those two as drawn in the Current look (400 x 240). A row of the list, or -1; returns -1 / 1 on its scroll marks.
    int FieldChoiceHitTest(int x, int y, int &row);
    int PcMarkingHitTest(int x, int y);     // 0 to 5 a mark, 6 Confirm, 7 Cancel, -1 nothing
    bool DialogueNow(std::string &line1, std::string &line2);
    bool PcMarkingOnScreen(const CTRPluginFramework::Screen &screen);    // OSD callback

    // The field's choice list and the shop's money window, in HD.
    void FieldChoiceUpdate(const std::string &scene);                    // plugin thread
    // The field's HD list takes taps itself (phones, Mac): the host's tap block can be lifted.
    bool FieldChoiceTakesTaps(void);
    // The field's HD message box takes a tap as A (phones, Mac): the tap block can be lifted.
    bool DialogueTakesTaps(void);
    bool FieldChoiceOnScreen(const CTRPluginFramework::Screen &screen);  // OSD callback
    // What this frame's callback has drawn, for the shop's page after it (OSD callback): the choice list, the text box.
    bool FieldChoiceDrawn(void);
    bool DialogueDrawn(void);

    // The Poké Mart's buy and sell list, in HD.
    void ShopUpdate(const std::string &scene);                    // plugin thread
    void PressAnswer(AnswerTap::Press press);                     // AnswerTap's key, to the game (FieldChoice.cpp)
    bool ShopUp(void);                                            // the shop's list is on screen
    bool ShopCounterUp(void);                                     // plugin thread
    bool ShopTakesTaps(void);                                     // the HD shop list takes taps
    bool ShopOnScreen(const CTRPluginFramework::Screen &screen);  // OSD callback
    // The buy page of the two looks is on this frame: the page has the money, not the window (OSD callback, once a
    // frame, before the window is drawn). `windowMoney`: the window's own.
    bool ShopPageFrame(const std::string &windowMoney);
    // The clothing shops (scene Kisekae), in HD beside the try-on model.
    void KisekaeUpdate(const std::string &scene);                    // plugin thread
    bool KisekaeOnScreen(const CTRPluginFramework::Screen &screen);  // OSD callback
    bool KisekaeTakesTaps(void);

    // Taking the Trainer Passport's photo (scene TrainerPhoto), in Alola Edge and Honeycomb (PortraitPhoto.cpp).
    void PortraitPhotoUpdate(const std::string &scene, std::vector<std::string> &log);      // plugin thread
    bool PortraitPhotoOnScreen(const CTRPluginFramework::Screen &screen);                   // OSD callback
    // Whether A on the Trainer Passport may open it: our strip can be drawn, and the corner window would not be needed.
    bool PortraitPhotoWorks(void);
    bool PortraitPhotoTakesTaps(void);
    // The Bag's sell counter, in HD.
    void SellUpdate(const std::string &scene);
    bool SellOnScreen(const CTRPluginFramework::Screen &screen);
    // The PC's details page (Y in the boxes), in HD.
    void BoxDetailsUpdate(const std::string &scene);
    bool BoxDetailsOnScreen(const CTRPluginFramework::Screen &screen);
    bool BoxDetailsShown(void);                                      // the HD details page is up
    // A Pokedex entry's description, category, height and weight, in HD.
    // Our own title screen (host-drawn) over the opening and the game's title.
    void DialogueLineTest(const std::string &text);
    // Rotom beside a message box (the field's dialogue and Rotom's own chats, owner 5 Dec: "fix
    // random chats, that's kinda the whole point"): the art from Options > Rotom (vector or
    // pixel), its feet on the box's top edge at its left end, `lift` px up, eyes shut on `blink`.
    // It reaches 60 px above boxY and 56 px left of boxX + 12.
    void DrawRotomBeside(UI::Canvas &canvas, s32 boxX, s32 boxY, s32 lift, bool blink);
    // How far right Rotom goes beside a box at boxX so the picture's side doesn't cut it (16:10, 5:3); 0 on wider ones.
    s32 RotomIn(s32 boxX);
    // The same Rotom, small and still, in the middle of a spot (1080p px): "Rotom wants to talk" in the two looks.
    void DrawRotomSmall(UI::Canvas &canvas, float x, float y, float w, float h);
    // Rotom's gentle motion while it talks (owner: a slow float, a hop on a new line, a blink or
    // two while the text prints; nothing big). One Step per frame; true when the look changed.
    struct RotomMotion
    {
        u32 t = 0, hopAt = 0, typedAt = 0, blinkAt = 0, lastHop = 0;
        s32 lift = 0;
        bool blink = false;
        bool Step(bool typed, bool freshLine);
    };
    void DialogueRotomTest(int style);                   // test only: `rotomtest 0|1|2` (icon, 1x, 2x pixel)   // test only: `linetest TEXT` / `linetest off`
    void TitleScreenUpdate(const std::string &scene);
    // Quick reset (owner, 4 Dec: soft resets for shiny hunting took too long): after a soft
    // reset, skip our title and press through the game's opening, title and Continue. B cancels.
    void TitleScreenQuickReset(bool on);
    // The title waits behind something of ours, before "Press Start": no buttons or taps for the game.
    void TitleScreenHold(bool on);
    bool TitleScreenHeld(void);
    bool TitleScreenShown(void);
    // It is up and waits for the first press: before "Press Start".
    bool TitleScreenWaits(void);
    // Test only: the HD message box's speaker tag shows `name` (or the game's again with "off").
    void DialogueSpeakerTest(const std::string &name);
    bool TitleMenuTakesTaps(void);   // the HD title menu hit-tests taps (phones, Mac)
    std::string TitleScreenDebug(void);
    bool TitleScreenOnScreen(const CTRPluginFramework::Screen &screen);
    void DexEntryUpdate(const std::string &scene);
    bool DexEntryOnScreen(const CTRPluginFramework::Screen &screen);
}
