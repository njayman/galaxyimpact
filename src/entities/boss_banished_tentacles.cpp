#include "boss_internal.hpp"

#include <numbers>

// --- Banished tentacle stage: choosing attacks, and the ones with a shape of their own -------
//
// Pierce, grab, hurl and the big grab live in boss_banished.cpp. Here: Sweep (one long arm swings
// through a fan), Slam (comes down along a lane, throws a wave out, and may stay stuck, open to a
// shield dash), Chase (stabs up through a row of portals ahead of the ship), Cage (several close
// a ring round the ship with one way out) and the pair cross (two sweeps from opposite sides).
// Phases: 1 warning, 2 striking, 4 slam lying where it fell, 3 hauled back (shared).
// ---------------------------------------------------------------------------------------------

namespace
{
using Attack = Boss::BanishedAttack;

constexpr float pi = std::numbers::pi_v<float>;

auto unit(float angle) -> Vector2 { return Vector2{.x = std::cos(angle), .y = std::sin(angle)}; }

auto randomAngle() -> float { return static_cast<float>(GetRandomValue(0, 359)) * DEG2RAD; }

auto isHeavy(int32_t kind) -> bool { return kind == Attack::sweep || kind == Attack::slam || kind == Attack::chase; }

// The slot's attack is out and has not started drawing back.
auto isOut(const Boss& boss, size_t idx) -> bool
{
    const int32_t phase = boss.banishedPhase.at(idx);
    return phase == 1 || phase == 2 || phase == 4;
}

void haulBack(Boss& boss, size_t idx, Vector2 from)
{
    boss.banishedTip.at(idx) = from;
    boss.banishedPhase.at(idx) = 3;
    boss.banishedTimer.at(idx) = banishedTentacleRetreat;
}

void openAttack(Boss& boss, size_t idx, int32_t kind, Vector2 at, Vector2 ship, float windup)
{
    boss.banishedAttackKind.at(idx) = kind;
    boss.banishedIsFar.at(idx) = true;
    boss.banishedAnchor.at(idx) = at;
    boss.banishedTip.at(idx) = at;
    boss.banishedAimAngle.at(idx) = std::atan2(ship.y - at.y, ship.x - at.x);
    boss.banishedPhase.at(idx) = 1;
    boss.banishedTimer.at(idx) = windup;
}

// A hit from an attack a plain dash slips past. True: a shield met it.
auto strikeShip(Game& game, int32_t damage) -> bool
{
    if (game.run.player.shieldActive)
    {
        triggerBossShieldDashShake(game);
        return true;
    }
    if (!game.run.player.dashing)
    {
        hitByBanished(game, damage);
    }
    return false;
}

void aimAtShip(Boss& boss, size_t idx, Vector2 ship)
{
    const Vector2 to = Vector2Subtract(ship, boss.banishedAnchor.at(idx));
    boss.banishedAimAngle.at(idx) = std::atan2(to.y, to.x);
}

auto liveTentacles(const Boss& boss) -> int32_t
{
    return static_cast<int32_t>(std::ranges::count(boss.banishedStaggered, false));
}

void updateSweep(Game& game, Boss& boss, int32_t slot)
{
    const auto idx = static_cast<size_t>(slot);
    const Vector2 ship = game.run.player.position;
    if (boss.banishedPhase.at(idx) == 1)
    {
        if (boss.banishedTimer.at(idx) > banishedSweepLock)
        {
            aimAtShip(boss, idx, ship);
        }
        if (boss.banishedTimer.at(idx) <= 0)
        {
            boss.banishedPhase.at(idx) = 2;
            boss.banishedTimer.at(idx) = banishedSweepStrike;
        }
        return;
    }
    const auto arm = banishedSweepArm(boss, slot);
    for (size_t i = 0; i + 1 < arm.size(); i++)
    {
        if (CheckCollisionCircleLine(ship, game.run.player.radius + banishedArmHalfWidth, arm.at(i), arm.at(i + 1)))
        {
            if (strikeShip(game, banishedTentacleDamage))
            {
                boss.banishedTentacleHitFlash.at(idx) = UpdateConstants::hitFlashDuration;
                haulBack(boss, idx, arm.back()); // blocked: it recoils
                return;
            }
            break;
        }
    }
    if (boss.banishedTimer.at(idx) <= 0)
    {
        haulBack(boss, idx, arm.back());
    }
}

void updateSlam(Game& game, Boss& boss, int32_t slot, float deltaTime)
{
    const auto idx = static_cast<size_t>(slot);
    const Player& player = game.run.player;
    const Vector2 anchor = boss.banishedAnchor.at(idx);
    const Vector2 end = Vector2Add(anchor, Vector2Scale(unit(boss.banishedAimAngle.at(idx)), banishedSlamLength));
    if (boss.banishedPhase.at(idx) == 1)
    {
        if (boss.banishedTimer.at(idx) > banishedSlamLock)
        {
            aimAtShip(boss, idx, player.position);
        }
        if (boss.banishedTimer.at(idx) <= 0)
        {
            boss.banishedPhase.at(idx) = 2;
            boss.banishedTimer.at(idx) = banishedSlamStrike;
        }
        return;
    }
    if (boss.banishedPhase.at(idx) == 2)
    {
        if (boss.banishedTimer.at(idx) > 0)
        {
            return; // on its way down
        }
        boss.banishedTip.at(idx) = end;
        boss.banishedPhase.at(idx) = 4;
        boss.banishedTimer.at(idx) = banishedSlamStuck;
        playSFX(game, game.resources.sounds.slamBoom);
        if (CheckCollisionCircleLine(player.position, player.radius + banishedSlamHalfWidth, anchor, end))
        {
            strikeShip(game, banishedTentacleDamage);
        }
        return;
    }

    // Down. The wave runs out from where it hit; the ship is caught as the front passes it.
    const float lying = banishedSlamStuck - boss.banishedTimer.at(idx);
    const float speed = banishedSlamWaveReach / banishedSlamWave;
    const float gap = Vector2Distance(player.position, banishedSlamCenter(boss, slot)) - lying * speed;
    if (lying <= banishedSlamWave && gap <= 0 && gap > -(speed * deltaTime + player.radius))
    {
        strikeShip(game, banishedTentacleDamage);
    }
    if (boss.banishedSlamSticks && lying > 0.1F && player.shieldActive && player.dashing &&
        CheckCollisionCircleLine(player.position, player.radius + banishedSlamHalfWidth, anchor, end))
    {
        // Torn while it was stuck: that one is paralysed.
        boss.banishedSlamSticks = false;
        boss.banishedStaggered.at(idx) = true;
        boss.banishedPhase.at(idx) = 0;
        spawnKillExplosion(game.run, player.position, Palette::Crit, 24, 1.3F);
        triggerBossShieldDashShake(game);
        playSFX(game, game.resources.sounds.critical);
        return;
    }
    if (boss.banishedTimer.at(idx) <= 0 || (!boss.banishedSlamSticks && lying > banishedSlamWave))
    {
        haulBack(boss, idx, end);
    }
}

void updateChase(Game& game, Boss& boss, int32_t slot)
{
    const auto idx = static_cast<size_t>(slot);
    const Player& player = game.run.player;
    const float clock = banishedChaseClock(boss, slot);
    if (boss.banishedChasePlaced < Boss::banishedChaseStabs && clock >= static_cast<float>(boss.banishedChasePlaced) * banishedChaseGap)
    {
        // Marked where the ship is heading, so a straight run flies onto it and a turn slips it.
        boss.banishedChaseAt.at(static_cast<size_t>(boss.banishedChasePlaced)) =
            Vector2Add(player.position, Vector2Scale(boss.banishedShipVelocity, banishedChaseLead));
        boss.banishedChasePlaced++;
    }
    for (int32_t k = 0; k < boss.banishedChasePlaced; k++)
    {
        const float since = clock - static_cast<float>(k) * banishedChaseGap - banishedChaseTell;
        if (since >= 0 && since <= banishedChaseHit &&
            Vector2Distance(player.position, boss.banishedChaseAt.at(static_cast<size_t>(k))) < banishedChaseRadius + player.radius * 0.5F)
        {
            strikeShip(game, banishedTentacleDamage);
        }
    }
    if (boss.banishedTimer.at(idx) <= 0)
    {
        haulBack(boss, idx, boss.banishedAnchor.at(idx));
    }
}
} // namespace

