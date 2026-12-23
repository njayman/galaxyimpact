#include "update_internal.hpp"

auto resolveExpandingWaveHit(GameplayState& run, Vector2 from, float radius,
                             bool allowDash) -> WaveHitResult
{
    const float distToPlayer = Vector2Distance(from, run.player.position);
    const bool inDanger = distToPlayer <= bossConstants::maxSlamRadius + run.player.radius;
    const bool dashProtected = allowDash && run.player.dashing;

    if (inDanger &&
        (run.player.shieldActive || dashProtected || run.player.shieldStacks > 0))
    {
        if (!run.player.shieldActive && !dashProtected && run.player.shieldStacks > 0)
        {
            run.player.shieldStacks--;
        }
        return WaveHitResult{.resolved = true, .hit = false};
    }

    if (distToPlayer <= radius + run.player.radius)
    {
        return WaveHitResult{.resolved = true, .hit = true};
    }

    return WaveHitResult{.resolved = false, .hit = false};
}

void spawnMines(Game& game, const Weapon& weapon)
{
    const int count = mineCount(weapon.level, weapon.evolved);
    const float radius = mineRadius(weapon.evolved);
    const int32_t dmg = mineDamage(game, weapon.level, weapon.evolved);

    for (int i = 0; i < count; i++)
    {
        const float angle = static_cast<float>(GetRandomValue(0, 359)) * DEG2RAD;
        const auto dist = static_cast<float>(GetRandomValue(20, 50));
        const Vector2 pos =
            Vector2Add(game.run.player.position,
                       Vector2{.x = std::cos(angle) * dist, .y = std::sin(angle) * dist});

        game.run.mines.push_back(Mine{.position = pos,
                                      .velocity = Vector2{},
                                      .fuse = mineLifetime,
                                      .radius = radius,
                                      .damage = dmg,
                                      .active = true,
                                      .evolved = weapon.evolved});
    }
}

void detonateMine(Game& game, size_t index)
{
    Mine& mine = game.run.mines.at(index);
    if (!mine.active)
    {
        return;
    }
    mine.active = false;
    aoePulse(game, mine.position, mine.radius, mine.damage, DamageSource::Mine);

    if (!mine.evolved)
    {
        return;
    }
    constexpr float chainRadius = 80.0F;
    const Vector2 origin = mine.position;
    for (size_t j = 0; j < game.run.mines.size(); j++)
    {
        if (j == index)
        {
            continue;
        }
        const Mine& other = game.run.mines.at(j);
        if (other.active && other.evolved && Vector2Distance(origin, other.position) <= chainRadius)
        {
            detonateMine(game, j);
        }
    }
}

void updateMines(Game& game, float deltaTime)
{
    for (size_t i = 0; i < game.run.mines.size(); i++)
    {
        Mine& mine = game.run.mines.at(i);
        if (!mine.active)
        {
            continue;
        }

        bool detonate = false;

        if (mine.evolved)
        {
            auto target = nearestEnemyWithin(game.run, mine.position, mineSeekRadius);
            if (!target.has_value())
            {
                target = nearestAsteroidWithin(game.run, mine.position, mineSeekRadius);
            }

            if (target.has_value())
            {
                const Vector2 dir = Vector2Subtract(*target, mine.position);
                if (Vector2Length(dir) <= mine.radius)
                {
                    detonate = true;
                }
                else
                {
                    mine.velocity = Vector2Scale(Vector2Normalize(dir), mineHomeSpeed);
                }
            }
            else
            {
                mine.velocity = Vector2{};
            }

            mine.position =
                Vector2Add(mine.position, Vector2Scale(mine.velocity, deltaTime * frameScale));
        }
        else if (nearestEnemyWithin(game.run, mine.position, mine.radius).has_value())
        {

            detonate = true;
        }

        mine.fuse -= deltaTime;
        if (mine.fuse <= 0)
        {
            detonate = true;
        }

        if (detonate)
        {
            detonateMine(game, i);
        }
    }
}

