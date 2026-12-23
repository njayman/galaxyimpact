#include "update_internal.hpp"

#include <numbers>

void updateOrbitBladeContact(Game& game, float deltaTime)
{
    const auto it = std::ranges::find_if(game.run.weapons, [](const Weapon& w)
                                         { return w.type == WeaponType::Orbit; });

    if (it == game.run.weapons.end() || it->disabled)
    {
        for (auto& enemy : game.run.enemies)
        {
            enemy.orbitContact = false;
            enemy.orbitDamageAccum = 0;
        }
        for (auto& hazard : game.run.eliteHazards)
        {
            hazard.orbitContact = false;
            hazard.orbitDamageAccum = 0;
        }
        for (auto& boss : game.run.bosses)
        {
            boss.orbitContact = false;
            boss.orbitDamageAccum = 0;
        }
        return;
    }

    const Weapon& w = *it;
    float radius = orbitRadius(w.level);
    auto firstHit = static_cast<float>(weaponDamage(game, w.level));
    if (w.evolved)
    {
        radius *= 1.4F;
        firstHit *= 1.5F;
    }
    const float dps = firstHit * continuousDpsMultiplier;
    const int32_t count = orbitBladeCount(w.level);

    std::vector<Vector2> bladePositions;
    bladePositions.reserve(static_cast<size_t>(count));
    for (int32_t s = 0; s < count; s++)
    {
        bladePositions.push_back(
            orbitBladePosition(game, game.run.player.position, radius, s, count));
    }

    const auto touchesAnyBlade = [&](Vector2 pos, float targetRadius)
    {
        return std::ranges::any_of(
            bladePositions, [&](const Vector2& bp)
            { return CheckCollisionCircles(bp, orbitBladeHitRadius, pos, targetRadius); });
    };

    for (size_t j = 0; j < game.run.enemies.size(); j++)
    {
        auto& enemy = game.run.enemies.at(j);
        if (!enemy.active || enemy.phased ||
            !touchesAnyBlade(enemy.position, enemyCollisionRadius(enemy)))
        {
            enemy.orbitContact = false;
            enemy.orbitDamageAccum = 0;
            continue;
        }

        if (!enemy.orbitContact)
        {
            enemy.orbitContact = true;
            const auto hit = static_cast<int32_t>(firstHit);
            damageEnemy(game, j, hit);
            recordDamage(game.run, DamageSource::Orbit, hit);
            if (!enemy.active)
            {
                recordWeaponKill(game, WeaponType::Orbit);
            }
        }
        else
        {
            enemy.orbitDamageAccum += dps * deltaTime;
            if (enemy.orbitDamageAccum >= 1.0F)
            {
                const auto tick = static_cast<int32_t>(enemy.orbitDamageAccum);
                damageEnemy(game, j, tick);
                recordDamage(game.run, DamageSource::Orbit, tick);
                if (!enemy.active)
                {
                    recordWeaponKill(game, WeaponType::Orbit);
                }
                enemy.orbitDamageAccum -= static_cast<float>(tick);
            }
        }
    }

    for (size_t j = 0; j < game.run.eliteHazards.size(); j++)
    {
        auto& hazard = game.run.eliteHazards.at(j);
        if (!hazard.active || !touchesAnyBlade(hazard.position, EliteHazardConstants::radius))
        {
            hazard.orbitContact = false;
            hazard.orbitDamageAccum = 0;
            continue;
        }

        if (!hazard.orbitContact)
        {
            hazard.orbitContact = true;
            const auto hit = static_cast<int32_t>(firstHit);
            damageEliteHazard(game, j, hit);
            recordDamage(game.run, DamageSource::Orbit, hit);
        }
        else
        {
            hazard.orbitDamageAccum += dps * deltaTime;
            if (hazard.orbitDamageAccum >= 1.0F)
            {
                const auto tick = static_cast<int32_t>(hazard.orbitDamageAccum);
                damageEliteHazard(game, j, tick, false);
                recordDamage(game.run, DamageSource::Orbit, tick);
                hazard.orbitDamageAccum -= static_cast<float>(tick);
            }
        }
    }

    for (auto& boss : game.run.bosses)
    {
        if (boss.health <= 0)
        {
            continue;
        }
        const Rectangle bossRect{.x = boss.position.x,
                                 .y = boss.position.y,
                                 .width = boss.size.x,
                                 .height = boss.size.y};
        const bool touching = std::ranges::any_of(
            bladePositions, [&](const Vector2& bp)
            { return CheckCollisionCircleRec(bp, orbitBladeHitRadius, bossRect); });

        if (!touching)
        {
            boss.orbitContact = false;
            boss.orbitDamageAccum = 0;
            continue;
        }

        if (!boss.orbitContact)
        {
            boss.orbitContact = true;
            const auto hit = static_cast<int32_t>(firstHit);
            damageBoss(game, boss, hit, true, true);
            recordDamage(game.run, DamageSource::Orbit, hit);
        }
        else
        {
            boss.orbitDamageAccum += dps * deltaTime;
            if (boss.orbitDamageAccum >= 1.0F)
            {
                const auto tick = static_cast<int32_t>(boss.orbitDamageAccum);
                damageBoss(game, boss, tick, false, true);
                recordDamage(game.run, DamageSource::Orbit, tick);
                boss.orbitDamageAccum -= static_cast<float>(tick);
            }
        }
    }

    for (auto& asteroid : game.run.asteroids)
    {
        if (asteroid.active && touchesAnyBlade(asteroid.position, asteroid.radius))
        {
            asteroid.active = false;
            game.run.score += asteroidScore(asteroid.tier);
            breakAsteroid(game.run, asteroid);
        }
    }

    if (w.evolved)
    {
        for (auto& projectile : game.run.bossProjectiles)
        {
            if (projectile.active && !projectile.fromPlayer &&
                touchesAnyBlade(projectile.position, projectile.radius))
            {
                projectile.active = false;
            }
        }
    }
}