// --- Shapes, shared with the drawing ---------------------------------------------------------

auto banishedSweepArm(const Boss& boss, int32_t slot) -> std::array<Vector2, 17>
{
    const auto idx = static_cast<size_t>(slot);
    const float timer = boss.banishedTimer.at(idx);
    const float side = boss.banishedSweepSide.at(idx);
    const bool swinging = boss.banishedPhase.at(idx) == 2;
    const float p = swinging ? std::clamp(1.0F - timer / banishedSweepStrike, 0.0F, 1.0F) : 0.0F;
    const float eased = p * p * (3.0F - 2.0F * p);
    // Warning: it uncoils out of its portal, then leans back a little further as it is about to go.
    const float grown = swinging ? 1.0F : std::clamp((1.0F - timer / banishedSweepWindup - 0.1F) / 0.5F, 0.0F, 1.0F);
    const float lean = 0.15F * (swinging ? std::max(0.0F, 1.0F - p * 4.0F) : std::clamp(1.0F - timer / banishedSweepLock, 0.0F, 1.0F));
    const float angle = boss.banishedAimAngle.at(idx) + side * (banishedSweepHalfArc * (2.0F * eased - 1.0F) - lean);
    const float lag = side * (swinging ? banishedSweepLag * std::sin(pi * p) : -0.5F * (1.0F - grown));
    std::array<Vector2, 17> arm{};
    for (size_t i = 0; i < arm.size(); i++)
    {
        const float f = static_cast<float>(i) / static_cast<float>(arm.size() - 1);
        arm.at(i) = Vector2Add(boss.banishedAnchor.at(idx), Vector2Scale(unit(angle - lag * f * f), banishedSweepReach * grown * f));
    }
    return arm;
}

