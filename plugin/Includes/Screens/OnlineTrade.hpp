#pragma once

// Stars Deluxe: the link trade screens in style D "Alola Edge" (the owner approved the online
// mockups on 17 Dec; the design files, screens 07 tpick, 08 offer,
// 09 tconfirm, 10 tsend, 11 tevo). 07 covers the game's box while it is a link trade's (the HD
// box, Screens/Boxes.cpp, steps aside); 08-11 go over the game's own screens. The
// game keeps every key. Where the game data isn't read yet (pane names still to be dumped on the
// device: TODO constants in OnlineTrade.cpp), a screen doesn't show and the game's stays.
//
// The pure parts (the trade evolution table, view structs, Draw) build on the PC
// (tests/online_screens_test.cpp).

#include <string>
#include <vector>

#include "BoxData.hpp"
#include "Screens/OnlineBattle.hpp"
#include "UI/PokeIcons.hpp"
#include "UI/Raster.hpp"

namespace CTRPluginFramework { class Screen; }

namespace OneScreen
{
    // --- Trade evolutions (USUM) ---

    // Game IDs (national dex species; the game's item IDs).
    namespace TradeIds
    {
        constexpr u16 Kadabra = 64, Alakazam = 65, Machoke = 67, Machamp = 68, Graveler = 75, Golem = 76,
                      Haunter = 93, Gengar = 94, Onix = 95, Steelix = 208, Scyther = 123, Scizor = 212,
                      Seadra = 117, Kingdra = 230, Slowpoke = 79, Slowking = 199, Poliwhirl = 61, Politoed = 186,
                      Porygon = 137, Porygon2 = 233, PorygonZ = 474, Rhydon = 112, Rhyperior = 464,
                      Electabuzz = 125, Electivire = 466, Magmar = 126, Magmortar = 467, Dusclops = 356, Dusknoir = 477,
                      Feebas = 349, Milotic = 350, Clamperl = 366, Huntail = 367, Gorebyss = 368,
                      Boldore = 525, Gigalith = 526, Gurdurr = 533, Conkeldurr = 534,
                      Karrablast = 588, Escavalier = 589, Shelmet = 616, Accelgor = 617,
                      Spritzee = 682, Aromatisse = 683, Swirlix = 684, Slurpuff = 685,
                      Phantump = 708, Trevenant = 709, Pumpkaboo = 710, Gourgeist = 711;
        constexpr u16 KingsRock = 221, DeepSeaTooth = 226, DeepSeaScale = 227, Everstone = 229, MetalCoat = 233,
                      DragonScale = 235, UpGrade = 252, Protector = 321, Electirizer = 322, Magmarizer = 323,
                      DubiousDisc = 324, ReaperCloth = 325, PrismScale = 537, WhippedDream = 646, Sachet = 647;
    }

    struct TradeEvo
    {
        u16 species = 0;    // 0: doesn't evolve
        u8 form = 0;
    };

    // What `species` (form `form`, holding `item`) becomes when traded for `partner` (the species
    // it is traded for; 0 unknown). An Everstone holds every one back except Kadabra: the game's
    // own check lets a traded Kadabra through (LinkCable.cpp, same check). Alolan Graveler (form
    // 1) becomes Alolan Golem; Pumpkaboo keeps its size.
    inline TradeEvo TradeEvolution(u16 species, u8 form, u16 item, u16 partner)
    {
        using namespace TradeIds;
        TradeEvo none;
        if (item == Everstone && species != Kadabra) return none;
        struct Plain { u16 from, to; };
        static const Plain plain[] = { { Kadabra, Alakazam }, { Machoke, Machamp }, { Haunter, Gengar }, { Boldore, Gigalith },
                                       { Gurdurr, Conkeldurr }, { Phantump, Trevenant } };
        for (const Plain &p : plain)
            if (p.from == species) return TradeEvo{ p.to, 0 };
        if (species == Graveler) return TradeEvo{ Golem, (u8)(form == 1 ? 1 : 0) };
        if (species == Pumpkaboo) return TradeEvo{ Gourgeist, form };
        struct Held { u16 from, item, to; };
        static const Held held[] = { { Onix, MetalCoat, Steelix }, { Scyther, MetalCoat, Scizor }, { Seadra, DragonScale, Kingdra },
                                     { Slowpoke, KingsRock, Slowking }, { Poliwhirl, KingsRock, Politoed }, { Porygon, UpGrade, Porygon2 },
                                     { Porygon2, DubiousDisc, PorygonZ }, { Rhydon, Protector, Rhyperior }, { Electabuzz, Electirizer, Electivire },
                                     { Magmar, Magmarizer, Magmortar }, { Dusclops, ReaperCloth, Dusknoir }, { Feebas, PrismScale, Milotic },
                                     { Clamperl, DeepSeaTooth, Huntail }, { Clamperl, DeepSeaScale, Gorebyss }, { Spritzee, Sachet, Aromatisse },
                                     { Swirlix, WhippedDream, Slurpuff } };
        for (const Held &h : held)
            if (h.from == species && h.item == item) return TradeEvo{ h.to, 0 };
        if (species == Karrablast && partner == Shelmet) return TradeEvo{ Escavalier, 0 };
        if (species == Shelmet && partner == Karrablast) return TradeEvo{ Accelgor, 0 };
        return none;
    }

