#include "tutorial.hpp"

#include "entities/boss.hpp"
#include "entities/enemy.hpp"
#include "raymath.h"
#include "settings.hpp"
#include "story.hpp"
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
constexpr float bossHealthFrac = 0.45F;     // the tutorial Boss is weak and is not a main boss
constexpr float bossRamsAt = 0.55F;         // health share where it starts to ram: it cannot die before its lesson
constexpr float bossRamFloor = 0.25F;       // and the QTE's finisher leaves it this much
constexpr float ramReach = 300.0F;          // a ram starts from near enough to reach the ship
constexpr float enemyArrival = 1.1F;        // seconds from a tear opening to what comes out of it
constexpr float bossArrival = 2.0F;
constexpr float lettersShown = 1000.0F;     // `spoken` once the player has asked for the whole line
constexpr float sniperDistance = 420;       // the Qte lesson's Sniper starts this far from the ship

constexpr std::array<TutorialStep, 17> order{
    TutorialStep::Welcome, TutorialStep::Move,   TutorialStep::Rocks,  TutorialStep::Shoot,  TutorialStep::Level, TutorialStep::Upgrade,
    TutorialStep::Pickup,  TutorialStep::Shield, TutorialStep::Dash,   TutorialStep::Parry, TutorialStep::Dodge,
    TutorialStep::Nerve,   TutorialStep::Qte,    TutorialStep::Boss,   TutorialStep::BossQte,
    TutorialStep::BossEnd, TutorialStep::Taken};

auto targetAlive(const Game& game) -> bool
{
    return std::any_of(game.run.enemies.begin(), game.run.enemies.end(),
                       [&](const Enemy& e) { return e.active && e.id == game.tutorial.targetId; });
}

void openTear(TutorialState& t, Vector2 at, float radius, float life)
{
    t.tears.at(t.nextTear) = TutorialTear{.at = at, .radius = radius, .life = life};
    t.nextTear = (t.nextTear + 1) % t.tears.size();
}

// One enemy in front of the ship, out of a tear. Returns its id, or 0 when none could spawn.
auto spawnAhead(Game& game, int32_t kind, float distance, float side = 0) -> uint32_t
{
    const size_t before = game.run.enemies.size();
    const Vector2 at = Vector2Add(game.run.player.position, Vector2{.x = side, .y = -distance});
    openTear(game.tutorial, at, 44.0F, 1.6F);
    spawnEnemyAt(game, kind, at);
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

// Rocks drifting across in front of the ship, for the Rocks step.
void spawnRocks(Game& game)
{
    const Vector2 ship = game.run.player.position;
    for (const Vector2 at : {Vector2{.x = -150, .y = -230}, Vector2{.x = 30, .y = -300}, Vector2{.x = 190, .y = -210}})
    {
        game.run.asteroids.push_back(Asteroid{.position = Vector2Add(ship, at),
                                              .velocity = Vector2{.x = at.x > 0 ? -0.5F : 0.5F, .y = 0.2F},
                                              .radius = asteroidRadius(AsteroidTier::Small),
                                              .tier = AsteroidTier::Small,
                                              .active = true});
    }
}

// The Boss comes out of its tear where the ship can see it.
void bringBoss(Game& game)
{
    auto& t = game.tutorial;
    spawnMiniboss(game);
    if (game.run.bosses.empty())
    {
        return;
    }
    Boss& boss = game.run.bosses.front();
    boss.position = Vector2Subtract(t.start, Vector2Scale(boss.size, 0.5F));
    boss.moveset = {BossAttack::Barrage};
    boss.attack = BossAttack::Barrage;
    boss.maxHealth = std::max(1, static_cast<int32_t>(static_cast<float>(boss.maxHealth) * bossHealthFrac));
    boss.health = boss.maxHealth;
}

// It rams until the ship has answered a whole QTE.
void updateBossRam(Game& game, TutorialState& t, float deltaTime)
{
    if (game.run.bosses.empty())
    {
        complete(game);
        return;
    }
    Boss& boss = game.run.bosses.front();
    if (boss.qteStunTimer > 0)
    {
        t.settle = settleGap; // it hangs stunned: say so at once
        t.completed = true;
        return;
    }
    if (bossQteActive(game.run))
    {
        t.qteRetry = qteRetryGap;
        return;
    }
    t.qteRetry -= deltaTime;
    if (t.qteRetry > 0)
    {
        return;
    }
    const Vector2 center = Vector2Add(boss.position, Vector2Scale(boss.size, 0.5F));
    const Vector2 out = Vector2Subtract(center, game.run.player.position);
    if (const float reach = ramReach + boss.size.x / 2; Vector2Length(out) > reach)
    {
        // too far to reach the ship: it closes in first
        boss.position = Vector2Subtract(boss.position, Vector2Scale(Vector2Normalize(out), 380.0F * deltaTime));
        return;
    }
    game.run.qteCooldowns.fill(0);
    forceBossAttack(game, boss, BossAttack::ChargeDash);
    boss.sandboxForcedRush = true; // its QTE starts whatever its health
    t.qteRetry = bossWindupDuration(BossAttack::ChargeDash) + 2.5F;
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
    case TutorialStep::Rocks:
        t.startScore = game.run.score;
        break;
    case TutorialStep::Shoot:
        t.targetId = targetAlive(game) ? t.targetId : spawnDrone(game);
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
    case TutorialStep::BossQte:
        t.qteRetry = 0;
        break;
    default:
        break;
    }
}

