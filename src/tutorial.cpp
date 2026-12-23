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
constexpr float pickupSide = 260;    // beside the ship, clear of the guns and the objective text
constexpr float spawnGap = 1.0F;     // seconds between Level step drones
constexpr float qteRetryGap = 1.5F;  // seconds before a missed Boss QTE is forced again
constexpr float settleGap = 0.6F;   // seconds an action is left to finish before the next dialog
constexpr int32_t drifterKind = 0;   // enemyKinds[0]
constexpr int32_t chargerKind = 4;   // enemyKinds[4]
static_assert(enemyKinds.at(chargerKind).pattern == EnemyPattern::Charge);
constexpr float minibossHealthFrac = 0.35F; // the tutorial miniboss is weak and is not a main boss
constexpr float sniperDistance = 420;       // the Qte lesson's Sniper starts this far from the ship

constexpr std::array<TutorialStep, 14> order{
    TutorialStep::Welcome, TutorialStep::Move,   TutorialStep::Shoot,  TutorialStep::Level, TutorialStep::Upgrade,
    TutorialStep::Pickup,  TutorialStep::Shield, TutorialStep::Dash,   TutorialStep::Parry, TutorialStep::Dodge,
    TutorialStep::Nerve,   TutorialStep::Qte,    TutorialStep::Boss,   TutorialStep::Done};

auto targetAlive(const Game& game) -> bool
{
    return std::any_of(game.run.enemies.begin(), game.run.enemies.end(),
                       [&](const Enemy& e) { return e.active && e.id == game.tutorial.targetId; });
}

// One enemy in front of the ship. Returns its id, or 0 when none could spawn.
auto spawnAhead(Game& game, int32_t kind, float distance, float side = 0) -> uint32_t
{
    const size_t before = game.run.enemies.size();
    spawnEnemyAt(game, kind, Vector2Add(game.run.player.position, Vector2{.x = side, .y = -distance}));
    return game.run.enemies.size() > before ? game.run.enemies.back().id : 0;
}

auto spawnDrone(Game& game) -> uint32_t { return spawnAhead(game, drifterKind, aheadDistance); }

auto spawnSniper(Game& game) -> uint32_t { return spawnAhead(game, enemyKindSniper, sniperDistance); }

void spawnShieldBeside(GameplayState& run)
{
    spawnPickup(run, Vector2Add(run.player.position, Vector2{.x = pickupSide, .y = 0}), 0, PickupType::Shield);
}

// The action's condition is met: the next dialog waits until the ship has finished it.
void complete(Game& game)
{
    game.tutorial.completed = true;
    game.tutorial.settle = 0;
}