    // --- Views ---

    // One Pokémon's details (07 left card, 08 both cards). Empty strings: not known, the row is
    // left out (never a guess).
    struct OnlineMonCard
    {
        OnlineMon mon;
        u16 species = 0;
        u8 form = 0;
        u16 itemId = 0;                     // for the trade evolution check (0 unknown or none)
        u8 types[2] = { 0xFF, 0xFF };
        std::string nature, ability, item, ot;
        std::string moves[4];
        u8 moveTypes[4] = { 0xFF, 0xFF, 0xFF, 0xFF };
        std::string evolvesTo;              // "Machamp": the "Evolves when traded" chip
        u32 pid = 0;                        // tells two offers with one name apart (0 unknown)
        u8 ball = 0;                        // the ball it was caught in (1-16 drawn), 0 unknown
        bool operator==(const OnlineMonCard &o) const
        {
            for (int i = 0; i < 4; i++)
                if (moves[i] != o.moves[i] || moveTypes[i] != o.moveTypes[i]) return false;
            return mon == o.mon && species == o.species && form == o.form && itemId == o.itemId && types[0] == o.types[0] && types[1] == o.types[1]
                && nature == o.nature && ability == o.ability && item == o.item && ot == o.ot && evolvesTo == o.evolvesTo && pid == o.pid && ball == o.ball;
        }
    };

    // 07: the link trade's box. Read from the game's Box screen as the HD box does (Box.hpp);
    // the cursor values are BoxData.hpp's (0-29 the box, 30-35 the party).
    enum : u8 { BoxMarkShiny = 1, BoxMarkEgg = 2 };
    struct TradeBoxView
    {
        std::string boxName;
        u32 cursor = 0;
        OnlineMon party[6];                 // empty name: no Pokémon
        u8 slotType[BoxSlots] = {};         // box cells: the Pokémon's first type, 0xFF empty
        // SD_ONLINE_BOX_ICONS: each cell's box icon (UI::Icons index, 0 none), whether
        // it is decoded (else the type dot stands in), and its marks.
        u16 slotIcon[BoxSlots] = {};
        bool slotReady[BoxSlots] = {};
        u8 slotMark[BoxSlots] = {};         // BoxMarkShiny | BoxMarkEgg
        bool haveCard = false;
        OnlineMonCard card;                 // the highlighted Pokémon
        std::string partner;
        std::string partnerStatus;          // empty: not known (no plate)
        std::vector<std::string> choices;   // the game's question over the box, if up
        int choice = -1;
        std::string ask;                    // a Yes / No's question ("Would you like to quit the Pok�mon trade?")
        bool operator==(const TradeBoxView &o) const
        {
            for (int i = 0; i < 6; i++)
                if (!(party[i] == o.party[i])) return false;
            for (u32 i = 0; i < BoxSlots; i++)
                if (slotType[i] != o.slotType[i] || slotIcon[i] != o.slotIcon[i] || slotReady[i] != o.slotReady[i] || slotMark[i] != o.slotMark[i])
                    return false;
            return boxName == o.boxName && cursor == o.cursor && haveCard == o.haveCard && card == o.card && partner == o.partner
                && partnerStatus == o.partnerStatus && choices == o.choices && choice == o.choice && ask == o.ask;
        }
    };

    // 08: both offers, the game's question (Trade / Check Yours / Check Partner's / Cancel).
    struct TradeOfferView
    {
        OnlineMonCard mine, theirs;
        std::string partner;
        bool partnerReady = false;
        std::vector<std::string> choices;
        int choice = -1;
        bool operator==(const TradeOfferView &o) const
        {
            return mine == o.mine && theirs == o.theirs && partner == o.partner && partnerReady == o.partnerReady
                && choices == o.choices && choice == o.choice;
        }
    };