// Opens the current step on its dialog; what comes out of a tear arrives before it is spoken of.
void beginStep(Game& game)
{
    auto& t = game.tutorial;
    const Vector2 ship = game.run.player.position;
    t.dialog = t.step != TutorialStep::Taken;
    t.timer = 0;
    t.spoken = 0;
    t.completed = false;
    t.settle = 0;
    t.arrival = 0;
    if (t.step == TutorialStep::Rocks)
    {
        spawnRocks(game);
    }
    else if (t.step == TutorialStep::Shoot)
    {
        t.arrival = enemyArrival;
        t.start = Vector2Add(ship, Vector2{.x = 0, .y = -aheadDistance});
        openTear(t, t.start, 60.0F, enemyArrival + 1.4F);
    }
    else if (t.step == TutorialStep::Boss)
    {
        t.arrival = bossArrival;
        t.start = Vector2Add(ship, Vector2{.x = 0, .y = -300.0F});
        openTear(t, t.start, 150.0F, bossArrival + 1.6F);
        playSFX(game, game.resources.sounds.bossWindUp);
    }
}

void nextStep(Game& game)
{
    auto& t = game.tutorial;
    const auto idx = std::ranges::find(order, t.step) - order.begin();
    t.step = order.at(static_cast<size_t>(idx) + 1);
    beginStep(game);
}

// The hole is open: out it comes, and then the run freezes on what Control has to say.
void updateArrival(Game& game, float deltaTime)
{
    auto& t = game.tutorial;
    const float before = t.arrival;
    t.arrival -= deltaTime;
    const float out = t.step == TutorialStep::Boss ? 0.9F : 0.05F; // a drone would be shot before it is spoken of
    if (before > out && t.arrival <= out)
    {
        if (t.step == TutorialStep::Boss)
        {
            bringBoss(game);
        }
        else
        {
            const size_t count = game.run.enemies.size();
            spawnEnemyAt(game, drifterKind, t.start);
            t.targetId = game.run.enemies.size() > count ? game.run.enemies.back().id : 0;
        }
    }
}

// The dark after the tentacle: the real run begins, and there is nobody on the radio.
void finishTutorial(Game& game)
{
    if (!game.sandbox)
    {
        game.resources.settings.tutorialState = 1;
        saveSettings(game.resources.settings);
    }
    resetRun(game);
    game.run.fadeIn = 1.8F;
    game.state = GameState::GAMEPLAY;
}

