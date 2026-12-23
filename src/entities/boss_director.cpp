// M12 adaptive boss director for generic bosses. Instead of a fixed attack loop, the boss mixes
// movement patterns at runtime, weighted toward whichever pattern counters the player's current
// habit (TacticTracker). Whiffed dashes leave it dazed (the punish window), and it escalates at
// 50% and 20% health. Biome bosses keep their own logic and never set usesDirector.
#include "boss_internal.hpp"

#include "raymath.h"
#include "update_constants.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace
{
// Tactic tracker.
constexpr float tacticWindow = 8.0F;          // seconds, time constant of the rolling scores
constexpr float kiteDistance = 650;           // farther than this from the boss counts as kiting
constexpr float campDistance = 260;           // closer than this counts as hugging
constexpr float campSpeedFrac = 0.25F;        // slower than this fraction of top speed: sitting
constexpr float circleAngularSpeed = 0.9F;    // rad/s around the boss that scores a full Circle
constexpr float dashImpulse = 0.17F;          // ~1 dash per 1.5s saturates DashSpam
constexpr float dominanceStart = 0.45F;       // score where a habit starts drawing counters
constexpr float dominanceRange = 0.4F;        // ...and how far above that it is fully dominant

// Pattern weights.
constexpr std::array<float, bossPatternCount> baseWeight{3.0F, 2.0F, 1.5F, 1.5F, 1.0F, 1.5F, 3.0F,
                                                                  3.0F, 2.5F, 3.0F, 3.0F, 3.0F};
constexpr float counterWeight = 4.0F;
constexpr float readTellDuration = 0.7F;

struct Counter
{
    Tactic habit;
    BossPattern pattern;
};
constexpr std::array<Counter, 7> counters{{{Tactic::Kite, BossPattern::Ambush},
                                           {Tactic::Kite, BossPattern::DashChain},
                                           {Tactic::Circle, BossPattern::Zone},
                                           {Tactic::Camp, BossPattern::Pressure},
                                           {Tactic::DashSpam, BossPattern::Feint},
                                           {Tactic::Turtle, BossPattern::Feint},
                                           {Tactic::Turtle, BossPattern::Pressure}}};

// Pattern timings (seconds); all scaled by phaseTimeMult.
constexpr std::array<float, 3> phaseTimeMult{1.0F, 0.85F, 0.7F};
constexpr float hoverDuration = 6.0F;
constexpr float pressureDuration = 4.5F;
constexpr float zoneDuration = 4.0F;
constexpr float pylonDuration = 10.0F;
constexpr float sweepWaitMax = 2.0F; // give up on a busy twin after this long
constexpr float chainDashWindup = 0.55F;
constexpr float chainDashGap = 0.25F;
constexpr float ambushExitDuration = 1.4F;
constexpr float ambushWindup = 0.8F;
constexpr float feintWindup = 1.0F;
constexpr float feintHold = 0.35F;
constexpr float feintMaxWait = 1.2F; // stop waiting out a dash after this long
constexpr float feintStrikeWindup = 0.3F;
constexpr float dazedDuration = 2.2F;
constexpr float phaseInvulnDuration = 1.2F;
constexpr float leadTime = 0.35F; // dashes aim where the player will be this far ahead

// Movement.
constexpr float hoverDistance = 300;
constexpr float pressureDistance = 170;
constexpr float pressureSpeedMult = 1.3F;
constexpr float ambushExitSpeedMult = 1.8F;
constexpr float gapDriftSpeedMult = 0.5F;
constexpr float catchUpSpeedMult = 2.4F; // out of view: straight back in, whatever the pattern

// Damage taken.
constexpr float dazedDamageMult = 1.5F;
constexpr float desperationDamageMult = 1.35F;

// Zone walls.
constexpr int32_t zoneClouds = 5;
constexpr float zoneAhead = 260;
constexpr float zoneSpacing = 75;

// StrafeRun (Saucer Hunter): fly past the player, dropping a line of bullets that drifts inward.
constexpr float strafeLead = 520;      // run starts this far before the player along the line
constexpr float strafeOffset = 230;    // ...and passes this far to the player's side
constexpr float strafeSpeed = 1500;    // units/s during the run
constexpr float strafeLength = 1300;
constexpr float strafeDropInterval = 0.05F;
constexpr float strafeBulletDrift = 55; // u/s; bullets creep toward the run's centerline
constexpr float strafeBulletLife = 3.5F;
constexpr float strafeWindup = 0.45F;
constexpr float strafeSetupMax = 1.6F;  // give up flying to the start point after this long
constexpr float strafeSetupSpeedMult = 2.2F;
constexpr float strafeRecovery = 0.9F;  // hangs still after the last run: the punish window

// BladeToss / BladeCage (SpikedRing Grinder).
constexpr int32_t tossVolleys = 3;
constexpr float tossVolleyGap = 1.1F;
constexpr float tossTell = 0.3F;        // boss flashes this long before each volley
constexpr float tossFanDeg = 22;
constexpr float bladeCurve = 3.7F;      // sideways pull, so the return arc misses the outbound line
constexpr float bladeRadius = 14;
constexpr float plateRadius = 20;
constexpr int32_t bladeHealth = 40;
constexpr int32_t cageSlots = 18;
constexpr int32_t cageGapSlots = 2;
constexpr float cageStartRadius = 400;
constexpr float cageEndRadius = 140;
constexpr float cageCloseTime = 3.0F;
constexpr float cageSpin = 0.8F;        // rad/s
constexpr float cageFlingSpeed = 720;   // u/s once the cage bursts
constexpr float cageDuration = 3.6F;

// Signature patterns only enter the pool for their archetype (sandbox can still force them).
auto signatureAllowed(GameplayState& run, const Boss& boss, BossPattern p) -> bool
{
    if (p >= BossPattern::StrafeRun && !boss.signature)
    {
        return false;
    }
    switch (p)
    {
    case BossPattern::StrafeRun:
        return boss.shape == BossShape::Saucer;
    case BossPattern::BladeToss:
        return boss.shape == BossShape::SpikedRing;
    case BossPattern::BladeCage:
        return boss.shape == BossShape::SpikedRing && boss.phase >= 1;
    case BossPattern::TetherSweep:
        return canStartTetherSweep(run, boss);
    case BossPattern::Pylons:
        return boss.shape == BossShape::Crystal;
    case BossPattern::PlateShed:
        return boss.shape == BossShape::HexPlated && boss.phase >= 1;
    default:
        return true;
    }
}

constexpr float twoPi = 2 * std::numbers::pi_v<float>;

auto randomUnit() -> float { return static_cast<float>(GetRandomValue(0, 10000)) / 10000.0F; }

auto dominance(const GameplayState& run, Tactic habit) -> float
{
    const float s = run.tactics.score.at(static_cast<size_t>(habit));
    return std::clamp((s - dominanceStart) / dominanceRange, 0.0F, 1.0F);
}

auto timeMult(const Boss& boss) -> float { return phaseTimeMult.at(static_cast<size_t>(boss.phase)); }

auto isDashAttack(const Boss& boss) -> bool { return boss.attack == BossAttack::ChargeDash; }

// Where the player is heading, or a sideways guess if they're standing still.
auto playerHeading(const GameplayState& run, Vector2 bossCenter) -> Vector2
{
    const Vector2 v = run.tactics.playerVelocity;
    if (Vector2Length(v) > 30)
    {
        return Vector2Normalize(v);
    }
    const Vector2 away = Vector2Normalize(Vector2Subtract(run.player.position, bossCenter));
    return Vector2{.x = -away.y, .y = away.x};
}

void fireNova(GameplayState& run, Vector2 center, int32_t count)
{
    spawnBlastRing(run, center, 260.0F);
    const float offset = randomUnit() * twoPi;
    for (int32_t i = 0; i < count; i++)
    {
        const float a = offset + static_cast<float>(i) * twoPi / static_cast<float>(count);
        run.bossProjectiles.push_back(BossProjectile{
            .position = center,
            .velocity = Vector2{.x = std::cos(a) * spreadProjSpeed, .y = std::sin(a) * spreadProjSpeed},
            .radius = 7,
            .homing = false,
            .active = true,
            .fromPlayer = false,
            .damage = enemyDamage(run, crossfireProjectileDamage),
            .health = 1});
    }
}

// A barrier across the player's path, bowed round them so circling on runs into it.
void layZoneWall(Game& game, Vector2 bossCenter)
{
    if (game.tutorial.active)
    {
        return; // the tutorial does not teach Zone walls
    }
    const Vector2 heading = playerHeading(game.run, bossCenter);
    for (int32_t i = 0; i < zoneClouds; i++)
    {
        const float turn = (static_cast<float>(i) - static_cast<float>(zoneClouds - 1) / 2) * zoneSpacing / zoneAhead;
        game.run.gasHazards.push_back(GasHazard{.position = Vector2Add(game.run.player.position, Vector2Scale(Vector2Rotate(heading, turn), zoneAhead)),
                                                .radius = static_cast<float>(GetRandomValue(45, 55)),
                                                .seed = static_cast<float>(GetRandomValue(0, 10000)),
                                                .life = UpdateConstants::zoneCloudLife,
                                                .anchored = true});
    }
    playSFX(game, game.resources.sounds.spreadBurst);
}

void issueAttack(Game& game, Boss& boss, BossAttack attack, float windup)
{
    forceBossAttack(game, boss, attack);
    boss.stateTimer = windup * timeMult(boss);
    boss.awaitingAttack = true;
}

void choosePattern(Game& game, Boss& boss, Vector2 bossCenter);

auto makeBlade(const GameplayState& run, Vector2 at) -> BossProjectile
{
    return BossProjectile{.isBlade = true,
                          .position = at,
                          .velocity = Vector2{},
                          .radius = bladeRadius,
                          .homing = false,
                          .active = true,
                          .fromPlayer = false,
                          .damage = enemyDamage(run, crossfireProjectileDamage),
                          .health = bladeHealth};
}

// A fan of boomerang blades: out toward the player, then curving back past the throw point.
void throwBladeVolley(Game& game, const Boss& boss, Vector2 bossCenter)
{
    const Vector2 aim = Vector2Subtract(game.run.player.position, bossCenter);
    throwReturningBlades(game, bossCenter, std::atan2(aim.y, aim.x), Vector2Length(aim) + bladeReachPad, 2 + boss.phase,
                         tossFanDeg, false);
}

// A ring of blades around the player with one gap; it spins, tightens, then bursts outward.
void spawnBladeCage(Game& game)
{
    const Vector2 center = game.run.player.position;
    const int32_t gap = GetRandomValue(0, cageSlots - 1);
    const float spin = GetRandomValue(0, 1) == 0 ? cageSpin : -cageSpin;
    for (int32_t i = 0; i < cageSlots; i++)
    {
        if ((i - gap + cageSlots) % cageSlots < cageGapSlots)
        {
            continue;
        }
        const float angle = static_cast<float>(i) * twoPi / static_cast<float>(cageSlots);
        BossProjectile blade = makeBlade(game.run, Vector2Add(center, Vector2{.x = std::cos(angle) * cageStartRadius,
                                                                          .y = std::sin(angle) * cageStartRadius}));
        blade.orbitCenter = center;
        blade.orbitRadius = cageStartRadius;
        blade.orbitAngle = angle;
        blade.orbitSpin = spin;
        blade.orbitShrink = (cageStartRadius - cageEndRadius) / cageCloseTime;
        blade.orbitTime = cageCloseTime;
        blade.orbitFling = cageFlingSpeed / frameScale;
        blade.life = cageCloseTime + 2.0F;
        game.run.bossProjectiles.push_back(blade);
    }
    playSFX(game, game.resources.sounds.slamBoom);
    triggerShake(game, 6, 0.3F);
}

// Lay out the next run alongside the player, on boss.runSide, in a random direction along it.
void planStrafeRun(const GameplayState& run, Boss& boss)
{
    const float sign = GetRandomValue(0, 1) == 0 ? 1.0F : -1.0F;
    boss.runDir = Vector2{.x = -boss.runSide.y * sign, .y = boss.runSide.x * sign};
    boss.runStart = Vector2Add(Vector2Add(run.player.position, Vector2Scale(boss.runSide, strafeOffset)),
                               Vector2Scale(boss.runDir, -strafeLead));
    boss.runEnd = Vector2Add(boss.runStart, Vector2Scale(boss.runDir, strafeLength));
    boss.runMirrorShift = Vector2Scale(boss.runSide, -2 * strafeOffset);
    boss.patternStep = 1;
    boss.patternTimer = strafeSetupMax;
}

void dropStrafeBullet(GameplayState& run, Vector2 at, Vector2 drift)
{
    run.bossProjectiles.push_back(BossProjectile{.life = strafeBulletLife,
                                                      .position = at,
                                                      .velocity = drift,
                                                      .radius = 7,
                                                      .homing = false,
                                                      .active = true,
                                                      .fromPlayer = false,
                                                      .damage = enemyDamage(run, crossfireProjectileDamage),
                                                      .health = 1});
}

void runStrafe(Game& game, Boss& boss, Vector2 bossCenter, float deltaTime)
{
    switch (boss.patternStep)
    {
    case 1: // fly to the start point
        if (Vector2Distance(bossCenter, boss.runStart) < 80 || boss.patternTimer <= 0)
        {
            boss.position = Vector2Subtract(boss.runStart, Vector2Scale(boss.size, 0.5F));
            boss.patternStep = 2;
            boss.attackTimer = strafeWindup * timeMult(boss);
            boss.runTell = boss.attackTimer; // the lane fills over it
            boss.color = Palette::Crit;
            playSFX(game, game.resources.sounds.bossWindUp);
        }
        break;
    case 2: // telegraph, holding still
        if (boss.attackTimer <= 0)
        {
            boss.patternStep = 3;
            boss.runTravel = 0;
            boss.barrageTimer = 0;
            boss.decoyActive = boss.phase >= 1;
        }
        break;
    case 3: // the run itself
    {
        boss.runTravel += strafeSpeed * deltaTime;
        const Vector2 center = Vector2Add(boss.runStart, Vector2Scale(boss.runDir, boss.runTravel));
        boss.position = Vector2Subtract(center, Vector2Scale(boss.size, 0.5F));
        // The decoy mirrors the run on the player's other side, so the two walls close in.
        boss.decoyCenter = Vector2Add(center, boss.runMirrorShift);

        boss.barrageTimer -= deltaTime;
        if (boss.barrageTimer <= 0)
        {
            boss.barrageTimer = strafeDropInterval;
            const float drift = strafeBulletDrift / frameScale; // projectile velocity is per frame
            dropStrafeBullet(game.run, center, Vector2Scale(boss.runSide, -drift));
            if (boss.decoyActive)
            {
                dropStrafeBullet(game.run, boss.decoyCenter, Vector2Scale(boss.runSide, drift));
            }
        }

        if (boss.runTravel >= strafeLength)
        {
            boss.color = boss.baseColor;
            boss.decoyActive = false;
            if (--boss.runsLeft > 0)
            {
                boss.runSide = Vector2Negate(boss.runSide); // next pass from the other side
                planStrafeRun(game.run, boss);
            }
            else
            {
                boss.recoveryTimer = strafeRecovery;
                choosePattern(game, boss, center);
            }
        }
        break;
    }
    default: // step 0: interrupted (phase event); re-plan from where we are
        boss.decoyActive = false;
        planStrafeRun(game.run, boss);
        break;
    }
}

void startPattern(Game& game, Boss& boss, Vector2 bossCenter, BossPattern pattern)
{
    clearSignature(game.run, boss);
    boss.pattern = pattern;
    boss.patternStep = 0;
    boss.decoyActive = false;
    boss.awaitingAttack = false;
    boss.chainConnected = false;
    boss.patternLead = pattern == BossPattern::Ambush || dominance(game.run, Tactic::Kite) > 0;

    const float tm = timeMult(boss);
    switch (boss.pattern)
    {
    case BossPattern::HoverShoot:
        boss.patternTimer = hoverDuration;
        boss.attackTimer = 0.6F * tm;
        break;
    case BossPattern::DashChain:
        boss.patternStep = GetRandomValue(2, 3) + boss.phase;
        boss.attackTimer = chainDashGap * tm;
        break;
    case BossPattern::Ambush:
        boss.patternTimer = ambushExitDuration;
        break;
    case BossPattern::Pressure:
        boss.patternTimer = pressureDuration;
        boss.attackTimer = 0.8F * tm;
        fireNova(game.run, bossCenter, 12);
        break;
    case BossPattern::Zone:
        boss.patternTimer = zoneDuration;
        boss.attackTimer = 1.0F * tm;
        layZoneWall(game, bossCenter);
        break;
    case BossPattern::Feint:
        boss.attackTimer = 0.4F * tm;
        break;
    case BossPattern::BladeToss:
        boss.runsLeft = tossVolleys;
        boss.attackTimer = 0.6F * tm;
        break;
    case BossPattern::BladeCage:
        boss.patternTimer = cageDuration;
        spawnBladeCage(game);
        break;
    case BossPattern::StrafeRun:
        boss.runsLeft = 2 + boss.phase;
        boss.runSide = Vector2Normalize(Vector2Subtract(bossCenter, game.run.player.position));
        planStrafeRun(game.run, boss);
        break;
    case BossPattern::TetherSweep:
        boss.tetherLead = true;
        boss.runsLeft = boss.phase >= 1 ? 2 : 1;
        boss.patternTimer = sweepWaitMax;
        break;
    case BossPattern::Pylons:
        boss.patternTimer = pylonDuration;
        boss.attackTimer = 0.8F * tm;
        placePylons(game, boss);
        break;
    case BossPattern::PlateShed:
        boss.runsLeft = 1 + boss.phase;
        boss.attackTimer = 0.4F * tm;
        break;
    case BossPattern::Count:
        break;
    }
}

void choosePattern(Game& game, Boss& boss, Vector2 bossCenter)
{
    std::array<float, bossPatternCount> counterBonus{};
    for (const auto& c : counters)
    {
        counterBonus.at(static_cast<size_t>(c.pattern)) += counterWeight * dominance(game.run, c.habit);
    }

    // Ambush and Feint only join the pool from phase 2, so the opening plays straighter.
    std::array<float, bossPatternCount> weight{};
    float total = 0;
    for (int i = 0; i < bossPatternCount; i++)
    {
        const auto p = static_cast<BossPattern>(i);
        const bool locked = (boss.phase == 0 && (p == BossPattern::Ambush || p == BossPattern::Feint)) ||
                            !signatureAllowed(game.run, boss, p);
        if (p == boss.pattern || locked)
        {
            continue;
        }
        weight.at(static_cast<size_t>(i)) = baseWeight.at(static_cast<size_t>(i)) +
                                            counterBonus.at(static_cast<size_t>(i));
        total += weight.at(static_cast<size_t>(i));
    }

    float pick = randomUnit() * total;
    int chosen = 0;
    for (int i = 0; i < bossPatternCount; i++)
    {
        pick -= weight.at(static_cast<size_t>(i));
        if (weight.at(static_cast<size_t>(i)) > 0 && pick <= 0)
        {
            chosen = i;
            break;
        }
    }

    // Fairness: when the pick was mostly a counter, show the boss "reading" the player.
    if (counterBonus.at(static_cast<size_t>(chosen)) > baseWeight.at(static_cast<size_t>(chosen)))
    {
        boss.readTellTimer = readTellDuration;
        playSFX(game, game.resources.sounds.critical);
    }
    startPattern(game, boss, bossCenter, static_cast<BossPattern>(chosen));
}

// A dash pattern finished: a clean miss leaves the boss dazed and open.
void endDashPattern(Game& game, Boss& boss, Vector2 bossCenter)
{
    if (!boss.chainConnected)
    {
        boss.dazedTimer = dazedDuration;
        playSFX(game, game.resources.sounds.nerveFizzle);
        return; // choose the next pattern once the daze wears off
    }
    choosePattern(game, boss, bossCenter);
}

void triggerPhaseEvent(Game& game, Boss& boss, Vector2 bossCenter)
{
    boss.phaseInvulnTimer = phaseInvulnDuration;
    boss.dazedTimer = 0;
    boss.state = BossState::IDLE;
    boss.color = boss.baseColor;
    boss.awaitingAttack = false;
    boss.patternTimer = 0;
    boss.patternStep = 0;
    boss.decoyActive = false;
    const bool lead = boss.tetherLead;
    clearSignature(game.run, boss);
    boss.tetherLead = lead; // a sweep starts over, still led by the same twin
    fireNova(game.run, bossCenter, 16);
    triggerShake(game, 10, 0.4F);
    playSFX(game, game.resources.sounds.slamBoom);
    if (boss.typeIndex >= 0)
    {
        game.run.achievementToast =
            std::string(bossTypes.at(static_cast<size_t>(boss.typeIndex)).name) +
            (boss.phase == 2 ? ": DESPERATE" : ": ENRAGED");
        game.run.achievementToastTimer = 2.5F;
    }
}

auto patternOver(const Boss& boss) -> bool
{
    switch (boss.pattern)
    {
    case BossPattern::HoverShoot:
    case BossPattern::Pressure:
    case BossPattern::Zone:
    case BossPattern::BladeCage:
        return boss.patternTimer <= 0;
    default:
        return false; // dash patterns end themselves
    }
}

void runIdle(Game& game, Boss& boss, Vector2 bossCenter, float deltaTime)
{
    const float tm = timeMult(boss);
    boss.attackTimer -= deltaTime;

    if (boss.awaitingAttack)
    {
        boss.awaitingAttack = false;
        if (isDashAttack(boss))
        {
            boss.chainConnected = boss.chainConnected || boss.dashHitPlayer;
        }
        switch (boss.pattern)
        {
        case BossPattern::DashChain:
            boss.attackTimer = chainDashGap * tm;
            if (--boss.patternStep <= 0)
            {
                endDashPattern(game, boss, bossCenter);
                return;
            }
            break;
        case BossPattern::Ambush:
        case BossPattern::Feint:
            endDashPattern(game, boss, bossCenter);
            return;
        default:
            break;
        }
    }

    if (patternOver(boss))
    {
        choosePattern(game, boss, bossCenter);
        return;
    }

    // No wind-up from off screen: close in first. Ambush places itself at the edge and strafe runs
    // follow their own line.
    const bool holdsLine = boss.pattern == BossPattern::Pylons && boss.patternStep != 0; // mid-shot
    if (boss.pattern != BossPattern::Ambush && boss.pattern != BossPattern::StrafeRun &&
        boss.pattern != BossPattern::TetherSweep && !holdsLine && !bossOnScreen(game, bossCenter))
    {
        return;
    }

    const bool signatureOver = (boss.pattern == BossPattern::TetherSweep && runTetherSweep(game, boss, deltaTime, tm)) ||
                               (boss.pattern == BossPattern::Pylons && runPylons(game, boss, bossCenter, tm)) ||
                               (boss.pattern == BossPattern::PlateShed && runPlateShed(game, boss, bossCenter, tm));
    if (signatureOver)
    {
        if (boss.dazedTimer <= 0) // else once the daze wears off
        {
            choosePattern(game, boss, bossCenter);
        }
        return;
    }

    switch (boss.pattern)
    {
    case BossPattern::Pylons:
        if (boss.phase > 0)
        {
            break; // its beam replaces the hover fire
        }
        [[fallthrough]];
    case BossPattern::HoverShoot:
    case BossPattern::Zone:
        if (boss.attackTimer <= 0)
        {
            // Dashes belong to the dash patterns; hover fire comes from the rest of the moveset.
            std::vector<BossAttack> pool;
            std::ranges::copy_if(boss.moveset, std::back_inserter(pool),
                                 [](BossAttack a) { return a != BossAttack::ChargeDash; });
            const BossAttack attack =
                pool.empty() ? BossAttack::Spread
                             : pool.at(static_cast<size_t>(
                                   GetRandomValue(0, static_cast<int32_t>(pool.size()) - 1)));
            issueAttack(game, boss, attack, bossWindupDuration(attack));
            boss.attackTimer = static_cast<float>(GetRandomValue(12, 20)) / 10.0F * tm;
        }
        break;
    case BossPattern::Pressure:
        if (boss.attackTimer <= 0)
        {
            issueAttack(game, boss, GetRandomValue(0, 1) == 0 ? BossAttack::Spread : BossAttack::Barrage,
                        0.5F);
            boss.attackTimer = static_cast<float>(GetRandomValue(6, 10)) / 10.0F * tm;
        }
        break;
    case BossPattern::DashChain:
        if (boss.attackTimer <= 0)
        {
            issueAttack(game, boss, BossAttack::ChargeDash, chainDashWindup);
        }
        break;
    case BossPattern::Ambush:
        if (boss.patternStep == 0 &&
            (boss.patternTimer <= 0 ||
             Vector2Distance(bossCenter, game.run.player.position) > kiteDistance * 1.3F))
        {
            // Reappear at the screen edge the player is heading toward, then dive in.
            const float edge = static_cast<float>(std::min(game.resources.screenWidth,
                                                           game.resources.screenHeight)) *
                               0.45F;
            const Vector2 entry = Vector2Add(game.run.player.position,
                                             Vector2Scale(playerHeading(game.run, bossCenter), edge));
            boss.position = Vector2Subtract(entry, Vector2Scale(boss.size, 0.5F));
            boss.patternStep = 1;
            issueAttack(game, boss, BossAttack::ChargeDash, ambushWindup);
        }
        break;
    case BossPattern::Feint:
        if (boss.patternStep == 0 && boss.attackTimer <= 0)
        {
            boss.patternStep = 1;
            boss.patternTimer = feintMaxWait;
            issueAttack(game, boss, BossAttack::ChargeDash, feintWindup);
            boss.awaitingAttack = false; // the feint is cancelled in WINDING_UP, not awaited
        }
        else if (boss.patternStep == 1)
        {
            boss.patternStep = 2; // feint windup was overridden (e.g. melee stomp): skip to the hold
        }
        else if (boss.patternStep == 2)
        {
            // Wait out a dodge, then strike where the player lands.
            if (game.run.player.dashing && boss.patternTimer > 0)
            {
                boss.attackTimer = std::max(boss.attackTimer, 0.1F);
            }
            if (boss.attackTimer <= 0)
            {
                boss.patternStep = 3;
                issueAttack(game, boss, BossAttack::ChargeDash, feintStrikeWindup);
            }
        }
        break;
    case BossPattern::StrafeRun:
        runStrafe(game, boss, bossCenter, deltaTime);
        break;
    case BossPattern::BladeToss:
        if (boss.runsLeft > 0)
        {
            boss.color = boss.attackTimer < tossTell ? Palette::Crit : boss.baseColor;
            if (boss.attackTimer <= 0)
            {
                throwBladeVolley(game, boss, bossCenter);
                boss.color = boss.baseColor;
                // After the last volley, wait for the blades to come home before moving on.
                boss.attackTimer = --boss.runsLeft > 0 ? tossVolleyGap * tm : 2 * bladeOutTime;
            }
        }
        else if (boss.attackTimer <= 0)
        {
            choosePattern(game, boss, bossCenter);
        }
        break;
    case BossPattern::BladeCage: // the cage runs itself; the boss just hovers until it ends
    case BossPattern::TetherSweep: // run above, in boss_signatures.cpp
    case BossPattern::PlateShed:
    case BossPattern::Count:
        break;
    }
}
} // namespace

