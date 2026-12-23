#include "update_internal.hpp"

auto droneCountForLevel(int32_t level) -> size_t
{
    if (level >= 3)
    {
        return 2;
    }
    return level >= 1 ? 1 : 0;
}

auto dronePosition(const Game& game, size_t index) -> Vector2
{
    const Vector2 dir = aimAtMouse(game);
    const Vector2 perp{.x = -dir.y, .y = dir.x};
    const auto side = index % 2 == 0 ? 1.0F : -1.0F;
    const size_t rankInt = index / 2;
    const auto rank = static_cast<float>(rankInt);
    const float lateral = side * (droneOrbitRadius + rank * 30.0F);
    return Vector2Add(game.run.player.position, Vector2Scale(perp, lateral));
}

void updateDroneContactDamage(Game& game, float deltaTime, int32_t followerDmg, int32_t laserDmg)
{
    const auto touchesDrones = [&](Vector2 enemyPos, float enemyRadius, DamageSource& sourceOut,
                                   int32_t& dmgOut)
    {
        for (const auto& drone : game.run.followerDrones)
        {
            if (Vector2Distance(enemyPos, drone.position) <= droneContactRadius + enemyRadius)
            {
                sourceOut = DamageSource::FollowerDrone;
                dmgOut = followerDmg;
                return true;
            }
        }
        for (const auto& drone : game.run.laserDrones)
        {
            if (Vector2Distance(enemyPos, drone.position) <= droneContactRadius + enemyRadius)
            {
                sourceOut = DamageSource::LaserDrone;
                dmgOut = laserDmg;
                return true;
            }
        }
        return false;
    };

    for (size_t j = 0; j < game.run.enemies.size(); j++)
    {
        auto& enemy = game.run.enemies.at(j);
        DamageSource source = DamageSource::FollowerDrone;
        int32_t baseDmg = 0;
        if (!enemy.active || enemy.phased ||
            !touchesDrones(enemy.position, enemyCollisionRadius(enemy), source, baseDmg))
        {
            enemy.droneContact = false;
            enemy.droneDamageAccum = 0;
            continue;
        }

        const float dps = static_cast<float>(baseDmg) * droneContactDpsMult;
        if (!enemy.droneContact)
        {
            enemy.droneContact = true;
            const auto hit = std::max(1, static_cast<int32_t>(dps));
            damageEnemy(game, j, hit);
            recordDamage(game.run, source, hit);
        }
        else
        {
            enemy.droneDamageAccum += dps * deltaTime;
            if (enemy.droneDamageAccum >= 1.0F)
            {
                const auto tick = static_cast<int32_t>(enemy.droneDamageAccum);
                damageEnemy(game, j, tick);
                recordDamage(game.run, source, tick);
                enemy.droneDamageAccum -= static_cast<float>(tick);
            }
        }
        if (!enemy.active)
        {
            recordWeaponKill(game, source == DamageSource::FollowerDrone ? WeaponType::FollowerDrone
                                                                         : WeaponType::LaserDrone);
        }
    }
}