void updateOrbitBladeLaunch(Game& game, float deltaTime)
{
    for (auto& w : game.run.weapons)
    {
        if (w.type != WeaponType::Orbit || w.disabled)
        {
            continue;
        }

        if (w.flashTimer > 0)
        {
            w.flashTimer -= deltaTime;
        }

        const int32_t count = orbitBladeCount(w.level);
        auto dmg = static_cast<int32_t>(static_cast<float>(weaponDamage(game, w.level)) * 0.7F);
        if (w.evolved)
        {
            dmg = static_cast<int32_t>(static_cast<float>(dmg) * 1.5F);
        }

        const Vector2 dir = aimAtMouse(game);
        const float noseAngle = std::atan2(dir.y, dir.x);
        constexpr float twoPi = 2 * std::numbers::pi_v<float>;
        const float angularStep = 2 * currentShip(game).orbitSpinMult * deltaTime;

        float ringRadius = orbitRadius(w.level);
        if (w.evolved)
        {
            ringRadius *= 1.4F;
        }

        for (int32_t s = 0; s < count; s++)
        {
            const float bladeAngle = static_cast<float>(GetTime()) * 2 * currentShip(game).orbitSpinMult +
                                     static_cast<float>(s) * twoPi / static_cast<float>(count);
            float rel = std::fmod(bladeAngle - noseAngle, twoPi);
            if (rel < 0)
            {
                rel += twoPi;
            }
            if (rel >= angularStep)
            {
                continue;
            }

            const Vector2 shotDir{.x = std::cos(bladeAngle), .y = std::sin(bladeAngle)};
            const Vector2 bladePos =
                Vector2Add(game.run.player.position, Vector2Scale(shotDir, ringRadius));

            game.run.orbitBladeProjectiles.push_back(
                OrbitBladeProjectile{.position = bladePos,
                                     .velocity = Vector2Scale(shotDir, orbitProjectileSpeed),
                                     .radius = orbitProjectileRadius,
                                     .damage = dmg,
                                     .active = true,
                                     .evolved = w.evolved});

            w.flashTimer = orbitRegrowDuration;
            playSFX(game, game.resources.sounds.homingLaunch);
        }
    }
}