void throwReturningBlades(Game& game, Vector2 from, float angle, float reach, int32_t count, float fanDeg, bool plates)
{
    // Reach the ship's spot (plus a pad) whatever the range, then turn back: the speed is set so
    // the outward leg decelerates to a stop there over bladeOutTime.
    const float speed = 2.0F * reach / bladeOutTime; // px/s
    const float v0 = speed / frameScale;             // projectile velocity is per frame
    for (int32_t i = 0; i < count; i++)
    {
        const float off = (static_cast<float>(i) - static_cast<float>(count - 1) / 2) * fanDeg * DEG2RAD;
        const Vector2 dir{.x = std::cos(angle + off), .y = std::sin(angle + off)};
        const Vector2 perp{.x = -dir.y, .y = dir.x};
        const float side = i % 2 == 0 ? 1.0F : -1.0F;
        BossProjectile blade = makeBlade(game.run, from);
        blade.isPlate = plates;
        blade.radius = plates ? plateRadius : bladeRadius;
        blade.velocity = Vector2Scale(dir, v0);
        blade.accel = Vector2Add(Vector2Scale(dir, -v0 / bladeOutTime), Vector2Scale(perp, plates ? 0.0F : bladeCurve * side));
        blade.life = plates ? 2 * bladeOutTime : 2 * bladeOutTime + 0.2F; // plates end back on the hull
        game.run.bossProjectiles.push_back(blade);
    }
    playSFX(game, game.resources.sounds.homingLaunch);
}