void updateFollowerDrones(Game& game, float deltaTime)
{
    const auto it = std::ranges::find_if(game.run.weapons, [](const Weapon& w)
                                         { return w.type == WeaponType::FollowerDrone; });
    if (it == game.run.weapons.end() || it->disabled)
    {
        game.run.followerDrones.clear();
        return;
    }

    const Weapon& w = *it;
    const size_t desired = droneCountForLevel(w.level);
    while (game.run.followerDrones.size() < desired)
    {
        game.run.followerDrones.push_back(
            FollowerDrone{.position = game.run.player.position, .attackTimer = 0, .shotTimer = 0});
    }
    game.run.followerDrones.resize(desired);

    const auto dmg = static_cast<int32_t>(static_cast<float>(weaponDamage(game, w.level)) *
                                          followerDroneDamageFraction(w.level));
    const float interval = droneAttackIntervalBase / (w.level >= 2 ? 1.3F : 1.0F);
    const auto shotDmg = static_cast<int32_t>(static_cast<float>(dmg) * droneShotDamageMult);
    const Vector2 aimDir = aimAtMouse(game);

    for (size_t i = 0; i < game.run.followerDrones.size(); i++)
    {
        auto& drone = game.run.followerDrones.at(i);
        drone.position = dronePosition(game, i);

        drone.attackTimer -= deltaTime;
        if (drone.attackTimer <= 0)
        {
            if (const auto target = nearestEnemyWithin(game.run, drone.position, droneMeleeRange);
                target.has_value())
            {
                for (size_t j = 0; j < game.run.enemies.size(); j++)
                {
                    auto& enemy = game.run.enemies.at(j);
                    if (enemy.active && !enemy.phased &&
                        Vector2Distance(enemy.position, *target) <= 0.01F)
                    {
                        damageEnemy(game, j, dmg);
                        recordDamage(game.run, DamageSource::FollowerDrone, dmg);
                        if (!enemy.active)
                        {
                            recordWeaponKill(game, WeaponType::FollowerDrone);
                        }
                        break;
                    }
                }
                drone.attackTimer = interval;
            }
        }

        drone.shotTimer -= deltaTime;
        if (drone.shotTimer <= 0 && nearestEnemyWithin(game.run, drone.position, laserDroneRangeBase))
        {
            game.run.bullets.push_back(Bullet{.position = drone.position,
                                              .velocity = Vector2Scale(aimDir, droneShotSpeed),
                                              .radius = projectileSize,
                                              .color = Palette::Shield,
                                              .active = true,
                                              .damage = shotDmg,
                                              .source = DamageSource::FollowerDrone});
            drone.shotTimer = droneShotInterval;
        }
    }
}

void updateLaserDrones(Game& game, float deltaTime)
{
    const auto it = std::ranges::find_if(game.run.weapons, [](const Weapon& w)
                                         { return w.type == WeaponType::LaserDrone; });
    if (it == game.run.weapons.end() || it->disabled)
    {
        game.run.laserDrones.clear();
        return;
    }

    const Weapon& w = *it;
    const size_t desired = droneCountForLevel(w.level);
    while (game.run.laserDrones.size() < desired)
    {
        game.run.laserDrones.push_back(LaserDrone{.position = game.run.player.position,
                                                  .attackTimer = 0,
                                                  .beamFlashTimer = 0,
                                                  .beamTarget = Vector2{}});
    }
    game.run.laserDrones.resize(desired);

    const auto dmg = static_cast<int32_t>(static_cast<float>(weaponDamage(game, w.level)) *
                                          laserDroneDamageFraction(w.level));
    const float interval = droneAttackIntervalBase;
    const float range =
        laserDroneRangeBase + (w.level >= 2 ? 60.0F : 0.0F) + (w.level >= 4 ? 60.0F : 0.0F);

    for (size_t i = 0; i < game.run.laserDrones.size(); i++)
    {
        auto& drone = game.run.laserDrones.at(i);
        drone.position = dronePosition(game, i);

        if (drone.beamFlashTimer > 0)
        {
            drone.beamFlashTimer -= deltaTime;
        }

        drone.attackTimer -= deltaTime;
        if (drone.attackTimer > 0)
        {
            continue;
        }
        if (const auto target = nearestEnemyWithin(game.run, drone.position, range); target.has_value())
        {
            for (size_t j = 0; j < game.run.enemies.size(); j++)
            {
                auto& enemy = game.run.enemies.at(j);
                if (enemy.active && !enemy.phased &&
                    Vector2Distance(enemy.position, *target) <= 0.01F)
                {
                    damageEnemy(game, j, dmg);
                    recordDamage(game.run, DamageSource::LaserDrone, dmg);
                    if (!enemy.active)
                    {
                        recordWeaponKill(game, WeaponType::LaserDrone);
                    }
                    break;
                }
            }
            drone.beamTarget = *target;
            drone.beamFlashTimer = 0.15F;
            drone.attackTimer = interval;
        }
    }
}

