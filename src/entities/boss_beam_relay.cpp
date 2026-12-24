// Beams that are passed on before they reach the ship:
//   Beltbreaker  armour plates fly out as mirrors
//   Kraken       raised arms, the lightning jumps from tip to tip
//   Banished     into one portal, out of another (set up in boss_banished.cpp)
// The path is Boss::beamPath. What is drawn is what hits. Breaking a mirror or an arm before the
// shot is over loses the shot. The Crystal Prism runs its own pylons (boss_signatures.cpp).
#include "boss_internal.hpp"

#include <numbers>

namespace
{
constexpr float relayTell = 2.3F;       // longer than a straight beam: there is a path to read and to break
constexpr float relayDistance = 290.0F; // from the ship
constexpr float relayReach = 2000.0F;
constexpr float mirrorFlySpeed = 1500.0F; // units a second
constexpr float mirrorBreakFrac = 0.35F;  // of its health: knocked out of the path before it breaks
constexpr float mirrorDaze = 1.2F;
constexpr float relayArmLength = 150.0F; // from its portal to the tip

auto direction(float angle) -> Vector2 { return Vector2{.x = std::cos(angle), .y = std::sin(angle)}; }

// Relay `i` of `count`: round the ship, never between it and the Boss, so the path wraps the ship.
auto relaySpot(Vector2 from, Vector2 ship, int32_t i, int32_t count, float side) -> Vector2
{
    const float in = std::atan2(from.y - ship.y, from.x - ship.x);
    const float spread = count == 1 ? 0.0F : static_cast<float>(i) / static_cast<float>(count - 1);
    const float turn = count == 1 ? 110.0F : Lerp(85.0F, count == 2 ? 215.0F : 275.0F, spread);
    return Vector2Add(ship, Vector2Scale(direction(in + side * turn * DEG2RAD), relayDistance));
}

auto beaming(const Boss& boss) -> bool { return boss.state != BossState::IDLE && boss.attack == BossAttack::Beam; }

// Once per beam, on its first wind-up frame.
auto relayDue(Boss& boss) -> bool
{
    if (!beaming(boss))
    {
        boss.relayTried = false;
        return false;
    }
    const bool due = boss.state == BossState::WINDING_UP && !boss.relayTried;
    boss.relayTried = true;
    return due;
}

void startRelay(Boss& boss, int32_t count)
{
    boss.beamRelays = count;
    boss.stateTimer = relayTell;
    boss.windupTotal = relayTell;
}

// The last leg follows the aim, which freezes at the end of the tell like any beam's.
void aimRelay(Boss& boss, Vector2 center)
{
    const auto last = static_cast<size_t>(boss.beamRelays);
    boss.beamPath.front() = center;
    const Vector2 aim = Vector2Normalize(Vector2Subtract(boss.targetPosition, boss.beamPath.at(last)));
    boss.beamPath.at(last + 1) = Vector2Add(boss.beamPath.at(last), Vector2Scale(aim, relayReach));
}

void loseShot(Game& game, Boss& boss)
{
    boss.state = BossState::IDLE;
    boss.attackTimer = static_cast<float>(GetRandomValue(20, 30)) / 10.0F;
    boss.recoveryTimer = bossRecoveryDuration;
    boss.color = boss.baseColor;
    playSFX(game, game.resources.sounds.nerveFizzle);
}

// The arms busy hurling enemies let go and draw back, once whatever is in the air has left them.
// True while the beam is lining up and one is still out.
auto recallHurlers(Boss& boss) -> bool
{
    if (!beaming(boss) || boss.state != BossState::WINDING_UP || boss.relayTried)
    {
        return false;
    }
    bool out = false;
    for (size_t i = 0; i < boss.limbPhase.size(); i++)
    {
        out = out || boss.limbPhase.at(i) != 0;
        if ((boss.limbPhase.at(i) == 1 || boss.limbPhase.at(i) == 2) && boss.limbThrowPhase.at(i) == 0)
        {
            boss.limbPhase.at(i) = 3;
            boss.limbTimer.at(i) = krakenLimbRetreatDuration;
            boss.limbGrabAnimTimer.at(i) = 0;
            boss.limbGrabbedKind.at(i) = -1;
        }
    }
    return out;
}

auto mirrorCenter(const Boss& plate) -> Vector2 { return Vector2Add(plate.position, Vector2Scale(plate.size, 0.5F)); }
} // namespace

