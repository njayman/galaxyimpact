// Signature patterns of three Roaming Boss hulls, run by the director (boss_director.cpp):
// TwinDome Pair (TetherSweep), Crystal Prism (Pylons), HexPlated Fortress (armour, PlateShed).
#include "boss_internal.hpp"

#include <numbers>

namespace
{
// TetherSweep: the pair takes opposite sides of the ship and turns, the cord between them live.
constexpr float sweepRadius = 300;      // each twin's distance from the centre
constexpr float sweepGatherSpeed = 950; // u/s, flying to their places
constexpr float sweepGatherMax = 1.6F;
constexpr float sweepTell = 0.8F;
constexpr float sweepTurn = std::numbers::pi_v<float>; // half a turn covers the whole circle
constexpr float sweepSpeed = 1.4F;                     // rad/s
constexpr float sweepSpeedPerPhase = 0.15F;
constexpr float sweepBeamHalf = 11;
constexpr float sweepRecovery = 0.9F; // both hang still after it: the punish window
constexpr float twinReviveFrac = 0.4F;
constexpr float twinRaisingDamageMult = 1.5F; // the one left standing takes this while it raises the other

// Pylons: they shield the Prism, and from phase 2 its beam bounces off them.
constexpr float pylonDistance = 270; // from the ship
constexpr float pylonShieldMult = 0.15F;
constexpr float pylonDazed = 2.2F; // every pylon broken: open for this long
constexpr float prismGap = 1.0F;
constexpr float prismTell = 0.9F;
constexpr float prismFire = 0.5F;
constexpr float prismReach = 1100; // length of the last leg, through the ship
constexpr float prismBeamHalf = 10;

// Fortress armour.
constexpr float armourHalfArc = 75 * DEG2RAD;
constexpr float armourTurnRate = 0.55F; // rad/s: slower than a ship circling it
constexpr float armourDamageMult = 0.25F;
constexpr float shedTell = 0.6F;

auto centerOf(const Boss& boss) -> Vector2 { return Vector2Add(boss.position, Vector2Scale(boss.size, 0.5F)); }

void placeAt(Boss& boss, Vector2 center) { boss.position = Vector2Subtract(center, Vector2Scale(boss.size, 0.5F)); }

void bossBeamHurts(Game& game, Vector2 from, Vector2 to, float half)
{
    const Player& p = game.run.player;
    if (p.health > 0 && !p.dashing && !p.shieldActive && p.immunityTimer <= 0 &&
        CheckCollisionCircleLine(p.position, p.radius + half, from, to))
    {
        damagePlayer(game, enemyDamage(game.run, crossfireProjectileDamage));
    }
}

// The way the beam will run: Boss, then the nearest pylon left each time, then through the ship.
// Returns the number of points.
auto planPrismPath(const GameplayState& run, Boss& boss, Vector2 bossCenter) -> int32_t
{
    std::vector<Vector2> left = livingPylons(run, boss);
    size_t count = 0;
    boss.prismPath.at(count++) = bossCenter;
    while (!left.empty())
    {
        const Vector2 from = boss.prismPath.at(count - 1);
        const auto next = std::ranges::min_element(left, {}, [&](Vector2 p) { return Vector2Distance(from, p); });
        boss.prismPath.at(count++) = *next;
        left.erase(next);
    }
    const Vector2 from = boss.prismPath.at(count - 1);
    const Vector2 aim = Vector2Normalize(Vector2Subtract(run.player.position, from));
    boss.prismPath.at(count++) = Vector2Add(from, Vector2Scale(aim, prismReach));
    return static_cast<int32_t>(count);
}

// The twin is free to be pulled into a sweep.
auto twinReady(const Boss& twin) -> bool
{
    return twin.downedTimer <= 0 && twin.dazedTimer <= 0 && twin.phaseInvulnTimer <= 0 && twin.state != BossState::SHOOTING;
}
} // namespace

auto livingTwin(GameplayState& run, const Boss& boss) -> Boss*
{
    if (boss.pairKey == 0)
    {
        return nullptr;
    }
    for (auto& other : run.bosses)
    {
        if (&other != &boss && other.pairKey == boss.pairKey && other.health > 0 && other.deathAnimTimer < 0)
        {
            return &other;
        }
    }
    return nullptr;
}

auto canStartTetherSweep(GameplayState& run, const Boss& boss) -> bool
{
    const Boss* twin = livingTwin(run, boss);
    return twin != nullptr && twinReady(*twin);
}