auto banishedSlamCenter(const Boss& boss, int32_t slot) -> Vector2
{
    const auto idx = static_cast<size_t>(slot);
    return Vector2Add(boss.banishedAnchor.at(idx), Vector2Scale(unit(boss.banishedAimAngle.at(idx)), banishedSlamDist));
}

// Seconds into the chase.
auto banishedChaseClock(const Boss& boss, int32_t slot) -> float
{
    constexpr float span = banishedChaseGap * static_cast<float>(Boss::banishedChaseStabs - 1) + banishedChaseTell + banishedChaseOut;
    return span - boss.banishedTimer.at(static_cast<size_t>(slot));
}

// The stretch of the ring this tentacle closes: from, to in radians, x < y.
auto banishedCageArc(const Boss& boss, int32_t slot) -> Vector2
{
    int32_t order = 0;
    int32_t arms = 0;
    for (int32_t t = 0; t < Boss::banishedTentacleCount; t++)
    {
        const auto idx = static_cast<size_t>(t);
        if (boss.banishedAttackKind.at(idx) == Attack::cage && boss.banishedPhase.at(idx) != 0)
        {
            order += t < slot ? 1 : 0;
            arms++;
        }
    }
    const float each = (2.0F * pi - 2.0F * banishedCageHalfGap) / static_cast<float>(std::max(arms, 1));
    const float from = boss.banishedCageGap + banishedCageHalfGap + each * static_cast<float>(order);
    return Vector2{.x = from, .y = from + each};
}

