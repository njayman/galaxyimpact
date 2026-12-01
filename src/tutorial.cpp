#include "tutorial.hpp"

#include "entities/boss.hpp"
#include "entities/enemy.hpp"
#include "raymath.h"
#include "settings.hpp"
#include "update.hpp"

#include <algorithm>
#include <array>

namespace
{
constexpr float moveDistance = 260;  // how far the Move step wants the ship to travel
constexpr float aheadDistance = 260; // scripted drones spawn this far in front of the ship
constexpr float spawnGap = 1.0F;     // seconds between Level step drones
constexpr float qteRetryGap = 1.5F;  // seconds before a missed Boss QTE is forced again
constexpr float settleGap = 0.6F;   // seconds an action is left to finish before the next dialog
constexpr int32_t drifterKind = 0;   // enemyKinds[0]
constexpr float minibossHealthFrac = 0.35F; // the tutorial miniboss is weak and is not a main boss
constexpr float sniperDistance = 420;       // the Qte lesson's Sniper starts this far from the ship

constexpr std::array<TutorialStep, 11> order{
    TutorialStep::Welcome, TutorialStep::Move,   TutorialStep::Shoot, TutorialStep::Level,
    TutorialStep::Upgrade, TutorialStep::Shield, TutorialStep::Dash,  TutorialStep::Parry,
    TutorialStep::Qte,     TutorialStep::Boss,   TutorialStep::Done};

auto targetAlive(const Game& game) -> bool
{
    return std::any_of(game.run.enemies.begin(), game.run.enemies.end(),
                       [&](const Enemy& e) { return e.active && e.id == game.tutorial.targetId; });
}

// One drone at a time, in front of the ship. Returns its id, or 0 when none could spawn.
auto spawnDrone(Game& game) -> uint32_t
{
    const size_t before = game.run.enemies.size();
    const Vector2 pos = Vector2Add(game.run.player.position, Vector2{.x = 0, .y = -aheadDistance});
    spawnEnemyAt(game, drifterKind, pos);
    return game.run.enemies.size() > before ? game.run.enemies.back().id : 0;
}

auto spawnSniper(Game& game) -> uint32_t
{
    const size_t before = game.run.enemies.size();
    const Vector2 pos = Vector2Add(game.run.player.position, Vector2{.x = 0, .y = -sniperDistance});
    spawnEnemyAt(game, enemyKindSniper, pos);
    return game.run.enemies.size() > before ? game.run.enemies.back().id : 0;
}

// Hand-holding: the Sniper's next shot is forced, so the lesson repeats until it is answered.
void forceSniperShot(Game& game, TutorialState& t)
{
    const auto sniper = std::ranges::find_if(game.run.enemies, [&](const Enemy& e)
                                             { return e.active && e.id == t.targetId; });
    if (sniper == game.run.enemies.end())
    {
        t.targetId = spawnSniper(game);
        return;
    }
    sniper->stateTimer = 0;
    game.run.sniperEventCooldown = 0;
}

auto droneAlive(const Game& game) -> bool
{
    return std::any_of(game.run.enemies.begin(), game.run.enemies.end(),
                       [](const Enemy& e) { return e.active && e.kind == drifterKind; });
}

void enterAction(Game& game)
{
    auto& t = game.tutorial;
    const Player& p = game.run.player;
    t.timer = 0;
    t.prevShield = p.shieldActive;
    t.prevDash = p.dashing;
    t.prevCombo = p.dashing && p.shieldActive;
    switch (t.step)
    {
    case TutorialStep::Move:
        t.start = p.position;
        break;
    case TutorialStep::Shoot:
        t.targetId = spawnDrone(game);
        break;
    case TutorialStep::Level:
        t.startLevel = game.run.level;
        t.spawnCooldown = 0;
        break;
    case TutorialStep::Qte:
        t.targetId = spawnSniper(game);
        t.qteRetry = 0;
        break;
    case TutorialStep::Boss:
        spawnMiniboss(game);
        if (!game.run.bosses.empty())
        {
            Boss& boss = game.run.bosses.front();
            boss.moveset = {BossAttack::Barrage};
            boss.attack = BossAttack::Barrage;
            boss.health = static_cast<int>(static_cast<float>(boss.maxHealth) * minibossHealthFrac);
            boss.maxHealth = std::max(1, boss.health);
        }
        break;
    default:
        break;
    }
}

// Moves to the next step's dialog. Steps without an action (Welcome, Upgrade) run straight on.
void nextStep(Game& game)
{
    auto& t = game.tutorial;
    const auto idx = std::find(order.begin(), order.end(), t.step) - order.begin();
    t.step = order.at(static_cast<size_t>(idx) + 1);
    t.dialog = true;
    t.timer = 0;
    t.completed = false;
    t.settle = 0;
}

void finishTutorial(Game& game)
{
    game.tutorial.active = false;
    game.resources.settings.tutorialState = 1;
    saveSettings(game.resources.settings);
    game.state = GameState::TITLE;
    game.menuIndex = 0;
}

// The action's condition is met: the next dialog waits until the ship has finished it.
void complete(Game& game)
{
    game.tutorial.completed = true;
    game.tutorial.settle = 0;
}

auto actionSettled(const Game& game) -> bool
{
    const Player& p = game.run.player;
    return !p.dashing && !p.shieldActive && !bossQteActive(game) && game.run.qteEnemyId < 0 &&
           game.run.qtePrompt == QtePrompt::None && game.run.qteFinisherPhase == 0;
}

// Completes the current action step when its condition is met. Edge-based steps need a fresh
// press, so a key already held through the dialog cannot pass a step.
void checkAction(Game& game, float deltaTime)
{
    auto& t = game.tutorial;
    if (t.completed)
    {
        t.settle += deltaTime;
        if (t.settle >= settleGap && actionSettled(game))
        {
            nextStep(game);
        }
        return;
    }
    const Player& p = game.run.player;
    const bool combo = p.dashing && p.shieldActive;
    const bool shieldRise = p.shieldActive && !t.prevShield;
    const bool dashRise = p.dashing && !t.prevDash;
    const bool comboRise = combo && !t.prevCombo;
    t.prevShield = p.shieldActive;
    t.prevDash = p.dashing;
    t.prevCombo = combo;

    switch (t.step)
    {
    case TutorialStep::Move:
        if (Vector2Distance(p.position, t.start) >= moveDistance)
        {
            complete(game);
        }
        break;
    case TutorialStep::Shoot:
        if (!targetAlive(game))
        {
            complete(game);
        }
        break;
    case TutorialStep::Level:
        if (game.run.level > t.startLevel)
        {
            complete(game); // the level-up card screen has already run and been answered
            break;
        }
        t.spawnCooldown -= deltaTime;
        if (!droneAlive(game) && t.spawnCooldown <= 0)
        {
            if (t.droneOut)
            {
                // Easy: the first drone's death tops the XP bar up. Its orbs are not chased.
                game.run.xp = std::max(game.run.xp, game.run.xpToNext);
                t.droneOut = false;
            }
            else
            {
                t.droneOut = spawnDrone(game) != 0;
                t.spawnCooldown = spawnGap;
            }
        }
        break;
    case TutorialStep::Shield:
        if (shieldRise)
        {
            complete(game);
        }
        break;
    case TutorialStep::Dash:
        if (dashRise)
        {
            complete(game);
        }
        break;
    case TutorialStep::Parry:
        if (comboRise)
        {
            complete(game);
        }
        break;
    case TutorialStep::Qte:
        if (game.run.qteChainLive && game.run.qteEnemyId >= 0)
        {
            complete(game); // first correct answer: the lesson is taught
            break;
        }
        t.qteRetry -= deltaTime;
        if (game.run.qteEnemyId < 0 && game.run.sniperEventPhase == 0 && t.qteRetry <= 0)
        {
            forceSniperShot(game, t);
            t.qteRetry = qteRetryGap;
        }
        break;
    case TutorialStep::Boss:
        if (game.run.bosses.empty())
        {
            complete(game);
        }
        break;
    default:
        break;
    }
}
} // namespace