void updateDroneContact(Game& game, float deltaTime)
{
    if (game.run.followerDrones.empty() && game.run.laserDrones.empty())
    {
        return;
    }

    int32_t followerDmg = 0;
    if (const auto it = std::ranges::find_if(
            game.run.weapons,
            [](const Weapon& w) { return w.type == WeaponType::FollowerDrone; });
        it != game.run.weapons.end())
    {
        followerDmg = static_cast<int32_t>(static_cast<float>(weaponDamage(game, it->level)) *
                                           followerDroneDamageFraction(it->level));
    }

    int32_t laserDmg = 0;
    if (const auto it = std::ranges::find_if(
            game.run.weapons, [](const Weapon& w) { return w.type == WeaponType::LaserDrone; });
        it != game.run.weapons.end())
    {
        laserDmg = static_cast<int32_t>(static_cast<float>(weaponDamage(game, it->level)) *
                                        laserDroneDamageFraction(it->level));
    }

    updateDroneContactDamage(game, deltaTime, followerDmg, laserDmg);
}

void updateTurrets(Game& game, float deltaTime)
{
    const auto it = std::ranges::find_if(game.run.weapons, [](const Weapon& w)
                                         { return w.type == WeaponType::TurretDeploy; });
    const int32_t dmg = it != game.run.weapons.end() ? weaponDamage(game, it->level) : 0;

    for (auto& turret : game.run.turrets)
    {
        turret.life -= deltaTime;
        turret.fireTimer -= deltaTime;
        if (turret.fireTimer > 0)
        {
            continue;
        }
        turret.fireTimer = turretFireInterval;
        if (const auto target = nearestEnemy(game.run, turret.position); target.has_value())
        {
            const Vector2 dir = Vector2Normalize(Vector2Subtract(*target, turret.position));
            game.run.bullets.push_back(Bullet{.position = turret.position,
                                              .velocity = Vector2Scale(dir, projectileSpeed),
                                              .radius = projectileSize,
                                              .color = weaponColor(WeaponType::TurretDeploy),
                                              .active = true,
                                              .damage = dmg,
                                              .ricochetRemaining = ricochetLevel(game.run),
                                              .source = DamageSource::TurretDeploy});
        }
    }
    std::erase_if(game.run.turrets, [](const Turret& turret) { return turret.life <= 0; });
}

// Flamethrower: two long heat rays from the nose that scissor slowly around the aim, burning
// everything they cross.
auto flamethrowerRayDirs(const Game& game) -> std::array<Vector2, 2>
{
    const Vector2 aim = aimAtMouse(game);
    const float splay = (flamethrowerRaySplayDeg + flamethrowerRaySwayDeg * std::sin(static_cast<float>(GetTime()) * 3.0F)) *
                        DEG2RAD;
    return {Vector2Rotate(aim, splay), Vector2Rotate(aim, -splay)};
}

auto flamethrowerFiring(const GameplayState& run) -> bool
{
    return run.flamethrowerCycle < flamethrowerBurstDuration;
}

auto flamethrowerRayHalfWidth(int32_t level) -> float
{
    return flamethrowerRayHalfWidthBase + flamethrowerRayHalfWidthPerLevel * static_cast<float>(level);
}