// --- Choosing --------------------------------------------------------------------------------

void watchBanishedPrey(const GameplayState& run, Boss& boss, float deltaTime)
{
    if (deltaTime <= 0)
    {
        return;
    }
    boss.banishedStageClock += deltaTime;
    boss.banishedCageRest = std::max(0.0F, boss.banishedCageRest - deltaTime);
    const Vector2 velocity = Vector2Scale(Vector2Subtract(run.player.position, boss.banishedShipPrev), 1.0F / deltaTime);
    boss.banishedShipPrev = run.player.position;
    const float cruise = run.player.speed * UpdateConstants::frameScale;
    if (run.player.dashing || Vector2Length(velocity) > cruise * 2.5F)
    {
        return; // a dash, a throw or a wormhole says nothing about how it flies
    }
    const float follow = 1.0F - std::exp(-deltaTime / banishedHabitSeconds);
    boss.banishedShipVelocity = Vector2Lerp(boss.banishedShipVelocity, velocity, 1.0F - std::exp(-deltaTime / 0.05F));
    boss.banishedShipDrift = Vector2Lerp(boss.banishedShipDrift, velocity, follow);
    boss.banishedShipPace = Lerp(boss.banishedShipPace, Vector2Length(velocity), follow);
}

// Everything out is hauled back at once, to clear the way for a set piece.
void recallBanishedTentacles(Boss& boss)
{
    for (size_t idx = 0; idx < boss.banishedPhase.size(); idx++)
    {
        if (isOut(boss, idx))
        {
            haulBack(boss, idx, boss.banishedAnchor.at(idx));
        }
    }
}

auto pickBanishedAttack(const GameplayState& run, const Boss& boss, int32_t active) -> int32_t
{
    if (boss.banishedForcedAttack >= 0)
    {
        return boss.banishedForcedAttack;
    }
    const int32_t live = liveTentacles(boss);
    const int32_t broken = Boss::banishedTentacleCount - live;
    const int32_t tier = boss.health < boss.maxHealth ? 3 : std::max(broken / 3, static_cast<int32_t>(boss.banishedStageClock / banishedTierSeconds));
    bool heavyOut = false;
    int32_t idle = 0;
    for (size_t idx = 0; idx < boss.banishedPhase.size(); idx++)
    {
        heavyOut = heavyOut || (isOut(boss, idx) && isHeavy(boss.banishedAttackKind.at(idx)));
        idle += boss.banishedPhase.at(idx) == 0 && !boss.banishedStaggered.at(idx) ? 1 : 0;
    }

    if (heavyOut && GetRandomValue(0, 99) >= banishedEscortChance)
    {
        return -1; // let the big one be seen, and dodged, on its own
    }

    // How the ship flies, each 0..1: straight and fast, round and round, or hardly at all.
    const float cruise = std::max(1.0F, run.player.speed * UpdateConstants::frameScale);
    const float runs = std::clamp(Vector2Length(boss.banishedShipDrift) / cruise, 0.0F, 1.0F);
    const float moves = std::clamp(boss.banishedShipPace / cruise, 0.0F, 1.0F);
    const float circles = std::max(0.0F, moves - runs);
    const float camps = 1.0F - moves;

    std::array<float, Attack::count> weights = banishedAttackWeights;
    weights.at(Attack::chase) += banishedHabitWeight * runs;
    weights.at(Attack::sweep) += banishedHabitWeight * circles * 0.6F;
    weights.at(Attack::cross) += banishedHabitWeight * circles * 0.6F;
    weights.at(Attack::cage) += banishedHabitWeight * camps;
    weights.at(Attack::slam) += banishedHabitWeight * camps * 0.5F;
    float total = 0;
    for (int32_t kind = 0; kind < Attack::count; kind++)
    {
        const bool heavy = isHeavy(kind) || kind == Attack::cross;
        const bool fits = !(heavy && heavyOut) && (kind != Attack::cross || (idle >= 2 && active + 2 <= banishedMaxActive)) &&
                          (kind != Attack::cage || (live >= 3 && !heavyOut && boss.banishedCageRest <= 0 && boss.banishedBigTimer > 5.0F &&
                                                    boss.banishedGazePhase == 0)) &&
                          (kind != Attack::grab || (!run.player.grabbed && !run.player.launched));
        float& weight = weights.at(static_cast<size_t>(kind));
        if (!fits || kind == Attack::bigGrab || kind == boss.banishedLastAttack || tier < banishedAttackTier.at(static_cast<size_t>(kind)))
        {
            weight = 0;
        }
        total += weight;
    }
    float roll = static_cast<float>(GetRandomValue(0, 9999)) / 10000.0F * total;
    for (int32_t kind = 0; kind < Attack::count; kind++)
    {
        roll -= weights.at(static_cast<size_t>(kind));
        if (roll < 0)
        {
            return kind;
        }
    }
    return Attack::pierce;
}

