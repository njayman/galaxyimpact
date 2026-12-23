#include "update_internal.hpp"

#include <numbers>

void updateNerveBallProjectiles(Game& game, float deltaTime)
{
    updatePiercingProjectiles(game, deltaTime, game.run.nerveBallProjectiles, DamageSource::Nerve,
                              true);
}

void updateNerveSpiralProjectiles(Game& game, float deltaTime)
{
    for (auto& spiral : game.run.nerveSpiralProjectiles)
    {
        if (!spiral.active)
        {
            continue;
        }

        spiral.age += deltaTime;
        spiral.origin = Vector2Add(
            spiral.origin, Vector2Scale(spiral.direction, spiral.speed * deltaTime * frameScale));
        const Vector2& center = spiral.origin;

        if (spiral.age >= spiral.life || isOutsideCameraView(game, center, cameraDespawnMargin))
        {
            spiral.active = false;
            continue;
        }

        for (int32_t s = 0; s < spiral.bladeCount; s++)
        {
            const float angle = spiral.age * nerveSpiralSpinSpeed +
                                static_cast<float>(s) * 2 * std::numbers::pi_v<float> /
                                    static_cast<float>(spiral.bladeCount);
            const Vector2 bladePos =
                Vector2Add(center, Vector2{.x = std::cos(angle) * spiral.spinRadius,
                                           .y = std::sin(angle) * spiral.spinRadius});

            for (size_t j = 0; j < game.run.enemies.size(); j++)
            {
                auto& enemy = game.run.enemies.at(j);
                if (enemy.active && !enemy.phased &&
                    CheckCollisionCircles(bladePos, orbitBladeHitRadius * 2.0F, enemy.position,
                                          enemyCollisionRadius(enemy)))
                {
                    damageEnemy(game, j, spiral.damagePerBlade);
                    recordDamage(game.run, DamageSource::Nerve, spiral.damagePerBlade);
                    if (!enemy.active)
                    {
                        recordDashOrNerveKill(game);
                    }
                }
            }

            for (size_t j = 0; j < game.run.eliteHazards.size(); j++)
            {
                auto& hazard = game.run.eliteHazards.at(j);
                if (hazard.active &&
                    CheckCollisionCircles(bladePos, orbitBladeHitRadius * 2.0F, hazard.position,
                                          EliteHazardConstants::radius))
                {
                    damageEliteHazard(game, j, spiral.damagePerBlade);
                    recordDamage(game.run, DamageSource::Nerve, spiral.damagePerBlade);
                }
            }

            for (auto& boss : game.run.bosses)
            {
                if (boss.health <= 0)
                {
                    continue;
                }
                if (boss.isKraken && boss.krakenCoreExposedTimer <= 0 && boss.qteStunTimer <= 0)
                {
                    continue;
                }
                const Rectangle bossRect{.x = boss.position.x,
                                         .y = boss.position.y,
                                         .width = boss.size.x,
                                         .height = boss.size.y};
                if (CheckCollisionCircleRec(bladePos, orbitBladeHitRadius * 2.0F, bossRect))
                {
                    damageBoss(game, boss, spiral.damagePerBlade);
                    recordDamage(game.run, DamageSource::Nerve, spiral.damagePerBlade);
                }
            }

            for (auto& asteroid : game.run.asteroids)
            {
                if (asteroid.active && CheckCollisionCircles(bladePos, orbitBladeHitRadius * 2.0F,
                                                             asteroid.position, asteroid.radius))
                {
                    asteroid.active = false;
                    game.run.score += asteroidScore(asteroid.tier);
                    breakAsteroid(game.run, asteroid);
                }
            }
        }
    }

    std::erase_if(game.run.nerveSpiralProjectiles,
                  [](const NerveSpiralProjectile& s) { return !s.active; });
}

// Whether the current ship's signature weapon (its default, whose Nerve burst it fires) is evolved.
auto signatureEvolved(const Game& game) -> bool
{
    const WeaponType signature = currentShip(game).defaultWeapon;
    return std::ranges::any_of(game.run.weapons, [&](const Weapon& w) { return w.type == signature && w.evolved; });
}

// Laser Storm, the Interceptor's Nerve burst: a 2.5 s barrage of Laser Shots streaks, sprayed
// wherever the ship aims while it lasts (updateNerveLaserStorm).
void fireNerveLaserStorm(Game& game)
{
    game.run.nerveStormTimer = nerveStormDuration;
    game.run.nerveStormEmit = 0;
    playSFX(game, game.resources.sounds.nerveRelease);
    duckBGM(game);
    triggerShake(game, 10, 0.3F);
    triggerHitPause(game, 0.08F);
}