void updateWeapons(Game& game, float deltaTime)
{
    for (auto& w : game.run.weapons)
    {
        if (w.flashTimer > 0)
        {
            w.flashTimer -= deltaTime;
        }

        if (w.disabled)
        {
            continue;
        }

        if (w.type == WeaponType::Orbit || w.type == WeaponType::Beam)
        {

            continue;
        }

        w.timer -= deltaTime;
        if (w.timer > 0)
        {
            continue;
        }
        w.timer = weaponCooldown(game, w.type, w.level, w.evolved);

        switch (w.type)
        {
        case WeaponType::Forward:
        {
            const Vector2 dir = aimAtMouse(game);

            const int32_t shots = std::min(2, 1 + w.level / 4);
            constexpr float spread = 10;
            auto dmg = static_cast<int32_t>(static_cast<float>(weaponDamage(game, w.level)) *
                                            forwardDamageMult);
            Color color = weaponColor(w.type);
            if (w.evolved)
            {
                dmg = static_cast<int32_t>(static_cast<float>(dmg) * 1.5F);
                color = evolvedWeaponColor(w.type);
            }
            for (int32_t s = 0; s < shots; s++)
            {
                const float angleOffset =
                    (static_cast<float>(s) - static_cast<float>(shots - 1) / 2) * spread * DEG2RAD;
                const float cosA = std::cos(angleOffset);
                const float sinA = std::sin(angleOffset);
                const Vector2 rotated{.x = dir.x * cosA - dir.y * sinA,
                                      .y = dir.x * sinA + dir.y * cosA};
                game.run.bullets.push_back(Bullet{
                    .position = game.run.player.position,
                    .velocity =
                        Vector2Scale(rotated, projectileSpeed * currentShip(game).bulletSpeedMult),
                    .radius = projectileSize,
                    .color = color,
                    .active = true,
                    .damage = dmg,
                    .pierceRemaining = 0,
                    .ricochetRemaining = ricochetLevel(game.run),
                    .source = DamageSource::Forward,
                    .ricochetThenPhase = w.evolved,
                    .evolved = w.evolved});
            }
            playSFX(game, game.resources.sounds.shoot);
            break;
        }
        case WeaponType::Homing:
        {
            const int missiles = w.evolved ? 2 : 1;
            int32_t dmg = weaponDamage(game, w.level);
            if (w.evolved)
            {
                dmg = static_cast<int32_t>(static_cast<float>(dmg) * 1.5F);
            }
            bool fired = false;
            std::optional<Vector2> firstTarget;
            for (int m = 0; m < missiles; m++)
            {
                const auto target =
                    (w.evolved && m > 0 && firstTarget.has_value())
                        ? nearestEnemyExcluding(game.run, game.run.player.position, *firstTarget)
                        : nearestEnemy(game.run, game.run.player.position);
                bool huntingNewTarget = false;
                Vector2 dir{};
                if (target.has_value())
                {
                    dir = Vector2Normalize(Vector2Subtract(*target, game.run.player.position));
                    if (m == 0)
                    {
                        firstTarget = target;
                    }
                }
                else if (w.evolved && firstTarget.has_value())
                {

                    dir = Vector2Normalize(Vector2Subtract(*firstTarget, game.run.player.position));
                    huntingNewTarget = true;
                }
                else
                {
                    continue;
                }
                game.run.bossProjectiles.push_back(
                    BossProjectile{.position = game.run.player.position,
                                   .velocity = Vector2Scale(dir, homingProjSpeed * 1.5F),
                                   .radius = 6,
                                   .homing = true,
                                   .active = true,
                                   .fromPlayer = true,
                                   .damage = dmg,
                                   .huntingNewTarget = huntingNewTarget,
                                   .ricochetRemaining = ricochetLevel(game.run)});
                fired = true;
            }
            if (fired)
            {
                playSFX(game, game.resources.sounds.homingLaunch);
            }
            break;
        }
        case WeaponType::Shock:
        {
            const float radius = shockwaveRadius(w.level, w.evolved);
            auto dmg = static_cast<int32_t>(static_cast<float>(weaponDamage(game, w.level)) *
                                            shockDamageMult);
            if (w.evolved)
            {
                dmg = static_cast<int32_t>(static_cast<float>(dmg) * 1.5F);
                if (game.run.player.health < game.run.player.maxHealth)
                {
                    game.run.player.health++;
                }
            }
            {
                float knockback = shockKnockbackBase + static_cast<float>(w.level) * shockKnockbackPerLevel;
                if (w.evolved)
                {
                    knockback += shockEvolvedKnockbackBonus;
                }
                const float bossSlowMult = std::clamp(
                    shockBossSlowMultBase - static_cast<float>(w.level) * shockBossSlowMultPerLevel,
                    shockBossSlowMultMin, 1.0F);
                aoePulse(game, game.run.player.position, radius, dmg, DamageSource::Shock, knockback,
                         bossSlowMult, shockBossSlowDuration, shockProjectileRepelForce);
            }
            w.flashTimer = UpdateConstants::shockFlashDuration;
            break;
        }
        case WeaponType::Mine:
            spawnMines(game, w);
            break;
        case WeaponType::FlakCannon:
        {
            const Vector2 dir = aimAtMouse(game);
            const int32_t pellets = 3 + (w.level >= 2 ? 2 : 0);
            const auto dmg = static_cast<int32_t>(static_cast<float>(weaponDamage(game, w.level)) *
                                                  flakCannonDamageMult);
            const bool pierces = w.level >= 3;
            for (int32_t s = 0; s < pellets; s++)
            {
                const float angleOffset =
                    (static_cast<float>(s) - static_cast<float>(pellets - 1) / 2) * 8.0F * DEG2RAD;
                const float cosA = std::cos(angleOffset);
                const float sinA = std::sin(angleOffset);
                const Vector2 rotated{.x = dir.x * cosA - dir.y * sinA,
                                      .y = dir.x * sinA + dir.y * cosA};
                game.run.bullets.push_back(Bullet{
                    .position = game.run.player.position,
                    .velocity =
                        Vector2Scale(rotated, projectileSpeed * currentShip(game).bulletSpeedMult),
                    .radius = projectileSize,
                    .color = weaponColor(w.type),
                    .active = true,
                    .damage = dmg,
                    .pierceRemaining = pierces ? 1 : 0,
                    .ricochetRemaining = pierces ? 0 : ricochetLevel(game.run),
                    .splashRadius = flakSplashRadius,
                    .source = DamageSource::FlakCannon});
            }
            playSFX(game, game.resources.sounds.shoot);
            break;
        }
        case WeaponType::Railgun:
        {
            const Vector2 dir = aimAtMouse(game);
            auto dmg = static_cast<int32_t>(static_cast<float>(weaponDamage(game, w.level)) *
                                            railgunBaseDamageMult);
            if (w.level >= 3)
            {
                dmg = static_cast<int32_t>(static_cast<float>(dmg) * 1.3F);
            }
            game.run.bullets.push_back(Bullet{
                .position = game.run.player.position,
                .velocity =
                    Vector2Scale(dir, projectileSpeed * 1.6F * currentShip(game).bulletSpeedMult),
                .radius = projectileSize * 1.5F,
                .color = Palette::Crit,
                .active = true,
                .damage = dmg,
                .pierceRemaining = 999,
                .source = DamageSource::Railgun});
            playSFX(game, game.resources.sounds.shoot);
            break;
        }
        case WeaponType::LaserShots:
        {
            const Vector2 dir = aimAtMouse(game);
            const float lengthMult = currentShip(game).beamLengthMult;
            const Vector2 nose = Vector2Add(game.run.player.position,
                                            Vector2Scale(dir, game.run.player.radius * 1.05F));
            const auto jitter = [](float range)
            { return static_cast<float>(GetRandomValue(-100, 100)) / 100.0F * range; };
            const auto baseDamage = static_cast<float>(weaponDamage(game, w.level));
            // A loose barrage: a few thin streaks scattered across a wide field in angle,
            // side offset, start position and length, so it reads as a volley, not one line.
            // Evolved: twice the streaks, longer, pink and harder hitting.
            const int32_t streaks = (3 + w.level / 4) * (w.evolved ? laserEvoCountMult : 1);
            const auto dmg = std::max(
                1, static_cast<int32_t>(baseDamage * laserShotDamageMult * (w.evolved ? laserEvoDamageMult : 1.0F)));
            const Vector2 side{.x = -dir.y, .y = dir.x};
            // Each level widens the field a bit: +8%/level, so 1.64x at level 8.
            const float field = 1.0F + 0.08F * static_cast<float>(w.level);
            for (int32_t s = 0; s < streaks; s++)
            {
                const Vector2 d =
                    Vector2Rotate(dir, jitter(laserShotSpreadDeg * field) * DEG2RAD);
                const auto ahead = static_cast<float>(GetRandomValue(0, 45));
                const Vector2 start = Vector2Add(
                    Vector2Add(nose,
                               Vector2Scale(side, jitter(laserShotFieldHalfWidth * field))),
                    Vector2Scale(d, ahead));
                game.run.bullets.push_back(Bullet{
                    .position = start,
                    .velocity = Vector2Scale(d, projectileSpeed * laserShotSpeedMult * (1.0F + jitter(0.06F))),
                    .radius = laserShotHalfWidth,
                    .color = w.evolved ? evolvedWeaponColor(w.type) : weaponColor(w.type),
                    .active = true,
                    .damage = dmg,
                    .source = DamageSource::LaserShots,
                    .streak = laserShotStreak * lengthMult * (w.evolved ? laserEvoLengthMult : 1.0F) * (1.0F + jitter(0.3F)),
                    .halfWidth = laserShotHalfWidth,
                    .traveled = ahead,
                    .evolved = w.evolved});
            }
            playSFX(game, game.resources.sounds.shoot);
            break;
        }
        case WeaponType::Sniper:
        {
            if (const auto target = farthestEnemy(game.run, game.run.player.position);
                target.has_value())
            {
                const Vector2 dir =
                    Vector2Normalize(Vector2Subtract(*target, game.run.player.position));
                auto dmg = static_cast<int32_t>(static_cast<float>(weaponDamage(game, w.level)) *
                                                sniperDamageMult);
                if (w.level >= 3)
                {
                    dmg = static_cast<int32_t>(static_cast<float>(dmg) * 1.3F);
                }
                const Vector2 start = game.run.player.position;
                const Vector2 end = Vector2Add(start, Vector2Scale(dir, sniperLineLength));
                sniperLineHit(game, start, end, dmg);
                game.run.sniperShots.push_back(
                    ChainLightningBolt{.from = start, .to = end, .timer = sniperLineFlashDuration});
                playSFX(game, game.resources.sounds.shoot);
            }
            break;
        }
        case WeaponType::ChainLightning:
            fireChainLightning(game, w);
            break;
        case WeaponType::TurretDeploy:
        {
            const int32_t count = w.level >= 3 ? 2 : 1;
            for (int32_t s = 0; s < count; s++)
            {
                game.run.turrets.push_back(Turret{.position = game.run.player.position,
                                                  .life = turretLife + (w.level >= 2 ? 4.0F : 0.0F),
                                                  .fireTimer = turretFireInterval});
            }
            break;
        }
        case WeaponType::Ricochet:
            game.run.bullets.push_back(
                Bullet{.position = game.run.player.position,
                       .velocity = Vector2Scale(aimAtMouse(game), projectileSpeed * currentShip(game).bulletSpeedMult),
                       .radius = ricochetDiscRadius,
                       .color = weaponColor(w.type),
                       .active = true,
                       .damage = std::max(1, static_cast<int32_t>(static_cast<float>(weaponDamage(game, w.level)) *
                                                                  ricochetDiscDamageMult)),
                       .ricochetRemaining = w.level + ricochetDiscExtraBounces,
                       .source = DamageSource::Ricochet});
            playSFX(game, game.resources.sounds.shoot);
            break;
        case WeaponType::FollowerDrone:
        case WeaponType::LaserDrone:
        case WeaponType::Flamethrower:
        case WeaponType::Orbit:
        case WeaponType::Beam:
        case WeaponType::Count:
            break;
        }
    }
}