auto livingPylons(const GameplayState& run, const Boss& boss) -> std::vector<Vector2>
{
    std::vector<Vector2> out;
    for (const auto& enemy : run.enemies)
    {
        if (enemy.active && enemy.id != 0 && std::ranges::find(boss.pylonIds, enemy.id) != boss.pylonIds.end())
        {
            out.push_back(enemy.position);
        }
    }
    return out;
}

void placePylons(Game& game, Boss& boss)
{
    boss.pylonIds.fill(0);
    const float turn = static_cast<float>(GetRandomValue(0, 359)) * DEG2RAD;
    for (size_t i = 0; i < boss.pylonIds.size(); i++)
    {
        const float a = turn + static_cast<float>(i) * 2 * std::numbers::pi_v<float> / static_cast<float>(boss.pylonIds.size());
        const Vector2 at = Vector2Add(game.run.player.position,
                                      Vector2{.x = std::cos(a) * pylonDistance, .y = std::sin(a) * pylonDistance});
        const size_t before = game.run.enemies.size();
        spawnEnemyAt(game, enemyKindPrismPylon, at);
        if (game.run.enemies.size() > before)
        {
            boss.pylonIds.at(i) = game.run.enemies.back().id;
            spawnBlastRing(game.run, at, 70.0F);
        }
    }
    boss.prismShielded = true;
    playSFX(game, game.resources.sounds.homingLaunch);
}

void clearSignature(GameplayState& run, Boss& boss)
{
    for (auto& enemy : run.enemies)
    {
        if (enemy.active && enemy.id != 0 && std::ranges::find(boss.pylonIds, enemy.id) != boss.pylonIds.end())
        {
            enemy.active = false;
            spawnKillExplosion(run, enemy.position, Palette::Shield, 10, 0.8F);
        }
    }
    boss.pylonIds.fill(0);
    boss.prismShielded = false;
    boss.platesOut = false;
    boss.tetherLead = false;
}

// Each of these returns true when its pattern is over.
auto runTetherSweep(Game& game, Boss& boss, float deltaTime, float timeMult) -> bool
{
    Boss* twin = livingTwin(game.run, boss);
    if (twin == nullptr || twin->downedTimer > 0)
    {
        return true;
    }
    if (!boss.tetherLead)
    {
        return twin->pattern != BossPattern::TetherSweep || !twin->tetherLead; // the lead moves both
    }

    const auto place = [&](Vector2 center)
    {
        placeAt(boss, Vector2Add(center, Vector2Scale(boss.runDir, boss.runTravel)));
        placeAt(*twin, Vector2Subtract(center, Vector2Scale(boss.runDir, boss.runTravel)));
    };

    switch (boss.patternStep)
    {
    case 1: // fly to opposite sides of the ship
    {
        const Vector2 arm = Vector2Scale(boss.runDir, sweepRadius);
        const Vector2 mine = Vector2Add(game.run.player.position, arm);
        const Vector2 theirs = Vector2Subtract(game.run.player.position, arm);
        placeAt(boss, Vector2MoveTowards(centerOf(boss), mine, sweepGatherSpeed * deltaTime));
        placeAt(*twin, Vector2MoveTowards(centerOf(*twin), theirs, sweepGatherSpeed * deltaTime));
        const bool there = Vector2Distance(centerOf(boss), mine) < 30 && Vector2Distance(centerOf(*twin), theirs) < 30;
        if (there || boss.attackTimer <= 0)
        {
            // Lock where they really are, so nothing jumps.
            const Vector2 span = Vector2Subtract(centerOf(boss), centerOf(*twin));
            boss.runStart = Vector2Lerp(centerOf(boss), centerOf(*twin), 0.5F);
            boss.runTravel = Vector2Length(span) / 2;
            boss.runDir = Vector2Normalize(span);
            boss.patternStep = 2;
            boss.attackTimer = sweepTell * timeMult;
            boss.runTell = boss.attackTimer;
            playSFX(game, game.resources.sounds.bossWindUp);
        }
        break;
    }
    case 2: // tell
        place(boss.runStart);
        if (boss.attackTimer <= 0)
        {
            boss.patternStep = 3;
            boss.sweepAngle = 0;
        }
        break;
    case 3: // live
    {
        const float step = (sweepSpeed + sweepSpeedPerPhase * static_cast<float>(boss.phase)) * deltaTime;
        boss.sweepAngle += step;
        boss.runDir = Vector2Rotate(boss.runDir, step * boss.sweepSpin);
        boss.runTravel += (sweepRadius - boss.runTravel) * std::min(1.0F, deltaTime * 3.0F);
        place(boss.runStart);
        bossBeamHurts(game, centerOf(boss), centerOf(*twin), sweepBeamHalf);
        if (boss.sweepAngle < sweepTurn)
        {
            break;
        }
        if (--boss.runsLeft > 0)
        {
            boss.sweepSpin = -boss.sweepSpin;
            boss.patternStep = 1;
            boss.attackTimer = sweepGatherMax * timeMult;
            break;
        }
        boss.tetherLead = false;
        boss.recoveryTimer = sweepRecovery;
        twin->recoveryTimer = sweepRecovery;
        return true;
    }
    default: // claim the twin once it is free
        if (!twinReady(*twin))
        {
            return boss.patternTimer <= 0;
        }
        clearSignature(game.run, *twin);
        twin->pattern = BossPattern::TetherSweep;
        twin->patternStep = 0;
        twin->state = BossState::IDLE;
        twin->color = twin->baseColor;
        twin->awaitingAttack = false;
        const Vector2 span = Vector2Subtract(centerOf(boss), centerOf(*twin));
        boss.runDir = Vector2Length(span) > 1 ? Vector2Normalize(span) : Vector2{.x = 1, .y = 0};
        boss.sweepSpin = GetRandomValue(0, 1) == 0 ? 1.0F : -1.0F;
        boss.patternStep = 1;
        boss.attackTimer = sweepGatherMax * timeMult;
        break;
    }
    return false;
}

