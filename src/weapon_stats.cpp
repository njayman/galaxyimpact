#include "update_internal.hpp"

#include <numbers>

auto nearestEnemy(const GameplayState& run, Vector2 from) -> std::optional<Vector2>
{
    float best = -1;
    Vector2 target{};
    bool found = false;

    for (const auto& enemy : run.enemies)
    {
        if (!enemy.active)
        {
            continue;
        }
        const float d = Vector2Distance(from, enemy.position);
        if (best < 0 || d < best)
        {
            best = d;
            target = enemy.position;
            found = true;
        }
    }

    for (const auto& hazard : run.eliteHazards)
    {
        if (!hazard.active)
        {
            continue;
        }
        const float d = Vector2Distance(from, hazard.position);
        if (best < 0 || d < best)
        {
            best = d;
            target = hazard.position;
            found = true;
        }
    }

    for (const auto& boss : run.bosses)
    {
        if (boss.health <= 0 || boss.downedTimer > 0)
        {
            continue;
        }
        const Vector2 bossCenter{.x = boss.position.x + boss.size.x / 2,
                                 .y = boss.position.y + boss.size.y / 2};
        const float d = Vector2Distance(from, bossCenter);
        if (best < 0 || d < best)
        {
            best = d;
            target = bossCenter;
            found = true;
        }
    }

    if (!found)
    {
        return std::nullopt;
    }
    return target;
}

auto farthestEnemy(const GameplayState& run, Vector2 from) -> std::optional<Vector2>
{
    float best = -1;
    Vector2 target{};
    bool found = false;

    for (const auto& enemy : run.enemies)
    {
        if (!enemy.active)
        {
            continue;
        }
        const float d = Vector2Distance(from, enemy.position);
        if (d > best)
        {
            best = d;
            target = enemy.position;
            found = true;
        }
    }

    for (const auto& hazard : run.eliteHazards)
    {
        if (!hazard.active)
        {
            continue;
        }
        const float d = Vector2Distance(from, hazard.position);
        if (d > best)
        {
            best = d;
            target = hazard.position;
            found = true;
        }
    }

    for (const auto& boss : run.bosses)
    {
        if (boss.health <= 0 || boss.downedTimer > 0)
        {
            continue;
        }
        const Vector2 bossCenter{.x = boss.position.x + boss.size.x / 2,
                                 .y = boss.position.y + boss.size.y / 2};
        const float d = Vector2Distance(from, bossCenter);
        if (d > best)
        {
            best = d;
            target = bossCenter;
            found = true;
        }
    }

    if (!found)
    {
        return std::nullopt;
    }
    return target;
}

auto nearestEnemyExcluding(const GameplayState& run, Vector2 from,
                           Vector2 exclude) -> std::optional<Vector2>
{
    constexpr float excludeEpsilon = 0.5F;
    float best = -1;
    Vector2 target{};
    bool found = false;

    for (const auto& enemy : run.enemies)
    {
        if (!enemy.active || enemy.phased ||
            Vector2Distance(enemy.position, exclude) <= excludeEpsilon)
        {
            continue;
        }
        const float d = Vector2Distance(from, enemy.position);
        if (best < 0 || d < best)
        {
            best = d;
            target = enemy.position;
            found = true;
        }
    }

    for (const auto& hazard : run.eliteHazards)
    {
        if (!hazard.active || Vector2Distance(hazard.position, exclude) <= excludeEpsilon)
        {
            continue;
        }
        const float d = Vector2Distance(from, hazard.position);
        if (best < 0 || d < best)
        {
            best = d;
            target = hazard.position;
            found = true;
        }
    }

    for (const auto& boss : run.bosses)
    {
        if (boss.health <= 0 || boss.downedTimer > 0)
        {
            continue;
        }
        const Vector2 bossCenter{.x = boss.position.x + boss.size.x / 2,
                                 .y = boss.position.y + boss.size.y / 2};
        if (Vector2Distance(bossCenter, exclude) <= excludeEpsilon)
        {
            continue;
        }
        const float d = Vector2Distance(from, bossCenter);
        if (best < 0 || d < best)
        {
            best = d;
            target = bossCenter;
            found = true;
        }
    }

    if (!found)
    {
        return std::nullopt;
    }
    return target;
}

auto orbitRadius(int32_t level) -> float { return 55 + static_cast<float>(level) * 4; }

auto orbitBladeCount(int32_t level) -> int32_t { return 2 + level / 2; }

