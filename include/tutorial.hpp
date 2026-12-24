#pragma once

#include "game.hpp"

// Play starts the tutorial until Settings::tutorialState is set (backlog N1, milestone M20).
void startTutorial(Game& game);
void startTutorialAt(Game& game, TutorialStep step); // sandbox: a fresh run at one of its steps
// Health the tutorial Boss cannot go below yet: it must live to teach its QTE.
auto tutorialBossFloor(const Game& game) -> int32_t;
// Returns true while a dialog freezes the run; the caller skips the rest of the frame.
auto updateTutorial(Game& game, float deltaTime) -> bool;
auto tutorialDialog(const Game& game) -> std::string;
auto tutorialObjective(const Game& game) -> const char*;