auto runPylons(Game& game, Boss& boss, Vector2 bossCenter, float timeMult) -> bool
{
    const size_t pylons = livingPylons(game.run, boss).size();
    if (boss.patternTimer <= 0 && boss.patternStep != 2)
    {
        clearSignature(game.run, boss);
        return true;
    }
    if (pylons == 0)
    {
        clearSignature(game.run, boss);
        boss.patternStep = 0;
        boss.dazedTimer = pylonDazed; // the director picks the next pattern once it wears off
        playSFX(game, game.resources.sounds.nerveFizzle);
        return true;
    }
    if (boss.phase == 0)
    {
        return false; // shielded only; the director keeps up its hover fire
    }

    switch (boss.patternStep)
    {
    case 1: // tell: the whole path is shown
        if (static_cast<int32_t>(pylons) + 2 != boss.prismPoints)
        {
            boss.patternStep = 0; // a pylon on the path broke: the shot is lost
            boss.attackTimer = prismGap * timeMult;
            playSFX(game, game.resources.sounds.nerveFizzle);
        }
        else if (boss.attackTimer <= 0)
        {
            boss.patternStep = 2;
            boss.attackTimer = prismFire;
            playSFX(game, game.resources.sounds.spreadBurst);
        }
        break;
    case 2: // live
        for (size_t i = 0; i + 1 < static_cast<size_t>(boss.prismPoints); i++)
        {
            bossBeamHurts(game, boss.prismPath.at(i), boss.prismPath.at(i + 1), prismBeamHalf);
        }
        if (boss.attackTimer <= 0)
        {
            boss.patternStep = 0;
            boss.attackTimer = prismGap * timeMult;
        }
        break;
    default:
        if (boss.attackTimer <= 0)
        {
            boss.prismPoints = planPrismPath(game.run, boss, bossCenter);
            boss.patternStep = 1;
            boss.attackTimer = prismTell * timeMult;
            boss.runTell = boss.attackTimer;
            playSFX(game, game.resources.sounds.bossWindUp);
        }
        break;
    }
    return false;
}