void updatePiercingProjectiles(Game& game, float deltaTime,
                               std::vector<OrbitBladeProjectile>& projectiles, DamageSource source,
                               bool despawnOnCameraExit)
{
    for (auto& proj : projectiles)
    {
        if (!proj.active)
        {
            continue;
        }

        proj.position =
            Vector2Add(proj.position, Vector2Scale(proj.velocity, deltaTime * frameScale));

        const bool offscreen =
            despawnOnCameraExit
                ? isOutsideCameraView(game, proj.position, cameraDespawnMargin)
                : Vector2Distance(proj.position, game.run.player.position) > entityDespawnRadius;
        if (offscreen)
        {
            proj.active = false;
            continue;
        }

        for (size_t j = 0; j < game.run.enemies.size(); j++)
        {
            auto& enemy = game.run.enemies.at(j);
            if (enemy.active && !enemy.phased &&
                CheckCollisionCircles(proj.position, proj.radius, enemy.position,
                                      enemyCollisionRadius(enemy)))
            {
                damageEnemy(game, j, proj.damage);
                recordDamage(game.run, source, proj.damage);
            }
        }

        for (size_t j = 0; j < game.run.eliteHazards.size(); j++)
        {
            auto& hazard = game.run.eliteHazards.at(j);
            if (hazard.active && CheckCollisionCircles(proj.position, proj.radius, hazard.position,
                                                       EliteHazardConstants::radius))
            {
                damageEliteHazard(game, j, proj.damage);
                recordDamage(game.run, source, proj.damage);
            }
        }

        for (auto& boss : game.run.bosses)
        {
            if (boss.health <= 0)
            {
                continue;
            }
            const Rectangle bossRect{.x = boss.position.x,
                                     .y = boss.position.y,
                                     .width = boss.size.x,
                                     .height = boss.size.y};
            if (CheckCollisionCircleRec(proj.position, proj.radius, bossRect))
            {
                damageBoss(game, boss, proj.damage, true, source == DamageSource::Orbit);
                recordDamage(game.run, source, proj.damage);
            }
        }

        for (auto& asteroid : game.run.asteroids)
        {
            if (asteroid.active && CheckCollisionCircles(proj.position, proj.radius,
                                                         asteroid.position, asteroid.radius))
            {
                asteroid.active = false;
                game.run.score += asteroidScore(asteroid.tier);
                breakAsteroid(game.run, asteroid);
            }
        }
    }

    std::erase_if(projectiles, [](const OrbitBladeProjectile& p) { return !p.active; });
}

void updateOrbitBladeProjectiles(Game& game, float deltaTime)
{
    updatePiercingProjectiles(game, deltaTime, game.run.orbitBladeProjectiles, DamageSource::Orbit,
                              false);
}