// Starts one of the attacks with a shape of its own. False: a kind boss_banished.cpp starts.
auto startBanishedAttack(Game& game, Boss& boss, int32_t slot, int32_t kind) -> bool
{
    boss.banishedLastAttack = kind;
    boss.banishedForcedAttack = -1;
    const auto idx = static_cast<size_t>(slot);
    const Vector2 ship = game.run.player.position;
    const float angle = randomAngle();
    const auto around = [&](float a, float dist) { return Vector2Add(ship, Vector2Scale(unit(a), dist)); };
    switch (kind)
    {
    case Attack::sweep:
    case Attack::cross:
    {
        const float side = GetRandomValue(0, 1) == 0 ? 1.0F : -1.0F;
        openAttack(boss, idx, Attack::sweep, around(angle, banishedSweepDist), ship, banishedSweepWindup);
        boss.banishedSweepSide.at(idx) = side;
        for (size_t other = 0; kind == Attack::cross && other < boss.banishedPhase.size(); other++)
        {
            if (boss.banishedPhase.at(other) == 0 && !boss.banishedStaggered.at(other))
            {
                openAttack(boss, other, Attack::sweep, around(angle + pi, banishedSweepDist), ship, banishedSweepWindup + banishedCrossDelay);
                boss.banishedSweepSide.at(other) = side;
                break;
            }
        }
        break;
    }
    case Attack::slam:
        openAttack(boss, idx, kind, around(angle, banishedSlamDist), ship, banishedSlamWindup);
        break;
    case Attack::chase:
        openAttack(boss, idx, kind, ship, ship, 0);
        boss.banishedPhase.at(idx) = 2; // its marks are its warning
        boss.banishedChasePlaced = 0;
        boss.banishedTimer.at(idx) = 0;
        boss.banishedTimer.at(idx) = banishedChaseClock(boss, slot); // the whole length of it
        break;
    case Attack::cage:
    {
        recallBanishedTentacles(boss);
        int32_t arms = 0;
        for (size_t other = 0; other < boss.banishedPhase.size() && arms < banishedCageArms; other++)
        {
            if (!boss.banishedStaggered.at(other))
            {
                openAttack(boss, other, kind, ship, ship, banishedCageTell);
                arms++;
            }
        }
        boss.banishedCageCenter = ship;
        boss.banishedCageRadius = banishedCageStart;
        boss.banishedCageGap = angle;
        boss.banishedCageRest = banishedCageRestTime;
        boss.banishedCageHolds = true;
        break;
    }
    default:
        return false;
    }
    playSFX(game, game.resources.sounds.bossWindUp);
    return true;
}

// --- Running ---------------------------------------------------------------------------------