void updateTacticTracker(GameplayState& run, float deltaTime)
{
    auto& t = run.tactics;
    if (deltaTime <= 0)
    {
        return;
    }
    const float decay = std::exp(-deltaTime / tacticWindow);
    const auto feed = [&](Tactic k, float signal)
    {
        float& s = t.score.at(static_cast<size_t>(k));
        s = s * decay + signal * (1 - decay);
    };

    const Player& player = run.player;
    const Boss* nearest = nullptr;
    float nearestDist = 0;
    for (const auto& boss : run.bosses)
    {
        const Vector2 c = Vector2Add(boss.position, Vector2Scale(boss.size, 0.5F));
        const float d = Vector2Distance(c, player.position);
        if (boss.usesDirector && boss.health > 0 && (nearest == nullptr || d < nearestDist))
        {
            nearest = &boss;
            nearestDist = d;
        }
    }

    if (nearest == nullptr)
    {
        for (int i = 0; i < tacticCount; i++)
        {
            feed(static_cast<Tactic>(i), 0);
        }
        t.angularEma *= decay;
        t.primed = false;
        return;
    }

    const Vector2 rel = Vector2Subtract(
        player.position, Vector2Add(nearest->position, Vector2Scale(nearest->size, 0.5F)));
    const float angle = std::atan2(rel.y, rel.x);
    if (t.primed)
    {
        t.playerVelocity = Vector2Scale(Vector2Subtract(player.position, t.prevPosition), 1 / deltaTime);
        const float dAngle = std::remainder(angle - t.prevAngle, twoPi);
        t.angularEma = t.angularEma * decay + (dAngle / deltaTime) * (1 - decay);
    }
    const float speed = Vector2Length(t.playerVelocity);

    feed(Tactic::Kite, nearestDist > kiteDistance ? 1.0F : 0.0F);
    t.score.at(static_cast<size_t>(Tactic::Circle)) =
        std::clamp(std::abs(t.angularEma) / circleAngularSpeed, 0.0F, 1.0F);
    feed(Tactic::Camp,
         nearestDist < campDistance || speed < player.speed * frameScale * campSpeedFrac ? 1.0F : 0.0F);
    float& dashSpam = t.score.at(static_cast<size_t>(Tactic::DashSpam));
    dashSpam *= decay;
    if (player.dashing && !t.prevDashing)
    {
        dashSpam = std::min(1.0F, dashSpam + dashImpulse);
    }
    feed(Tactic::Turtle, player.shieldActive && !player.dashing ? 1.0F : 0.0F);

    t.prevPosition = player.position;
    t.prevAngle = angle;
    t.prevDashing = player.dashing;
    t.primed = true;
}