auto runPlateShed(Game& game, Boss& boss, Vector2 bossCenter, float timeMult) -> bool
{
    if (boss.attackTimer > 0)
    {
        return false;
    }
    switch (boss.patternStep)
    {
    case 1: // the tell is over: the plates fly, and nothing covers the front until they are home
        throwReturningBlades(game, bossCenter, std::atan2(boss.runDir.y, boss.runDir.x), boss.runTravel,
                             shedPlates, shedFanDeg, true);
        boss.platesOut = true;
        boss.patternStep = 2;
        boss.attackTimer = 2 * bladeOutTime;
        break;
    case 2:
        boss.platesOut = false;
        boss.patternStep = 0;
        boss.attackTimer = 0.3F * timeMult;
        return --boss.runsLeft <= 0;
    default: // aim, locked for the tell
        boss.runDir = Vector2Normalize(Vector2Subtract(game.run.player.position, bossCenter));
        boss.runTravel = Vector2Distance(game.run.player.position, bossCenter) + bladeReachPad;
        boss.armourFacing = std::atan2(boss.runDir.y, boss.runDir.x);
        boss.patternStep = 1;
        boss.attackTimer = shedTell * timeMult;
        boss.runTell = boss.attackTimer;
        playSFX(game, game.resources.sounds.bossWindUp);
        break;
    }
    return false;
}

auto isFortress(const Boss& boss) -> bool { return boss.signature && boss.shape == BossShape::HexPlated; }

auto fortressArmourUp(const Boss& boss) -> bool { return isFortress(boss) && !boss.platesOut && boss.dazedTimer <= 0; }

void updateFortressArmour(const GameplayState& run, Boss& boss, Vector2 bossCenter, float deltaTime)
{
    boss.armourFlash = std::max(0.0F, boss.armourFlash - deltaTime);
    if (!isFortress(boss) || boss.dazedTimer > 0 || boss.state == BossState::SHOOTING || boss.pattern == BossPattern::PlateShed)
    {
        return;
    }
    const Vector2 to = Vector2Subtract(run.player.position, bossCenter);
    const float off = std::remainder(std::atan2(to.y, to.x) - boss.armourFacing, 2 * std::numbers::pi_v<float>);
    const float turn = armourTurnRate * deltaTime;
    boss.armourFacing += std::clamp(off, -turn, turn);
}

// ponytail: "from the front" is judged by where the ship is, not by each shot's path; damageBoss
// takes no hit position. Give it one if drones or mines behind the Fortress should count.
auto signatureDamageMult(const GameplayState& run, Boss& boss) -> float
{
    if (boss.prismShielded)
    {
        return pylonShieldMult;
    }
    if (boss.raising)
    {
        return twinRaisingDamageMult;
    }
    if (!fortressArmourUp(boss))
    {
        return 1.0F;
    }
    const Vector2 to = Vector2Subtract(run.player.position, centerOf(boss));
    const float off = std::remainder(std::atan2(to.y, to.x) - boss.armourFacing, 2 * std::numbers::pi_v<float>);
    if (std::abs(off) > armourHalfArc)
    {
        return 1.0F;
    }
    boss.armourFlash = UpdateConstants::hitFlashDuration;
    return armourDamageMult;
}

// Kill both within twinDownTime of each other, or the first one gets back up.
void resolveTwinDeath(Game& game, Boss& boss)
{
    Boss* twin = livingTwin(game.run, boss);
    if (twin == nullptr || boss.health > 0)
    {
        return;
    }
    if (twin->downedTimer > 0)
    {
        twin->downedTimer = 0;
        twin->health = 0;
        return;
    }
    boss.health = 1;
    boss.downedTimer = twinDownTime;
    boss.state = BossState::IDLE;
    boss.color = boss.baseColor;
    boss.awaitingAttack = false;
    boss.dazedTimer = 0;
    boss.raising = false;
    boss.patternStep = 0;
    clearSignature(game.run, boss);
    spawnKillExplosion(game.run, centerOf(boss), boss.baseColor, 24, 1.6F);
    playSFX(game, game.resources.sounds.explosion);
}

auto updateDownedTwin(Game& game, Boss& boss, float deltaTime) -> bool
{
    if (boss.downedTimer <= 0)
    {
        return false;
    }
    boss.downedTimer -= deltaTime;
    Boss* twin = livingTwin(game.run, boss);
    if (twin != nullptr)
    {
        twin->raising = boss.downedTimer > 0;
    }
    if (twin == nullptr)
    {
        boss.downedTimer = 0;
        boss.health = 0; // nobody left to raise it
    }
    else if (boss.downedTimer <= 0)
    {
        boss.health = std::max(1, static_cast<int32_t>(static_cast<float>(boss.maxHealth) * twinReviveFrac));
        boss.phase = std::max(boss.phase, 1); // it is under half: no second phase event for that
        spawnBlastRing(game.run, centerOf(boss), 220.0F);
        playSFX(game, game.resources.sounds.slamBoom);
    }
    return true;
}
