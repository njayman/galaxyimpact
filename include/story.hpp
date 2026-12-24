#pragma once

#include "game.hpp"
#include <span>

// The story round the game: Control, the voice on the radio, sends a courier ship off from Earth
// (GameState::STORY), talks it through the tutorial, and loses it when a tentacle takes it. After
// the Banished falls it finds the ship again (GameState::ENDING).

struct StoryLine
{
    float at = 0; // seconds into the scene
    const char* text = "";
    float signal = 1;   // 0 noise .. 1 clear
    bool wait = false;  // nothing moves while it is spoken, so a click may jump to the next line
};

// Times in seconds. Launch:
constexpr float launchIgnition = 16.2F;
constexpr float launchLiftOff = 17.8F;
constexpr float launchClimb = 8.0F; // from the pad to the edge of space
constexpr float launchEnd = 31.0F;
constexpr float launchPadDrop = 0.15F; // the ship on the pad, in view heights below the middle
constexpr std::array<StoryLine, 7> launchLines{
    StoryLine{.at = 1.2F, .text = "Control to Courier Three. Your cargo is sealed and you are cleared for launch.", .wait = true},
    StoryLine{.at = 6.2F, .text = "Be careful out there. The last two ships we sent this way went missing.", .wait = true},
    StoryLine{.at = 11.0F, .text = "So this time the delivery ship carries a weapon. I hope you never need it.", .wait = true},
    StoryLine{.at = 15.4F, .text = "Engines hot. Three. Two. One."},
    StoryLine{.at = launchLiftOff, .text = "Lift-off!"},
    StoryLine{.at = 20.4F, .text = "Through the clouds. Hold her steady."},
    StoryLine{.at = 25.4F, .text = "You are clear of the atmosphere. Nothing ahead of you now but space."},
};

// The tentacle takes the ship:
constexpr float takenTear = 4.2F; // a portal opens
constexpr float takenReach = 6.4F;
constexpr float takenGrab = 6.9F;
constexpr float takenPull = 9.6F; // it stops holding on
constexpr float takenGone = 10.6F;
constexpr float takenBlack = 11.8F;
constexpr float takenEnd = 15.2F;
constexpr std::array<StoryLine, 5> takenLines{
    StoryLine{.at = 0.4F, .text = "You got it! Good flying, Courier Three. Let us bring you home."},
    StoryLine{.at = 4.6F, .text = "Wait. Another one is opening, right beside you. Get out of there!"},
    StoryLine{.at = 7.2F, .text = "What is that? Full power! Pull away!", .signal = 0.8F},
    StoryLine{.at = 9.4F, .text = "Courier Three! I am losing you! Courier Three, answer me!", .signal = 0.65F},
    StoryLine{.at = 12.0F, .text = "Courier Three, do you read? Courier Three...", .signal = 0.35F},
};
constexpr Vector2 takenPortal{.x = 430.0F, .y = -210.0F}; // from the ship

// And the way home:
constexpr float endingTurn = 18.6F; // the ship turns to the course it was sent
constexpr float endingGo = 19.8F;
constexpr float endingEarth = 22.0F;
constexpr float endingThanks = 27.0F;
constexpr float endingDuration = 45.0F;
constexpr std::array<StoryLine, 6> endingLines{
    StoryLine{.at = 2.4F, .text = "...anyone out there? This is Control, on every channel...", .signal = 0.5F, .wait = true},
    StoryLine{.at = 6.4F, .text = "Courier Three? Is that really you? Where have you been?", .signal = 0.85F, .wait = true},
    StoryLine{.at = 10.4F, .text = "We lost you the day you launched. I never stopped calling.", .wait = true},
    StoryLine{.at = 14.6F, .text = "You can tell me later. I am sending you the coordinates. Come home."},
    StoryLine{.at = endingGo, .text = ""},
    StoryLine{.at = 23.4F, .text = "Welcome back, Courier Three."},
};

constexpr float commsLettersPerSecond = 55.0F; // the pace of Control's voice

auto storyLineAt(std::span<const StoryLine> lines, float timer) -> const StoryLine*; // nullptr before the first

void beginLaunch(Game& game);  // the whole story, from the pad: then the tutorial
void updateLaunch(Game& game, float deltaTime);
void beginEnding(Game& game);
void updateEnding(Game& game, float deltaTime);