    // 09: how far the trade handshake is. Sent: this player said yes and the game shows its
    // "Communicating..." (the card's step 2, the partner confirming, is busy). Confirmed: the
    // partner said yes too (step 3 busy). Starting: the game's trade began (all done).
    enum class Handshake : u8 { None, Sent, Confirmed, Starting };
    // The busy step's bar, 0..1, for a phase that has been up `ms`. It starts at 15 % (mockup
    // BUILD-SPEC §4) when the yes goes out; a phase nobody reports progress for eases toward its
    // cap with time and never reaches it (Sent 60 %, Confirmed 90 %); Starting is full.
    inline float HandshakeProgress(Handshake phase, u32 ms)
    {
        const float t = ms / 1000.f;
        // 1 - e^-x without <cmath> (header used by host tests and the plugin alike): x / (1 + x)
        // is close enough for a bar and is monotonic.
        auto ease = [](float x) { return x <= 0.f ? 0.f : x / (1.f + x); };
        switch (phase)
        {
        case Handshake::Sent: return 0.15f + 0.45f * ease(t / 4.f);
        case Handshake::Confirmed: return 0.60f + 0.30f * ease(t / 1.5f);
        case Handshake::Starting: return 1.f;
        default: return 0.f;
        }
    }
    // Which of the card's three steps is done / busy / pending for a phase (0 pending, 1 busy,
    // 2 done), and the bar a redraw should show: never lower than the one shown before in the
    // same handshake (a phase change never makes the bar jump back).
    inline int HandshakeStep(Handshake phase, int step)
    {
        const int busy = phase == Handshake::Starting ? 3 : phase == Handshake::Confirmed ? 2 : 1;
        return step < busy ? 2 : step == busy ? 1 : 0;
    }
    inline float HandshakeBar(Handshake phase, u32 ms, float shown)
    {
        const float p = HandshakeProgress(phase, ms);
        return phase == Handshake::None ? 0.f : p > shown ? p : shown;
    }

    // 09: this player said yes; the partner confirms; then the trade starts.
    struct TradeConfirmView
    {
        std::string mine, theirs, evolvesTo, partner;
        Handshake phase = Handshake::Sent;
        u8 percent = 15;                    // the busy step's bar (HandshakeBar), in whole percent
        bool operator==(const TradeConfirmView &o) const
        {
            return mine == o.mine && theirs == o.theirs && evolvesTo == o.evolvesTo && partner == o.partner
                && phase == o.phase && percent == o.percent;
        }
    };

    // 10: the slim plate over the game's 3D trade. 11: the plate over the trade evolution.
    struct TradeSendView
    {
        OnlineMon mine, theirs;
        std::string partner;
        std::string evolvesTo;              // 11 only
        bool operator==(const TradeSendView &o) const
        {
            return mine == o.mine && theirs == o.theirs && partner == o.partner && evolvesTo == o.evolvesTo;
        }
    };

    // --- Drawing (pure) ---
    // 07: icons from the shared icon service (UI/IconService.hpp; it takes Icons::Lock itself).
    void DrawOnlineTradeBox(UI::Canvas &canvas, const TradeBoxView &view);
    void DrawOnlineOffer(UI::Canvas &canvas, const TradeOfferView &view);
    // `behind`: the offer, drawn dimmed under the card (nullptr: the header alone).
    void DrawOnlineTradeConfirm(UI::Canvas &canvas, const TradeConfirmView &view, const TradeOfferView *behind = nullptr);
    void DrawOnlineTradeSend(UI::Canvas &canvas, const TradeSendView &view);
    void DrawOnlineTradeEvolution(UI::Canvas &canvas, const TradeSendView &view);

    // --- Plugin (OnlineTrade.cpp) ---

    // Plugin thread, once per frame after BoxesUpdate (main.cpp).
    void OnlineTradeUpdate(u32 sceneManager, const std::string &scene);
    // For Boxes.cpp: the box on screen is a link trade's and 07 draws it (the HD box steps aside).
    bool OnlineTradeBoxActive(void);
    // One of 07-11 is up (the panel stays off: BattleTree.cpp, a frame late is fine).
    bool OnlineTradeShown(void);
    bool OnlineTradeTakesTaps(void);        // its button hints take taps (phones, Mac), only in the new looks
    // 08 (both offers) is up: its B / X / Y chips are taps on the game's touch-only buttons.
    bool OnlineTradeOfferShown(void);
    void OnlineTradeFreeTouch(void);        // the next touch of ours is for the game's own buttons under it
    u32 OnlineTradeOfferKey(void);          // the partner's Pokémon there: another one, another number
    // 07 waits on the player with the game's cursor in the party: its slot (0-5, the game's order), else -1 (also while the
    // game's window is up over the box). OnlineFlow.cpp moves it as 07 draws the party (TradePartyStep).
    int OnlineTradePartySlot(void);
    // Drawing thread, from BattleTreeOnScreen (the Panel's callback): 07-11 and the previews.
    bool OnlineTradeOnScreen(const CTRPluginFramework::Screen &screen);
    std::string OnlineTradeStatus(void);
}
