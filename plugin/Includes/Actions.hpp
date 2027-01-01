#pragma once

#include <string>
#include <vector>

#include <3ds/types.h>

#include "ActionQueue.hpp"

namespace OneScreen
{
    // The action layer in the plugin: runs ActionQueue.hpp's actions against
    // the game. While one runs, the player's keys, circle pad and touch are
    // captured (InputCaptureBegin) and the action's own presses and taps go
    // in after capture; the earlier capture request is restored when it ends.

    // Registers the OSD callback that samples the bottom screen (X menu probe).
    void StartActions(void);

    // Once per frame, from the plugin thread. Log lines are appended to `log`.
    void ActionsUpdate(u32 sceneManager, std::vector<std::string> &log);
    // After the battle menu: an action it started this frame takes its first step now, not next frame.
    void ActionsCatchUp(u32 sceneManager, std::vector<std::string> &log);

    // "action NAME" | "action status" | "action cancel" | "action list" (the
    // part after "action "). False if it isn't one of those.
    bool ActionCommand(const std::string &args, u32 sceneManager, std::vector<std::string> &log);

    bool ActionRunning(void);
    bool ActionSucceeded(void);

    // Starts an action that isn't one of the built-in ones (a plugin screen's
    // own, e.g. Screens/XMenu.cpp). `def` must outlive the run. Same checks
    // and capture as `action NAME`; false (reason logged) if refused.
    bool ActionStart(const ActionDef &def, u32 sceneManager, std::vector<std::string> &log);

    // The bottom-screen probes' latest result (WorldXMenu, WorldXMenuPage2, WorldPartyList),
    // sampled every frame whether or not an action runs.
    u32 ActionProbeFlags(void);
    bool ActionPowerIsBurst(void);
    void ActionSetBurstAllowed(bool necrozma);   // the Mega button seen is Necrozma's Ultra Burst
    // the chooser's held item and the Moves menu's Z list (BattlePowerProbe.hpp).
    void ActionSetPowerHint(const struct BattlePowerHint &hint);
    // Is the game's battle move list up, as just read ([perf] battle_gate); known false: not readable (up is a guess).
    // `list` / `chooser`: the game's list object and the Pokémon it asks (doubles); another while up is a list come up.
    void ActionMoveListUp(bool up, bool known = true, u32 list = 0, u8 chooser = 0);
    void ActionPowerInput(void);          // R, a touch, back from the move details in battle: the button may change
    std::string PowerProbeReport(void);   // test: the battle power button probe

    // Stars Deluxe: Pokémon Refresh's Poké Bean tray is open (its yellow-green strip along the
    // top of the bottom screen, sampled every frame while the scene is Kawaigari).
    void RefreshInputWake(void);
    unsigned RefreshRequest(void);
    void RefreshCancel(unsigned ticket);
    int RefreshAnswer(unsigned ticket, unsigned page, unsigned &bits);
    bool RefreshBeanTrayOpen(void);
    // Its icon is showing: 0 the bean case (top left), 1 back (bottom left), 2 the switch-
    // Pokémon button (bottom right).
    bool RefreshIconShown(int icon);
    // Its "Select the Pokémon you'd like to care for!" picker is up.
    bool RefreshPickerUp(void);
    std::string RefreshDebug(void);
    // Ultra Warp Ride autopilot (test tool): "on", "off", or "" for its status line.
    std::string WarpAutoCommand(const std::string &arg);
    void WarpRideScene(bool inRide);
}