// The cutscene that ends it (times in story.hpp). True once the ship is no longer the player's.
auto updateTaken(Game& game, float deltaTime) -> bool
{
    auto& t = game.tutorial;
    auto& run = game.run;
    Player& ship = run.player;
    const float before = t.timer - deltaTime;
    const auto passed = [&](float at) { return before < at && t.timer >= at; };
    if (t.timer < takenTear)
    {
        return false;
    }
    if (passed(takenTear))
    {
        run.qteAimDir = aimAtMouse(game);
        run.qteAimHeld = true;
        clearQtePlayerPose(ship);
        ship.velocity = Vector2{};
        t.start = ship.position;
        t.shipRadius = ship.radius;
        openTear(t, Vector2Add(t.start, takenPortal), 105.0F, takenGone - takenTear + 0.9F);
        playSFX(game, game.resources.sounds.bossWindUp);
    }
    if (passed(takenGrab))
    {
        playSFX(game, game.resources.sounds.squishHit);
    }
    if (passed(takenPull))
    {
        playSFX(game, game.resources.sounds.nerveFizzle);
    }

    const auto smooth = [](float x)
    {
        x = std::clamp(x, 0.0F, 1.0F);
        return x * x * (3.0F - 2.0F * x);
    };
    // It turns its back on the hole and burns; the tentacle wins ground, then all of it.
    const Vector2 portal = Vector2Add(t.start, takenPortal);
    const Vector2 away = Vector2Normalize(Vector2Negate(takenPortal));
    run.qteAimDir = Vector2Normalize(Vector2Lerp(run.qteAimDir, away, std::min(1.0F, 5.0F * deltaTime)));
    const float held = std::max(0.0F, t.timer - takenGrab);
    const float strain = std::min(1.0F, held / 0.4F);
    const float ground = 0.34F * smooth(held / (takenPull - takenGrab)) + 0.035F * strain * std::sin(held * 5.0F);
    const float in = std::clamp((t.timer - takenPull) / (takenGone - takenPull), 0.0F, 1.0F);
    const Vector2 out = Vector2Scale(takenPortal, -(1.0F - std::max(0.0F, ground)) * (1.0F - in * in));
    ship.position = Vector2Add(portal, Vector2Rotate(out, 3.6F * in * in));
    if (in > 0)
    {
        run.qteAimDir = Vector2Rotate(away, 9.0F * in * in);
        ship.radius = t.shipRadius * std::max(0.02F, 1.0F - in * in);
    }
    for (auto& bullet : run.bullets)
    {
        bullet.position = Vector2Add(bullet.position, Vector2Scale(bullet.velocity, 60.0F * deltaTime)); // fly on out
    }
    // Whatever drifts loose goes with it.
    const float loose = 1.0F - std::exp(-2.2F * deltaTime);
    for (auto& pickup : run.pickups)
    {
        pickup.position = Vector2Lerp(pickup.position, portal, loose);
        pickup.active = pickup.active && Vector2Distance(pickup.position, portal) > 40.0F;
    }
    for (auto& rock : run.asteroids)
    {
        rock.position = Vector2Lerp(rock.position, portal, loose);
        rock.active = rock.active && Vector2Distance(rock.position, portal) > 40.0F;
    }

    if (t.timer >= takenEnd)
    {
        finishTutorial(game);
    }
    return true;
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
    case TutorialStep::Rocks:
        if (game.run.score > t.startScore)
        {
            complete(game);
        }
        else if (std::ranges::none_of(game.run.asteroids, [](const Asteroid& rock) { return rock.active; }))
        {
            spawnRocks(game); // rammed or lost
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
        if (game.run.bosses.empty() || game.run.bosses.front().health <= tutorialBossFloor(game))
        {
            complete(game);
        }
        break;
    case TutorialStep::BossQte:
        updateBossRam(game, t, deltaTime);
        break;
    case TutorialStep::BossEnd:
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
    const Vector2 ship = game.run.player.position;
    game.tutorial = TutorialState{.active = true, .start = ship, .home = ship};
}

void startTutorialAt(Game& game, TutorialStep step)
{
    resetRun(game);
    startTutorial(game);
    game.tutorial.step = step;
    beginStep(game);
    game.state = GameState::GAMEPLAY;
}

auto tutorialBossFloor(const Game& game) -> int32_t
{
    if (!game.tutorial.active || game.run.bosses.empty())
    {
        return 0;
    }
    const auto share = [&](float frac) { return static_cast<int32_t>(static_cast<float>(game.run.bosses.front().maxHealth) * frac); };
    if (game.tutorial.step == TutorialStep::Boss)
    {
        return share(bossRamsAt);
    }
    return game.tutorial.step == TutorialStep::BossQte ? share(bossRamFloor) : 0;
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

    if (t.arrival > 0)
    {
        for (auto& tear : t.tears)
        {
            tear.age += deltaTime;
        }
        updateArrival(game, deltaTime);
        return false;
    }

    if (t.dialog)
    {
        t.spoken += deltaTime;
        const bool next = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
                          IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
        if (next)
        {
            if (t.spoken * commsLettersPerSecond < static_cast<float>(tutorialDialog(game).size()))
            {
                t.spoken = lettersShown; // the first press only hurries the words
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

    for (auto& tear : t.tears)
    {
        tear.age += deltaTime;
    }
    t.timer += deltaTime;
    if (t.step == TutorialStep::Taken)
    {
        return updateTaken(game, deltaTime);
    }
    checkAction(game, deltaTime);
    return t.dialog && t.arrival <= 0;
}

auto tutorialDialog(const Game& game) -> std::string
{
    const bool touch = touchInputActive(game);
    switch (game.tutorial.step)
    {
    case TutorialStep::Welcome:
        return "It is a long way to the drop, Courier Three. Let us test the ship while you are close to home.\n"
               "I hold your hull together from here, so nothing can hurt you yet.";
    case TutorialStep::Move:
        return touch ? "Engines first. Steer with the Left Stick, and fly a short way."
                     : "Engines first. Steer with WASD, and fly a short way.";
    case TutorialStep::Rocks:
        return "Space has its hazards. Rocks drift out here, and they hit hard.\n"
               "Your weapon fires on its own. Aim it at one and break it up.";
    case TutorialStep::Shoot:
        return "Hold on. Something just came out of nowhere. How did this get here?\n"
               "Our Solar System is billions of light years from the infamous galaxies.\n"
               "It is not friendly. Shoot it down.";
    case TutorialStep::Level:
        return "More are coming through. What they leave behind is XP: it feeds your ship.\n"
               "Fill the bar at the top to level up.";
    case TutorialStep::Upgrade:
        return "Each level-up offers a few cards. A weapon card adds a new weapon while a slot is free,\n"
               "or raises one you own up to its max level. Some cards are passives that help your ship.\n"
               "Raise a weapon and its linked passive to level 3, and an evolve card can appear, once you\n"
               "own that evolution in the Skill Tree. Achievements earn the points to spend there.";
    case TutorialStep::Pickup:
        return "They drop useful things too. Fly over the shield\n"
               "on your right: it blocks one hit for you.\n"
               "Stay off the ones pulsing red: they blind you or speed up every enemy.";
    case TutorialStep::Shield:
        return touch ? "You have a shield of your own. Hold a Shield button: it blocks damage.\n"
                       "Shield and dash share two charges, which refill on their own."
                     : "You have a shield of your own. Hold Right Click: it blocks damage.\n"
                       "Shield and dash share two charges, which refill on their own.";
    case TutorialStep::Dash:
        return touch ? "And when a shield is not enough, get out of the way. Tap a Dash button."
                     : "And when a shield is not enough, get out of the way. Left Click dashes.";
    case TutorialStep::Parry:
        return "Now both at once: dash and shield together. It takes both charges,\n"
               "and stuns a boss you hit with it.";
    case TutorialStep::Dodge:
        return "Another one is on its way, and this kind charges. Red shapes show where an attack will land.\n"
               "Its lane follows you, then it lunges straight. Move aside as it lunges.";
    case TutorialStep::Nerve:
        return touch ? "Three this time! Kills fill your Nerve, the thin line under your health.\n"
                       "When it is full, hold the Nerve button to fire your ship's burst."
                     : "Three this time! Kills fill your Nerve, the thin line under your health.\n"
                       "When it is full, hold Space to fire your ship's burst.";
    case TutorialStep::Qte:
        return "The next one is a Sniper. Time slows when it fires, and a prompt appears.\n"
               "Answer it before the line goes live.";
    case TutorialStep::Boss:
        return "That is no scout. That is a boss! It has far more health than the rest.\n"
               "Keep moving, dodge its shots and keep your guns on it.\n"
               "Ram it with dash and shield together to stun it.";
    case TutorialStep::BossQte:
        return "It is angry now, and it is going to ram you. Time will slow down.\n"
               "Answer every prompt before its ring closes. Get them all right, and you strike back.\n"
               "Miss one, and it tries again.";
    case TutorialStep::BossEnd:
        return "Perfect! It is stunned, and everything you hit it with hurts more.\n"
               "Finish it!";
    case TutorialStep::Taken:
        break;
    }
    return "";
}

auto tutorialObjective(const Game& game) -> const char*
{
    if (game.tutorial.arrival > 0)
    {
        return "";
    }
    const bool touch = touchInputActive(game);
    switch (game.tutorial.step)
    {
    case TutorialStep::Move:
        return touch ? "Move with the Left Stick" : "Move with WASD";
    case TutorialStep::Rocks:
        return "Break a rock";
    case TutorialStep::Shoot:
        return "Shoot it down";
    case TutorialStep::Level:
        return "Destroy enemies until you level up";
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
        return "Wear the boss down";
    case TutorialStep::BossQte:
        return bossQteActive(game.run) ? "" : "Answer the prompts when it rams";
    case TutorialStep::BossEnd:
        return "Finish the boss";
    default:
        return "";
    }
}
