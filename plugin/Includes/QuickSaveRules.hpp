#pragma once
#include "PcAnywhereRules.hpp"
#include "ActionQueue.hpp"

namespace OneScreen
{
    const u32 WorldSaveAsk = 1u << 19;
    const u32 WorldSaveDone = 1u << 20;  // latched only during our request
    const u32 WorldSaveIdle = 1u << 21;

    inline std::string SaveRefusal(const PcWorld &w, bool pending)
    {
        if (pending) return "already saving";
        if (w.pending) return "the PC is opening";
        const std::string why = PcRefusal(w);
        if (!why.empty()) return why;
        return "";
    }

    // Saving from the open X menu (its own Y, as the player would press it; the native X menu's
    // Save and Y). The field rules that guard pressing X (walking, talking, an event) are the
    // game's own here: its menu is up, and its Y decides whether saving is allowed. The X menu
    // must be up and nothing else running. Before, the native menu closed the game's menu, waited
    // 20 frames and had the quick save press X to open it again (~70-90 frames more).
    inline std::string SaveFromMenuRefusal(const PcWorld &w, bool menuUp, bool pending)
    {
        if (pending) return "already saving";
        if (w.pending) return "the PC is opening";
        if (w.scene.empty()) return "loading";
        if (w.scene != "FieldRo") return "not in the field (scene " + w.scene + ")";
        if (w.actionRunning) return "a plugin action is running";
        if (w.festivalPlaza) return "in Festival Plaza";
        if (!menuUp || w.fieldState != PcFieldMenu) return "the X menu is not up";
        return "";
    }

    // What the notice says when a quick save didn't happen; the reason itself, in the log's words ("refused (...)",
    // "failed (...)"), stays in the log. NotNow: not a place to save (before the adventure is under way, a battle, the
    // boxes, Festival Plaza). Busy: any other refusal (a menu, a talk, an event, the field changing), or a quick save
    // that ended with nothing written (SaveEndNotice): a moment later works. Failed: the save started writing and
    // wasn't confirmed, or a problem was seen while it ran: wait before trying again.
    enum class SaveNotice { NotNow, Busy, Failed };
    inline SaveNotice SaveNoticeFor(const std::string &result)
    {
        static const std::string refused = "refused (";
        if (result.compare(0, refused.size(), refused) != 0) return SaveNotice::Failed;
        const std::string why = result.substr(refused.size());
        for (const char *place : { "loading)", "not in the field (", "in battle)", "the boxes are already open)", "in Festival Plaza)" })
            if (why.compare(0, std::string(place).size(), place) == 0) return SaveNotice::NotNow;
        return SaveNotice::Busy;
    }

    // FieldMenu ReportDraw +0xE9, established by its SaveStart/SaveMain
    // branches (docs/OFFSETS.md). Unknown values never authorize input.
    inline bool SaveAsk(int state, int choice) { return state == 3 && choice == 0xFF; }
    // Answered Yes and not finished: the message before it (4), then SaveMain (5). No reset into that.
    inline bool SaveUnderWay(int state, int choice) { return state == 4 || state == 5 || (state == 3 && choice == 0); }
    inline bool SaveDone(int state) { return state == 6 || state == 7; }
    inline bool SaveError(int state) { return state == 8 || state == 9; }
    struct SaveProgress
    {
        bool asked = false, writing = false, done = false;
        void Observe(int state, int choice)
        {
            if (SaveAsk(state, choice)) asked = true;
            if (asked && state == 5) writing = true;
            if (asked && writing && SaveDone(state)) done = true;
        }
    };
    // A quick save that ran and wasn't confirmed (QuickSaveUpdate). problem: one was seen while it ran (a save error,
    // the scene changed, the save observer didn't match). Failed only then or once the game began writing; otherwise
    // nothing was written (B on the game's prompt, no prompt): Busy.
    inline SaveNotice SaveEndNotice(const SaveProgress &progress, bool problem)
    {
        return problem || progress.writing ? SaveNotice::Failed : SaveNotice::Busy;
    }
    const ActionDef &QuickSaveAction(void);
    // The same from the save question on, started from the open X menu (its Y).
    const ActionDef &QuickSaveFromMenuAction(void);
}