auto updateBossDirector(Game& game, Boss& boss, Vector2 bossCenter, float deltaTime) -> bool
{
    if (boss.health <= 0)
    {
        return false;
    }

    updateFortressArmour(game.run, boss, bossCenter, deltaTime);
    boss.prismShielded = boss.prismShielded && !livingPylons(game.run, boss).empty();
    if (updateDownedTwin(game, boss, deltaTime))
    {
        return true;
    }

    boss.readTellTimer = std::max(0.0F, boss.readTellTimer - deltaTime);
    boss.patternTimer -= deltaTime;

    const float frac = static_cast<float>(boss.health) / static_cast<float>(boss.maxHealth);
    const int32_t targetPhase = static_cast<int32_t>(frac <= 0.5F) + static_cast<int32_t>(frac <= 0.2F);
    if (targetPhase > boss.phase)
    {
        boss.phase = targetPhase;
        triggerPhaseEvent(game, boss, bossCenter);
        return true;
    }

    if (boss.phaseInvulnTimer > 0)
    {
        boss.phaseInvulnTimer -= deltaTime;
        return true;
    }

    if (boss.dazedTimer > 0)
    {
        boss.dazedTimer -= deltaTime;
        if (boss.dazedTimer <= 0)
        {
            choosePattern(game, boss, bossCenter);
        }
        return true;
    }

    switch (boss.state)
    {
    case BossState::IDLE:
        runIdle(game, boss, bossCenter, deltaTime);
        return true;
    case BossState::WINDING_UP:
        if (boss.pattern == BossPattern::Feint && boss.patternStep == 1 &&
            boss.stateTimer <= deltaTime)
        {
            // The telegraphed dash never comes: hold, then strike where the player went.
            boss.state = BossState::IDLE;
            boss.color = boss.baseColor;
            boss.patternStep = 2;
            boss.attackTimer = feintHold * timeMult(boss);
            playSFX(game, game.resources.sounds.nerveFizzle);
            return true;
        }
        return false;
    case BossState::SHOOTING:
        return false;
    }
    return false;
}