void updateBeamContact(Game& game, float deltaTime)
{
    const auto it = std::ranges::find_if(game.run.weapons, [](const Weapon& w)
                                         { return w.type == WeaponType::Beam; });

    if (it == game.run.weapons.end() || it->disabled)
    {
        for (auto& enemy : game.run.enemies)
        {
            enemy.beamContact = false;
            enemy.beamDamageAccum = 0;
        }
        for (auto& hazard : game.run.eliteHazards)
        {
            hazard.beamContact = false;
            hazard.beamDamageAccum = 0;
        }
        for (auto& boss : game.run.bosses)
        {
            boss.beamContact = false;
            boss.beamDamageAccum = 0;
        }
        return;
    }

    const Weapon& w = *it;
    const Vector2 dir = beamAimDirection(game, w.evolved);
    const float length = beamLength(game, w.level, w.evolved);
    auto firstHit = static_cast<float>(weaponDamage(game, w.level)) * beamDamageMult;
    if (w.evolved)
    {
        firstHit *= 1.5F;
    }
    const float dps = firstHit * continuousDpsMultiplier;
    const Vector2 start = game.run.player.position;
    const Vector2 end = Vector2Add(start, Vector2Scale(dir, length));

    for (size_t j = 0; j < game.run.enemies.size(); j++)
    {
        auto& enemy = game.run.enemies.at(j);
        if (!enemy.active || enemy.phased ||
            !CheckCollisionCircleLine(
                enemy.position, enemyCollisionRadius(enemy), start, end))
        {
            enemy.beamContact = false;
            enemy.beamDamageAccum = 0;
            continue;
        }

        if (!enemy.beamContact)
        {
            enemy.beamContact = true;
            const auto hit = static_cast<int32_t>(firstHit);
            damageEnemy(game, j, hit);
            recordDamage(game.run, DamageSource::Beam, hit);
            if (!enemy.active)
            {
                recordWeaponKill(game, WeaponType::Beam);
            }
        }
        else
        {
            enemy.beamDamageAccum += dps * deltaTime;
            if (enemy.beamDamageAccum >= 1.0F)
            {
                const auto tick = static_cast<int32_t>(enemy.beamDamageAccum);
                damageEnemy(game, j, tick);
                recordDamage(game.run, DamageSource::Beam, tick);
                if (!enemy.active)
                {
                    recordWeaponKill(game, WeaponType::Beam);
                }
                enemy.beamDamageAccum -= static_cast<float>(tick);
            }
        }
    }

    for (size_t j = 0; j < game.run.eliteHazards.size(); j++)
    {
        auto& hazard = game.run.eliteHazards.at(j);
        if (!hazard.active ||
            !CheckCollisionCircleLine(hazard.position, EliteHazardConstants::radius, start, end))
        {
            hazard.beamContact = false;
            hazard.beamDamageAccum = 0;
            continue;
        }

        if (!hazard.beamContact)
        {
            hazard.beamContact = true;
            const auto hit = static_cast<int32_t>(firstHit);
            damageEliteHazard(game, j, hit);
            recordDamage(game.run, DamageSource::Beam, hit);
        }
        else
        {
            hazard.beamDamageAccum += dps * deltaTime;
            if (hazard.beamDamageAccum >= 1.0F)
            {
                const auto tick = static_cast<int32_t>(hazard.beamDamageAccum);
                damageEliteHazard(game, j, tick, false);
                recordDamage(game.run, DamageSource::Beam, tick);
                hazard.beamDamageAccum -= static_cast<float>(tick);
            }
        }
    }

    for (auto& boss : game.run.bosses)
    {
        if (boss.health <= 0)
        {
            continue;
        }
        const Vector2 bossCenter{.x = boss.position.x + boss.size.x / 2,
                                 .y = boss.position.y + boss.size.y / 2};
        if (!CheckCollisionCircleLine(bossCenter, boss.size.x / 2, start, end))
        {
            boss.beamContact = false;
            boss.beamDamageAccum = 0;
            continue;
        }

        if (!boss.beamContact)
        {
            boss.beamContact = true;
            const auto hit = static_cast<int32_t>(firstHit);
            damageBoss(game, boss, hit, true, true);
            recordDamage(game.run, DamageSource::Beam, hit);
        }
        else
        {
            boss.beamDamageAccum += dps * deltaTime;
            if (boss.beamDamageAccum >= 1.0F)
            {
                const auto tick = static_cast<int32_t>(boss.beamDamageAccum);
                damageBoss(game, boss, tick, false, true);
                recordDamage(game.run, DamageSource::Beam, tick);
                boss.beamDamageAccum -= static_cast<float>(tick);
            }
        }
    }

    for (auto& asteroid : game.run.asteroids)
    {
        if (asteroid.active &&
            CheckCollisionCircleLine(asteroid.position, asteroid.radius, start, end))
        {
            asteroid.active = false;
            game.run.score += asteroidScore(asteroid.tier);
            breakAsteroid(game.run, asteroid);
        }
    }
}