auto orbitBladePosition(const Game& game, Vector2 center, float radius, int32_t index,
                        int32_t count) -> Vector2
{
    const float angle =
        static_cast<float>(GetTime()) * 2 * currentShip(game).orbitSpinMult +
        static_cast<float>(index) * 2 * std::numbers::pi_v<float> / static_cast<float>(count);
    return Vector2Add(center,
                      Vector2{.x = std::cos(angle) * radius, .y = std::sin(angle) * radius});
}

auto beamAimDirection(const Game& game, bool evolved) -> Vector2
{
    const Vector2 dir = aimAtMouse(game);
    if (!evolved)
    {
        return dir;
    }

    constexpr float sweepArcDegrees = 40.0F;
    constexpr float sweepSpeed = 2.0F;
    const float sweepAngle =
        std::sin(static_cast<float>(GetTime()) * sweepSpeed) * (sweepArcDegrees / 2) * DEG2RAD;
    const float cosA = std::cos(sweepAngle);
    const float sinA = std::sin(sweepAngle);
    return Vector2{.x = dir.x * cosA - dir.y * sinA, .y = dir.x * sinA + dir.y * cosA};
}

auto beamLength(const Game& game, int32_t level, bool evolved) -> float
{
    float length = (150 + static_cast<float>(level) * 20) * currentShip(game).beamLengthMult;
    if (evolved)
    {
        length *= 1.3F;
    }
    return length;
}

auto shockwaveRadius(int32_t level, bool evolved) -> float
{
    float radius = 90 + static_cast<float>(level) * 8;
    if (evolved)
    {
        radius *= 1.4F;
    }
    return radius;
}

auto weaponCooldown(const Game& game, WeaponType kind, int32_t level, bool evolved) -> float
{
    float base = weaponBaseCooldown.at(static_cast<size_t>(kind));
    base -= static_cast<float>(level) * 0.02F;
    if (base < 0.12F)
    {
        base = 0.12F;
    }
    if (kind == WeaponType::Forward)
    {
        base /= currentShip(game).forwardFireRateMult;
    }
    if (kind == WeaponType::Shock && evolved)
    {
        base /= 2.0F; // evolution doubles Shockwave's attack speed
    }
    base *= 1 - 0.1F * static_cast<float>(
                           game.run.skillLevels.at(static_cast<size_t>(SkillType::Cooldown)));

    for (const auto& hazard : game.run.eliteHazards)
    {
        if (hazard.active && hazard.role == EliteHazardRole::Suppressor)
        {
            base *= suppressorCooldownPenalty;
            break;
        }
    }

    if (base < 0.08F)
    {
        base = 0.08F;
    }
    // After the floor: a capped build already sits on it, and there these would change nothing.
    base *= 1.0F + heavyRoundsCooldown * ascension(game.run, AscensionType::HeavyRounds);
    base /= 1.0F + overdriveFireRate * ascension(game.run, AscensionType::Overdrive);
    return base;
}

auto weaponDamage(const Game& game, int32_t level) -> int32_t
{
    auto dmg = static_cast<float>(baseBulletDamage + level * 2);
    dmg *= 1 + 0.15F * static_cast<float>(
                           game.run.skillLevels.at(static_cast<size_t>(SkillType::Damage)));
    dmg *= 1 + glassCoreDamage * ascension(game.run, AscensionType::GlassCore) +
           heavyRoundsDamage * ascension(game.run, AscensionType::HeavyRounds) +
           cursedCoreDamage * ascension(game.run, AscensionType::CursedCore) -
           chainDamageCost * ascension(game.run, AscensionType::ChainReaction) -
           hoarderDamageCost * ascension(game.run, AscensionType::Hoarder);
    dmg *= playerConstant(game.run);
    dmg *= currentShip(game).damageMult;
    if (game.run.player.overchargeTimer > 0)
    {
        dmg *= overchargeDamageMult;
    }
    return static_cast<int32_t>(dmg);
}

auto ricochetLevel(const GameplayState& run) -> int32_t
{
    for (const auto& w : run.weapons)
    {
        if (w.type == WeaponType::Ricochet && !w.disabled)
        {
            return w.level;
        }
    }
    return 0;
}