auto bossDirectorMove(const Game& game, const Boss& boss, Vector2 bossCenter) -> Vector2
{
    if (boss.dazedTimer > 0 || boss.phaseInvulnTimer > 0 || boss.downedTimer > 0 ||
        boss.pattern == BossPattern::TetherSweep || // placed by runTetherSweep
        ((boss.pattern == BossPattern::Pylons || boss.pattern == BossPattern::PlateShed) && boss.patternStep != 0) ||
        (boss.state == BossState::WINDING_UP && isDashAttack(boss)))
    {
        return Vector2{}; // hold still: dazed, phasing, or telegraphing a dash
    }

    const Vector2 toPlayer = Vector2Subtract(game.run.player.position, bossCenter);
    const float dist = Vector2Length(toPlayer);
    if (dist <= 1.0F)
    {
        return Vector2{};
    }
    const Vector2 dir = Vector2Scale(toPlayer, 1.0F / dist);
    const Vector2 perp{.x = -dir.y, .y = dir.x};

    // It holds fire while off screen, so a ship flying away used to leave the fight empty.
    if (boss.pattern != BossPattern::Ambush && boss.pattern != BossPattern::StrafeRun && !bossOnScreen(game, bossCenter))
    {
        return Vector2Scale(dir, catchUpSpeedMult);
    }

    float keepDist = hoverDistance;
    float speedMult = 1.0F;
    float strafeAmount = 1.0F;
    switch (boss.pattern)
    {
    case BossPattern::Ambush:
        if (boss.patternStep == 0)
        {
            return Vector2Scale(dir, -ambushExitSpeedMult);
        }
        break;
    case BossPattern::StrafeRun:
    {
        // Fly to the run's start; during the telegraph and the run the director places it.
        const Vector2 toStart = Vector2Subtract(boss.runStart, bossCenter);
        return boss.patternStep == 1 && Vector2Length(toStart) > 1
                   ? Vector2Scale(Vector2Normalize(toStart), strafeSetupSpeedMult)
                   : Vector2{};
    }
    case BossPattern::Pressure:
        keepDist = pressureDistance;
        speedMult = pressureSpeedMult;
        strafeAmount = 0.4F;
        break;
    case BossPattern::DashChain:
    case BossPattern::Feint:
        speedMult = gapDriftSpeedMult;
        break;
    default:
        break;
    }

    const float radial = std::clamp((dist - keepDist) / keepDist, -1.5F, 1.5F);
    const float strafe = std::sin(static_cast<float>(GetTime()) * 0.9F + boss.strafePhase) * strafeAmount;
    const Vector2 move = Vector2Add(Vector2Scale(dir, radial), Vector2Scale(perp, strafe));
    return Vector2Length(move) > 0 ? Vector2Scale(Vector2Normalize(move), speedMult) : Vector2{};
}

auto bossAimPoint(const GameplayState& run, const Boss& boss) -> Vector2
{
    if (boss.usesDirector && boss.patternLead)
    {
        return Vector2Add(run.player.position,
                          Vector2Scale(run.tactics.playerVelocity, leadTime));
    }
    return run.player.position;
}

auto bossDirectorDamageMult(const Boss& boss) -> float
{
    if (!boss.usesDirector)
    {
        return 1.0F;
    }
    if (boss.phaseInvulnTimer > 0)
    {
        return 0.0F;
    }
    return (boss.dazedTimer > 0 ? dazedDamageMult : 1.0F) *
           (boss.phase == 2 ? desperationDamageMult : 1.0F);
}

void forceBossPattern(Game& game, Boss& boss, BossPattern pattern)
{
    if (!boss.usesDirector || boss.health <= 0)
    {
        return;
    }
    boss.state = BossState::IDLE;
    boss.color = boss.baseColor;
    boss.dazedTimer = 0;
    boss.phaseInvulnTimer = 0;
    startPattern(game, boss, Vector2Add(boss.position, Vector2Scale(boss.size, 0.5F)), pattern);
}