auto bossBeamSegments(const GameplayState& run, const Boss& boss, Vector2 center) -> std::vector<std::pair<Vector2, Vector2>>
{
    if (boss.beamRelays == 0)
    {
        const Vector2 aim = Vector2Normalize(Vector2Subtract(boss.targetPosition, center));
        return wormholeBentBeamSegments(run, center, Vector2Add(center, Vector2Scale(aim, relayReach)));
    }
    std::vector<std::pair<Vector2, Vector2>> segments;
    for (size_t i = 0; i <= static_cast<size_t>(boss.beamRelays); i++)
    {
        if (!boss.isBanished || i != 1) // between its two portals there is no beam
        {
            segments.emplace_back(boss.beamPath.at(i), boss.beamPath.at(i + 1));
        }
    }
    return segments;
}

void flyMirrorPlate(Boss& plate, float deltaTime)
{
    const Vector2 to = Vector2Subtract(plate.mirrorAt, mirrorCenter(plate));
    const float dist = Vector2Length(to);
    if (dist > 0.5F)
    {
        plate.position = Vector2Add(plate.position, Vector2Scale(to, std::min(1.0F, mirrorFlySpeed * deltaTime / dist)));
    }
}

void updateBeltbreakerMirrors(Game& game, Boss& core)
{
    const Vector2 center = beltbreakerCoreCenter(core);
    if (relayDue(core))
    {
        std::vector<Boss*> plates;
        for (auto& plate : game.run.bosses)
        {
            if (isRushPlateOf(plate, core) && plate.plateAttached && plate.health >= plate.maxHealth)
            {
                plates.push_back(&plate);
            }
        }
        const int32_t count = core.plateCount >= 8 ? 3 : 2;
        if (static_cast<int32_t>(plates.size()) >= count) // else the plain beam
        {
            const float side = GetRandomValue(0, 1) == 0 ? 1.0F : -1.0F;
            for (int32_t i = 0; i < count; i++)
            {
                Boss& plate = *plates.at(static_cast<size_t>(i) * plates.size() / static_cast<size_t>(count));
                plate.mirror = true;
                plate.mirrorAt = relaySpot(center, game.run.player.position, i, count, side);
                plate.plateAttached = false;
                plate.plateExcursionTimer = 0;
                plate.state = BossState::IDLE;
                core.beamPath.at(static_cast<size_t>(i) + 1) = plate.mirrorAt;
            }
            startRelay(core, count);
        }
    }
    if (core.beamRelays == 0)
    {
        return;
    }

    int32_t holding = 0;
    for (auto& plate : game.run.bosses)
    {
        if (!isRushPlateOf(plate, core) || !plate.mirror)
        {
            continue;
        }
        if (static_cast<float>(plate.health) < static_cast<float>(plate.maxHealth) * (1.0F - mirrorBreakFrac))
        {
            plate.mirror = false;
            plate.dazedTimer = mirrorDaze;
            plate.plateReturning = true;
            spawnKillExplosion(game.run, mirrorCenter(plate), Palette::Shield, 14, 1.0F);
            continue;
        }
        holding++;
    }
    const bool lost = beaming(core) && holding < core.beamRelays;
    if (beaming(core) && !lost && !core.beltbreakerShielded)
    {
        aimRelay(core, center);
        return;
    }
    if (lost)
    {
        loseShot(game, core);
    }
    core.beamRelays = 0;
    for (auto& plate : game.run.bosses)
    {
        if (plate.mirror && plate.plateOwnerId == core.instanceId)
        {
            plate.mirror = false;
            plate.plateReturning = plate.plateRushPhase == 0;
        }
    }
}