void recordDamage(GameplayState& run, DamageSource source, int32_t amount)
{
    run.damageMeter.bySource.at(static_cast<size_t>(source)) += amount;
    run.damageMeter.total += amount;
}

void aoePulse(Game& game, Vector2 center, float radius, int32_t dmg, DamageSource source,
              float knockback, float bossSlowMult, float bossSlowDuration,
              float projectileRepelForce)
{
    bool hitAny = false;

    for (size_t j = 0; j < game.run.enemies.size(); j++)
    {
        auto& enemy = game.run.enemies.at(j);
        if (enemy.active && !enemy.phased &&
            Vector2Distance(center, enemy.position) <=
                radius + enemyCollisionRadius(enemy))
        {
            damageEnemy(game, j, dmg);
            recordDamage(game.run, source, dmg);
            if (!enemy.active && (source == DamageSource::Mine || source == DamageSource::Shock))
            {
                recordWeaponKill(game, source == DamageSource::Mine ? WeaponType::Mine
                                                                    : WeaponType::Shock);
            }
            if (knockback > 0 && Vector2Distance(center, enemy.position) > 0.01F)
            {
                const Vector2 pushDir = Vector2Normalize(Vector2Subtract(enemy.position, center));
                enemy.position = Vector2Add(enemy.position, Vector2Scale(pushDir, knockback));
            }
            hitAny = true;
        }
    }

    for (size_t j = 0; j < game.run.eliteHazards.size(); j++)
    {
        const auto& hazard = game.run.eliteHazards.at(j);
        if (hazard.active &&
            Vector2Distance(center, hazard.position) <= radius + EliteHazardConstants::radius)
        {
            damageEliteHazard(game, j, dmg);
            recordDamage(game.run, source, dmg);
            hitAny = true;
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
        const float bossRadius = std::max(boss.size.x, boss.size.y) / 2;
        if (Vector2Distance(center, bossCenter) <= radius + bossRadius)
        {
            damageBoss(game, boss, dmg);
            recordDamage(game.run, source, dmg);
            if (bossSlowDuration > 0)
            {
                // Bosses are too heavy to knock back, so the same hit slows them (and any
                // in-progress dash) instead of shoving their position.
                boss.shockwaveSlowTimer = std::max(boss.shockwaveSlowTimer, bossSlowDuration);
                boss.shockwaveSlowMult = std::min(boss.shockwaveSlowMult, bossSlowMult);
            }
            hitAny = true;
        }
    }

    if (projectileRepelForce > 0)
    {
        for (auto& proj : game.run.bossProjectiles)
        {
            if (!proj.active || proj.fromPlayer ||
                Vector2Distance(center, proj.position) > radius + proj.radius)
            {
                continue;
            }
            const Vector2 pushDir = Vector2Distance(center, proj.position) > 0.01F
                                        ? Vector2Normalize(Vector2Subtract(proj.position, center))
                                        : Vector2{.x = 0, .y = -1};
            const float speed = Vector2Length(proj.velocity);
            proj.velocity = Vector2Scale(pushDir, speed > 0.01F ? speed : projectileRepelForce);
            proj.position = Vector2Add(proj.position, Vector2Scale(pushDir, projectileRepelForce));
            proj.homing = false; // otherwise it just curves straight back at the player
            hitAny = true;
        }
    }

    for (auto& asteroid : game.run.asteroids)
    {
        if (asteroid.active &&
            Vector2Distance(center, asteroid.position) <= radius + asteroid.radius)
        {
            asteroid.active = false;
            game.run.score += asteroidScore(asteroid.tier);
            breakAsteroid(game.run, asteroid);
            hitAny = true;
        }
    }

    if (hitAny && source != DamageSource::Mine && source != DamageSource::ChainReaction)
    {
        playSFX(game, game.resources.sounds.explosion);
    }
}