void updateFlamethrower(Game& game, float deltaTime)
{
    for (auto& particle : game.run.flameParticles)
    {
        particle.position =
            Vector2Add(particle.position, Vector2Scale(particle.velocity, deltaTime * frameScale));
        particle.life -= deltaTime;
    }
    std::erase_if(game.run.flameParticles, [](const Particle& p) { return p.life <= 0; });

    const auto it = std::ranges::find_if(game.run.weapons, [](const Weapon& w)
                                         { return w.type == WeaponType::Flamethrower; });
    if (it == game.run.weapons.end() || it->disabled)
    {
        return;
    }
    const Weapon& w = *it;
    const auto dps = static_cast<float>(weaponDamage(game, w.level)) * flamethrowerDamageMult;
    const float halfWidth = flamethrowerRayHalfWidth(w.level);
    const Vector2 start = game.run.player.position;

    // Burst, then reheat: only the burst part of the cycle burns.
    game.run.flamethrowerCycle =
        std::fmod(game.run.flamethrowerCycle + deltaTime, flamethrowerBurstDuration + flamethrowerChargeDuration);
    if (!flamethrowerFiring(game.run))
    {
        game.run.flamethrowerEmit = 0;
        return;
    }
    game.run.flamethrowerEmit += flamethrowerJetParticleRate * deltaTime;
    const auto emit = static_cast<int32_t>(game.run.flamethrowerEmit);
    game.run.flamethrowerEmit -= static_cast<float>(emit);

    const int32_t steps = UpdateConstants::fixedSteps(game.run.flamethrowerSteps, deltaTime);
    const int32_t tick = std::max(1, static_cast<int32_t>(dps / frameScale)) * steps;

    for (const Vector2& dir : flamethrowerRayDirs(game))
    {
        const Vector2 end = Vector2Add(start, Vector2Scale(dir, flamethrowerRayLength));
        // The jet: flame particles pour out of the nozzle and race the length of the jet,
        // spreading and cooling from white-gold to red as they go (velocity is per 1/60 s).
        const float perFrame = flamethrowerRayLength / flamethrowerJetLife / frameScale;
        for (int32_t i = 0; i < emit; i++)
        {
            const float spread = static_cast<float>(GetRandomValue(-100, 100)) / 100.0F * 2.5F * DEG2RAD;
            const float pace = static_cast<float>(GetRandomValue(80, 105)) / 100.0F;
            const int32_t heat = GetRandomValue(0, 2);
            game.run.flameParticles.push_back(Particle{
                .position = Vector2Add(start, Vector2Scale(dir, game.run.player.radius)),
                .velocity = Vector2Add(Vector2Scale(Vector2Rotate(dir, spread), perFrame * pace),
                                       Vector2Scale(game.run.player.velocity, 1.0F / frameScale)),
                .radius = halfWidth * (1.6F + static_cast<float>(GetRandomValue(0, 100)) / 100.0F * 1.4F),
                .life = flamethrowerJetLife,
                .maxLife = flamethrowerJetLife,
                .color = [&]() -> Color
                {
                    if (heat == 0) { return Palette::Crit; }
                    if (heat == 1) { return Palette::Charge; }
                    return Palette::Accent;
                }()});
        }

        if (steps == 0)
        {
            continue;
        }

        for (size_t j = 0; j < game.run.enemies.size(); j++)
        {
            auto& enemy = game.run.enemies.at(j);
            if (!enemy.active || enemy.phased ||
                !CheckCollisionCircleLine(enemy.position, enemyCollisionRadius(enemy) + halfWidth, start, end))
            {
                continue;
            }
            damageEnemy(game, j, tick);
            recordDamage(game.run, DamageSource::Flamethrower, tick);
            if (!enemy.active)
            {
                recordWeaponKill(game, WeaponType::Flamethrower);
            }
        }

        for (auto& boss : game.run.bosses)
        {
            const Vector2 bossCenter{.x = boss.position.x + boss.size.x / 2,
                                     .y = boss.position.y + boss.size.y / 2};
            if (boss.health <= 0 || !CheckCollisionCircleLine(bossCenter, boss.size.x / 2 + halfWidth, start, end))
            {
                continue;
            }
            damageBoss(game, boss, tick, false);
            recordDamage(game.run, DamageSource::Flamethrower, tick);
        }
    }
}