void updateKrakenRelay(Game& game, Boss& boss)
{
    const Vector2 center = krakenBodyCenter(boss);
    const auto& player = game.run.player;
    const int32_t slots = krakenActiveTentacleCount(boss.krakenEncounter);
    if (recallHurlers(boss))
    {
        boss.stateTimer = std::max(boss.stateTimer, minBeamTell); // the beam waits for its arms
        return;
    }
    if (relayDue(boss))
    {
        std::vector<int32_t> free;
        for (int32_t s = 0; s < slots && free.size() < 2; s++)
        {
            if (krakenTentacleSlotIdle(boss, s))
            {
                free.push_back(s);
            }
        }
        const float side = GetRandomValue(0, 1) == 0 ? 1.0F : -1.0F;
        for (size_t i = 0; i < free.size(); i++)
        {
            const auto s = static_cast<size_t>(free.at(i));
            const Vector2 tip = relaySpot(center, player.position, static_cast<int32_t>(i), static_cast<int32_t>(free.size()), side);
            const Vector2 out = Vector2Normalize(Vector2Subtract(tip, player.position));
            boss.beamPath.at(i + 1) = tip;
            boss.tentacleKind.at(s) = 1; // roots in a portal, like Portal Lash
            boss.tentaclePhase.at(s) = krakenRelayPhase;
            boss.tentacleAim.at(s) = tip;
            boss.tentacleLength.at(s) = relayArmLength;
            boss.tentaclePortalPos.at(s) = Vector2Add(tip, Vector2Scale(out, relayArmLength));
            boss.tentacleSwipeEndAngle.at(s) = std::atan2(-out.y, -out.x);
        }
        if (!free.empty())
        {
            startRelay(boss, static_cast<int32_t>(free.size()));
        }
    }
    if (boss.beamRelays == 0)
    {
        return;
    }

    const bool live = beaming(boss) && boss.krakenCoreExposedTimer <= 0;
    const float grown = boss.state == BossState::WINDING_UP ? std::clamp((relayTell - boss.stateTimer) / 0.5F, 0.0F, 1.0F) : 1.0F;
    bool cut = false;
    for (int32_t slot = 0; slot < slots; slot++)
    {
        const auto s = static_cast<size_t>(slot);
        if (boss.tentaclePhase.at(s) != krakenRelayPhase)
        {
            continue;
        }
        // Raised: a slow S from the portal to the tip.
        const Vector2 root = boss.tentaclePortalPos.at(s);
        const Vector2 arm = Vector2Subtract(boss.tentacleAim.at(s), root);
        const Vector2 across = Vector2Scale(Vector2{.x = -arm.y, .y = arm.x}, 1.0F / relayArmLength);
        auto& rope = boss.ropePos.at(s);
        for (size_t i = 0; i < rope.size(); i++)
        {
            const float f = static_cast<float>(i) / static_cast<float>(rope.size() - 1);
            const float sway = 16.0F * std::sin(2.0F * std::numbers::pi_v<float> * f + static_cast<float>(GetTime()) * 5.0F) * (1.0F - f);
            rope.at(i) = Vector2Add(root, Vector2Scale(Vector2Add(Vector2Scale(arm, f), Vector2Scale(across, sway)), grown));
        }
        boss.ropeOld.at(s) = rope;
        if (live && grown >= 1.0F && player.shieldActive &&
            krakenRopeHits(boss, slot, player.position, player.radius + krakenTentacleLineHalfWidth))
        {
            staggerKrakenSlot(boss, slot);
            triggerBossShieldDashShake(game);
            cut = true;
        }
    }
    if (live && !cut)
    {
        aimRelay(boss, center);
        return;
    }
    if (cut)
    {
        loseShot(game, boss);
    }
    boss.beamRelays = 0;
    for (size_t s = 0; s < boss.tentaclePhase.size(); s++)
    {
        if (boss.tentaclePhase.at(s) == krakenRelayPhase)
        {
            boss.tentaclePhase.at(s) = 3; // drawn back into its portal
            boss.tentacleStateTimer.at(s) = krakenArmRecover;
        }
    }
}
