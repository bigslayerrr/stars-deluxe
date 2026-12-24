#pragma once

#include <string>

#include <3ds/types.h>

namespace OneScreen
{
    // Following Pokémon (research probe). FollowerGameTick runs once per game frame on the game
    // thread (from the GameEventManager::Main hook); FollowerCommand is "follow ..." from the command file.
    void FollowerGameTick(u32 eventManager);
    std::string FollowerCommand(const std::string &args);
    // Once per plugin frame: a line for the log when the safety net did something, else "".
    std::string FollowerFrameLog(void);
    std::string StartFollowerHooks(void);   // at plugin start, before the game's code is first run
    // Following Pokémon on or off (Options, [display] follower). live: switched while playing, so
    // it goes back into / comes out of its ball; at boot it just appears with the field.
    void FollowerSetEnabled(bool on, bool live);
    bool FollowerEnabled(void);
    // The switches (Settings: follower_safety, follower_ball, follower_fainted); see FollowerRules.hpp.
    void FollowerSetOptions(bool safety, bool ball, bool skipFainted);
    // Called from the field script Update hook (game thread): true while the follower's model is
    // loading, tearing down or still out, so the script waits a frame (the freeze of 14 Dec).
    bool FollowerHoldScript(void);
    // Game thread, after FollowerGameTick: an event has begun and our model isn't gone yet, so it waits a few frames.
    bool FollowerHoldEvents(u32 eventManager);
    // The follower's (or story actor's) own model load is running now (game thread), so a
    // CreateModel call is ours, not a scene's (Encounters.cpp's beast model shim leaves it alone).
    bool FollowerLoadingModel(void);

    // Scripted actor (set by the field's scripts): while on, the follower's model slot shows `species` at a
    // spot the event sets instead of following (loaded even with following Pokémon off; the
    // lead comes back after). Like the follower it only lives in the quiet field: any game event
    // (a battle) unloads it first. Positions are world units (Where), yaw in degrees as Where's.
    void FollowerActorSet(u16 species, u8 form, bool shiny);
    void FollowerActorPlace(float x, float y, float z, float yawDeg);
    // Glide to (x, z) over `seconds`, facing the way it goes, running; then it faces yawDeg.
    void FollowerActorMove(float x, float z, float seconds, float yawDeg);
    void FollowerActorVisible(bool on);
    bool FollowerActorShown(void);     // loaded, shown and placed at least once
    bool FollowerActorMoving(void);
    void FollowerActorClear(void);
    std::string FollowerActorStatus(void);
    // The game's scene manager pointer (s_game->offsets.sceneManager), for the Festival Plaza check.
    void FollowerSetSceneManager(u32 sceneManager);
}