void updateNerveLaserStorm(Game& game, float deltaTime)
{
    if (game.run.nerveStormTimer <= 0)
    {
        return;
    }
    game.run.nerveStormTimer -= deltaTime;
    game.run.nerveStormEmit += static_cast<float>(nerveStormStreaks) / nerveStormDuration * deltaTime;
    const bool evolved = signatureEvolved(game);
    const Color color = evolved ? evolvedWeaponColor(WeaponType::LaserShots) : weaponColor(WeaponType::LaserShots);
    const Vector2 dir = aimAtMouse(game);
    const Vector2 nose =
        Vector2Add(game.run.player.position, Vector2Scale(dir, game.run.player.radius * 1.05F));
    const Vector2 side{.x = -dir.y, .y = dir.x};
    const auto jitter = [](float range)
    { return static_cast<float>(GetRandomValue(-100, 100)) / 100.0F * range; };
    for (; game.run.nerveStormEmit >= 1.0F; game.run.nerveStormEmit -= 1.0F)
    {
        const Vector2 d = Vector2Rotate(dir, jitter(nerveStormSpreadDeg) * DEG2RAD);
        const auto ahead = static_cast<float>(GetRandomValue(0, 140));
        const Vector2 start =
            Vector2Add(Vector2Add(nose, Vector2Scale(side, jitter(30.0F))), Vector2Scale(d, ahead));
        game.run.bullets.push_back(Bullet{
            .position = start,
            .velocity =
                Vector2Scale(d, projectileSpeed * laserShotSpeedMult * 1.5F * (1.0F + jitter(0.1F))),
            .radius = 2.0F,
            .color = color,
            .active = true,
            .damage = nerveBurstDamage / nerveStormDamageDivisor,
            .source = DamageSource::Nerve,
            .streak = laserShotStreak * 1.8F * (1.0F + jitter(0.3F)),
            .halfWidth = 2.0F,
            .traveled = ahead,
            .evolved = evolved});
    }
}

void fireNerveBladeTornado(Game& game)
{
    const Vector2 dir = aimAtMouse(game);

    int32_t count = 4;
    if (const auto it = std::ranges::find_if(game.run.weapons, [](const Weapon& w)
                                             { return w.type == WeaponType::Orbit; });
        it != game.run.weapons.end())
    {
        count = orbitBladeCount(it->level);
    }

    const int32_t dmgPerBlade = std::max(1, nerveBurstDamage / (count * 3));

    game.run.nerveSpiralProjectiles.push_back(
        NerveSpiralProjectile{.origin = game.run.player.position,
                              .direction = dir,
                              .age = 0,
                              .speed = 9.0F,
                              .life = 8.0F,
                              .spinRadius = 200.0F,
                              .bladeCount = count,
                              .damagePerBlade = dmgPerBlade,
                              .active = true,
                              .evolved = signatureEvolved(game)});

    playSFX(game, game.resources.sounds.nerveRelease);
    duckBGM(game);
    triggerShake(game, 10, 0.3F);
    triggerHitPause(game, 0.08F);
}

void fireNerveBall(Game& game)
{
    const Vector2 dir = aimAtMouse(game);
    const int32_t dmg = std::max(1, nerveBurstDamage / 4);

    game.run.nerveBallProjectiles.push_back(
        OrbitBladeProjectile{.position = game.run.player.position,
                             .velocity = Vector2Scale(dir, 8.0F),
                             .radius = 110.0F,
                             .damage = dmg,
                             .active = true,
                             .evolved = signatureEvolved(game)});

    playSFX(game, game.resources.sounds.nerveRelease);
    duckBGM(game);
    triggerShake(game, 10, 0.3F);
    triggerHitPause(game, 0.08F);
}

void fireNerveBurst(Game& game)
{
    switch (static_cast<ShipClass>(game.resources.settings.shipIndex))
    {
    case ShipClass::Bastion:
        fireNerveBladeTornado(game);
        break;
    case ShipClass::Interceptor:
        fireNerveLaserStorm(game);
        break;
    case ShipClass::Ranger:
    case ShipClass::Count:
    default:
        fireNerveBall(game);
        break;
    }
}