// Lunges until one misses the ship. The guns cannot kill it before that.
void updateDodge(Game& game, TutorialState& t)
{
    const auto charger = std::ranges::find_if(game.run.enemies, [&](const Enemy& e)
                                              { return e.active && e.id == t.targetId; });
    if (charger == game.run.enemies.end())
    {
        t.targetId = spawnAhead(game, chargerKind, sniperDistance);
        t.prevLunge = false;
        t.lungeHit = false;
        return;
    }
    const Player& p = game.run.player;
    charger->health = enemyKinds.at(chargerKind).health * 100;
    if (charger->charging)
    {
        t.lungeHit = (t.prevLunge && t.lungeHit) ||
                     (!p.dashing &&
                      Vector2Distance(p.position, charger->position) <= p.radius + enemyKinds.at(chargerKind).radius);
    }
    else if (t.prevLunge && !t.lungeHit)
    {
        // Lesson over: it must not keep lunging through the next ones.
        spawnKillExplosion(game.run, charger->position, enemyKinds.at(chargerKind).color, 12, 1.0F);
        charger->active = false;
        complete(game);
        return;
    }
    t.prevLunge = charger->charging;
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

auto droneAlive(const GameplayState& run) -> bool
{
    return std::any_of(run.enemies.begin(), run.enemies.end(),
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
    t.prevNerveCharge = false;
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
    case TutorialStep::Pickup:
        game.run.player.shieldStacks = 0; // room for the one it hands over
        spawnShieldBeside(game.run);
        break;
    case TutorialStep::Dodge:
        t.targetId = 0; // updateDodge brings the Charger in
        break;
    case TutorialStep::Nerve:
        for (const float side : {-90.0F, 0.0F, 90.0F})
        {
            spawnAhead(game, drifterKind, sniperDistance, side);
        }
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

auto actionSettled(const GameplayState& run) -> bool
{
    const Player& p = run.player;
    return !p.dashing && !p.shieldActive && !bossQteActive(run) && run.qteEnemyId < 0 &&
           run.qtePrompt == QtePrompt::None && run.qteFinisherPhase == 0;
}

// Completes the current action step when its condition is met. Edge-based steps need a fresh
// press, so a key already held through the dialog cannot pass a step.
void checkAction(Game& game, float deltaTime)
{
    auto& t = game.tutorial;
    if (t.completed)
    {
        t.settle += deltaTime;
        if (t.settle >= settleGap && actionSettled(game.run))
        {
            nextStep(game);
        }
        return;
    }
    Player& p = game.run.player;
    if (!p.dashing && !p.shieldActive)
    {
        p.charges = UpdateConstants::maxCharges; // the last step may have spent both, and a parry needs both
    }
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
        if (!droneAlive(game.run) && t.spawnCooldown <= 0)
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
    case TutorialStep::Pickup:
        if (p.shieldStacks > 0)
        {
            complete(game);
        }
        else if (std::ranges::none_of(game.run.pickups, [](const Pickup& pickup)
                                      { return pickup.active && pickup.type == PickupType::Shield; }))
        {
            spawnShieldBeside(game.run); // it ran out before the ship got there
        }
        break;
    case TutorialStep::Dodge:
        updateDodge(game, t);
        break;
    case TutorialStep::Nerve:
        if (t.prevNerveCharge && !p.nerveCharging && p.nerve <= 0)
        {
            complete(game); // the burst fired; letting go early keeps the meter
            break;
        }
        t.prevNerveCharge = p.nerveCharging;
        p.nerve = UpdateConstants::nerveMax;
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
        return "Each level-up offers a few cards. A weapon card adds a new weapon while a slot is free,\n"
               "or raises one you own up to its max level. Some cards are passives that help your ship.\n"
               "Raise a weapon and its linked passive to level 3, and an evolve card can appear\n"
               "that turns it into a stronger weapon, once you own that evolution in the Skill Tree.";
    case TutorialStep::Pickup:
        return "Enemies and bosses can drop pickups. Fly over the shield\n"
               "on your right: it blocks one hit for you.\n"
               "Stay off the ones pulsing red: they blind you or speed up every enemy.";
    case TutorialStep::Shield:
        return touch ? "Hold a Shield button to raise your shield. It blocks damage.\n"
                       "Shield and dash share two charges, which refill on their own."
                     : "Hold Right Click to raise your shield. It blocks damage.\n"
                       "Shield and dash share two charges, which refill on their own.";
    case TutorialStep::Dash:
        return touch ? "Tap a Dash button to dash." : "Left Click dashes.";
    case TutorialStep::Parry:
        return "Dash and shield at the same time. It takes both charges,\n"
               "and stuns a boss you hit with it.";
    case TutorialStep::Dodge:
        return "Red shapes show where an attack will land. A Charger is coming.\n"
               "Its red lane follows you, then it lunges straight: move aside as it lunges.";
    case TutorialStep::Nerve:
        return touch ? "Kills fill your Nerve, the thin line under your health.\n"
                       "When it is full, hold the Nerve button to fire your ship's burst."
                     : "Kills fill your Nerve, the thin line under your health.\n"
                       "When it is full, hold Space to fire your ship's burst.";
    case TutorialStep::Qte:
        return "A Sniper is lining up a shot. Answer its prompt before the line goes live.";
    case TutorialStep::Boss:
        return "A miniboss is here. Destroy it.";
    case TutorialStep::Done:
        return "Tutorial complete. Good flying, pilot.\n"
               "Achievements earn skill points. Spend them in the Skill Tree on the title screen.";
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
    case TutorialStep::Pickup:
        return "Pick up the shield";
    case TutorialStep::Dodge:
        return "Dodge the Charger's lunge";
    case TutorialStep::Nerve:
        return touch ? "Hold the Nerve button" : "Hold Space";
    case TutorialStep::Qte:
        return "Answer the Sniper prompt";
    case TutorialStep::Boss:
        return "Destroy the miniboss";
    default:
        return "";
    }
}