// The cage is one thing made of several tentacles, so it runs once a frame, not per tentacle.
// True while it is out (its tentacles warning or closing).
auto updateBanishedCage(Game& game, Boss& boss, float deltaTime) -> bool
{
    float timer = 0;
    int32_t phase = 0;
    const auto each = [&](const auto& run)
    {
        for (size_t idx = 0; idx < boss.banishedPhase.size(); idx++)
        {
            if (boss.banishedAttackKind.at(idx) == Attack::cage && isOut(boss, idx))
            {
                run(idx);
            }
        }
    };
    each([&](size_t idx)
         {
             boss.banishedTimer.at(idx) -= deltaTime;
             timer = boss.banishedTimer.at(idx);
             phase = boss.banishedPhase.at(idx);
         });
    if (phase == 0)
    {
        return false;
    }
    if (phase == 1)
    {
        if (timer <= 0)
        {
            boss.banishedCageHolds = Vector2Distance(game.run.player.position, boss.banishedCageCenter) < boss.banishedCageRadius;
            each([&](size_t idx)
                 {
                     boss.banishedPhase.at(idx) = 2;
                     boss.banishedTimer.at(idx) = banishedCageClose;
                 });
        }
        return true;
    }

    Player& player = game.run.player;
    const float closed = std::clamp(1.0F - timer / banishedCageClose, 0.0F, 1.0F);
    boss.banishedCageRadius = Lerp(banishedCageStart, banishedCageEnd, closed);
    boss.banishedCageGap += banishedCageTurn * deltaTime;
    const Vector2 from = Vector2Subtract(player.position, boss.banishedCageCenter);
    const float dist = Vector2Length(from);
    const float off = std::abs(std::remainder(std::atan2(from.y, from.x) - boss.banishedCageGap, 2.0F * pi));
    bool open = timer <= 0;
    if (boss.banishedCageHolds && dist > boss.banishedCageRadius - banishedCageWall && !player.grabbed)
    {
        if (off < banishedCageHalfGap)
        {
            boss.banishedCageHolds = dist < boss.banishedCageRadius; // through the gap
        }
        else if (player.shieldActive && player.dashing)
        {
            // A shield dash tears straight through the wall.
            spawnKillExplosion(game.run, player.position, Palette::Crit, 20, 1.2F);
            triggerBossShieldDashShake(game);
            playSFX(game, game.resources.sounds.critical);
            boss.banishedCageHolds = false;
        }
        else
        {
            // The wall: nothing else gets through, not even a dash.
            player.position = Vector2Add(boss.banishedCageCenter, Vector2Scale(from, (boss.banishedCageRadius - banishedCageWall) / dist));
            if (!player.shieldActive)
            {
                hitByBanished(game, banishedTentacleDamage);
            }
        }
    }
    if (open && boss.banishedCageHolds)
    {
        strikeShip(game, banishedSqueezeDamage);
    }
    open = open || !boss.banishedCageHolds; // the ship is out: it gives up
    if (open)
    {
        each([&](size_t idx) { haulBack(boss, idx, boss.banishedAnchor.at(idx)); });
    }
    return !open;
}

// One frame of a sweep, slam, chase or cage tentacle. False: not one of those, or drawing back.
auto updateBanishedShapedAttack(Game& game, Boss& boss, int32_t slot, float deltaTime) -> bool
{
    const auto idx = static_cast<size_t>(slot);
    const int32_t kind = boss.banishedAttackKind.at(idx);
    if (!isOut(boss, idx) || (!isHeavy(kind) && kind != Attack::cage))
    {
        return false;
    }
    if (kind == Attack::cage)
    {
        return true; // updateBanishedCage runs them together
    }
    boss.banishedTimer.at(idx) -= deltaTime;
    if (kind == Attack::sweep)
    {
        updateSweep(game, boss, slot);
    }
    else if (kind == Attack::slam)
    {
        updateSlam(game, boss, slot, deltaTime);
    }
    else
    {
        updateChase(game, boss, slot);
    }
    return true;
}