auto estimatePlayerDps(const Game& game) -> float
{
    float dps = 0.0F;
    for (const auto& w : game.run.weapons)
    {
        if (w.disabled)
        {
            continue;
        }
        const auto dmg = static_cast<float>(weaponDamage(game, w.level));
        const float cooldown = std::max(weaponCooldown(game, w.type, w.level, w.evolved), 0.05F);

        float hitsPerCooldown = 1.0F;
        switch (w.type)
        {
        case WeaponType::Forward:
            hitsPerCooldown = 1.0F + static_cast<float>(ricochetLevel(game.run)) + (w.evolved ? 2.0F : 0.0F);
            break;
        case WeaponType::Ricochet:
            // A disc rarely finds a target for every bounce; count half.
            hitsPerCooldown = ricochetDiscDamageMult * (1.0F + static_cast<float>(w.level + ricochetDiscExtraBounces) / 2);
            break;
        case WeaponType::Orbit:
            hitsPerCooldown = static_cast<float>(orbitBladeCount(w.level)) * continuousDpsMultiplier;
            break;
        case WeaponType::FlakCannon:
        case WeaponType::ChainLightning:
            hitsPerCooldown = 3.0F;
            break;
        case WeaponType::LaserShots:
        {
            // dmg here is the raw weaponDamage; mirror the fire code's per-shot multipliers.
            const int32_t baseShots = 3 + w.level / 4;
            hitsPerCooldown = static_cast<float>(baseShots * (w.evolved ? laserEvoCountMult : 1)) *
                              laserShotDamageMult * (w.evolved ? laserEvoDamageMult : 1.0F);
            break;
        }
        default:
            break;
        }
        if (w.evolved)
        {
            hitsPerCooldown *= 1.3F;
        }
        dps += dmg * hitsPerCooldown / cooldown;
    }
    return dps;
}

auto dpsHealthScale(const Game& game) -> float
{
    const float dps = estimatePlayerDps(game);
    const float ratio = dps / dpsHealthScaleReference;
    return std::clamp(std::sqrt(std::max(ratio, 1.0F)), 1.0F, dpsHealthScaleCap);
}

auto enemyHealthScale(const Game& game) -> float
{
    return waveEnemyScale(game.run) * dpsHealthScale(game);
}

auto followerDroneDamageFraction(int32_t level) -> float
{
    constexpr std::array<float, 4> fractionByLevel{0.4F, 0.6F, 0.6F, 0.75F};
    return fractionByLevel.at(static_cast<size_t>(std::clamp(level, 1, 4) - 1));
}

auto laserDroneDamageFraction(int32_t level) -> float
{
    constexpr std::array<float, 4> fractionByLevel{0.55F, 0.76F, 0.76F, 0.98F};
    return fractionByLevel.at(static_cast<size_t>(std::clamp(level, 1, 4) - 1));
}

auto mineCount(int32_t level, bool evolved) -> int
{
    int count = 2 + static_cast<int>(level) / 3;
    if (evolved)
    {
        count++;
    }
    return count;
}

auto mineRadius(bool evolved) -> float { return evolved ? 42.0F : 32.0F; }

auto mineDamage(const Game& game, int32_t level, bool evolved) -> int32_t
{
    auto dmg = static_cast<int32_t>(static_cast<float>(weaponDamage(game, level)) * mineDamageMult);
    if (evolved)
    {
        dmg = static_cast<int32_t>(static_cast<float>(dmg) * 1.5F);
    }
    return dmg;
}

auto nearestEnemyWithin(const GameplayState& run, Vector2 from, float maxDist) -> std::optional<Vector2>
{
    if (const auto target = nearestEnemy(run, from);
        target.has_value() && Vector2Distance(from, *target) <= maxDist)
    {
        return target;
    }
    return std::nullopt;
}

auto nearestAsteroidWithin(const GameplayState& run, Vector2 from, float maxDist) -> std::optional<Vector2>
{
    float best = -1;
    Vector2 target{};
    bool found = false;

    for (const auto& asteroid : run.asteroids)
    {
        if (!asteroid.active)
        {
            continue;
        }
        const float d = Vector2Distance(from, asteroid.position);
        if (d <= maxDist && (best < 0 || d < best))
        {
            best = d;
            target = asteroid.position;
            found = true;
        }
    }

    if (!found)
    {
        return std::nullopt;
    }
    return target;
}

auto isOutsideCameraView(const Game& game, Vector2 pos, float margin) -> bool
{
    return std::abs(pos.x - game.run.player.position.x) >
               static_cast<float>(game.resources.screenWidth) / 2 + margin ||
           std::abs(pos.y - game.run.player.position.y) >
               static_cast<float>(game.resources.screenHeight) / 2 + margin;
}