void startTutorial(Game& game)
{
    game.tutorial = TutorialState{.active = true, .start = game.run.player.position};
}

auto updateTutorial(Game& game, float deltaTime) -> bool
{
    auto& t = game.tutorial;
    if (!t.active)
    {
        return false;
    }

    if (IsKeyPressed(KEY_ESCAPE) || pausePressed(game))
    {
        game.state = GameState::PAUSED; // the pause menu offers only resume, restart or exit
        game.menuIndex = 0;
        return true;
    }

    if (t.dialog)
    {
        const bool next = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
                          IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
        if (next)
        {
            if (t.step == TutorialStep::Done)
            {
                finishTutorial(game);
                return true;
            }
            t.dialog = false;
            if (t.step == TutorialStep::Welcome || t.step == TutorialStep::Upgrade)
            {
                nextStep(game); // dialog-only steps
            }
            else
            {
                enterAction(game);
            }
        }
        return true;
    }

    t.timer += deltaTime;
    checkAction(game, deltaTime);
    return t.dialog;
}

auto tutorialDialog(const Game& game) -> std::string
{
    const bool touch = touchInputActive(game);
    switch (game.tutorial.step)
    {
    case TutorialStep::Welcome:
        return "Welcome, pilot. Nothing can hurt you here. Follow the prompts.";
    case TutorialStep::Move:
        return touch ? "Move your ship with the Left Stick. Fly a short way to continue."
                     : "Move your ship with WASD. Fly a short way to continue.";
    case TutorialStep::Shoot:
        return "Your weapons fire on their own. A drone is ahead.";
    case TutorialStep::Level:
        return "Destroy drones to gain XP. Fill the bar to level up.";
    case TutorialStep::Upgrade:
        return "Each level-up offers 3 cards. A weapon card adds a new weapon while a slot is free,\n"
               "or raises one you own up to its max level. Some cards are passives that help your ship.\n"
               "Raise a weapon to level 3 with its linked passive also at level 3, and an evolve\n"
               "card can appear on level up to turn it into a stronger weapon.";
    case TutorialStep::Shield:
        return touch ? "Hold a Shield button to raise your shield. It blocks damage."
                     : "Hold Right Click to raise your shield. It blocks damage.";
    case TutorialStep::Dash:
        return touch ? "Tap a Dash button to dash." : "Left Click dashes.";
    case TutorialStep::Parry:
        return "Dash and shield at the same time to parry.";
    case TutorialStep::Qte:
        return "A Sniper is lining up a shot. Answer its prompt before the line goes live.";
    case TutorialStep::Boss:
        return "A miniboss is here. Destroy it.";
    case TutorialStep::Done:
        return "Tutorial complete. Good flying, pilot.";
    }
    return "";
}

auto tutorialObjective(const Game& game) -> const char*
{
    const bool touch = touchInputActive(game);
    switch (game.tutorial.step)
    {
    case TutorialStep::Move:
        return touch ? "Move with the Left Stick" : "Move with WASD";
    case TutorialStep::Shoot:
        return "Destroy the drone";
    case TutorialStep::Level:
        return "Destroy drones until you level up";
    case TutorialStep::Shield:
        return touch ? "Hold a Shield button" : "Hold Right Click to shield";
    case TutorialStep::Dash:
        return touch ? "Tap a Dash button" : "Left Click to dash";
    case TutorialStep::Parry:
        return "Dash and shield together";
    case TutorialStep::Qte:
        return "Answer the Sniper prompt";
    case TutorialStep::Boss:
        return "Destroy the miniboss";
    default:
        return "";
    }
}
