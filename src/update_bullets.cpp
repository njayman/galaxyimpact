#include "update_internal.hpp"

void sniperLineHit(Game& game, Vector2 start, Vector2 end, int32_t dmg)
{
    for (size_t j = 0; j < game.run.enemies.size(); j++)
    {
        const auto& enemy = game.run.enemies.at(j);
        if (enemy.active && !enemy.phased &&
            CheckCollisionCircleLine(enemy.position, enemyCollisionRadius(enemy), start, end))
        {
            damageEnemy(game, j, dmg);
            recordDamage(game.run, DamageSource::Sniper, dmg);
            if (!enemy.active)
            {
                recordWeaponKill(game, WeaponType::Sniper);
            }
        }
    }

    for (size_t j = 0; j < game.run.eliteHazards.size(); j++)
    {
        const auto& hazard = game.run.eliteHazards.at(j);
        if (hazard.active &&
            CheckCollisionCircleLine(hazard.position, EliteHazardConstants::radius, start, end))
        {
            damageEliteHazard(game, j, dmg);
            recordDamage(game.run, DamageSource::Sniper, dmg);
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
        if (CheckCollisionCircleLine(bossCenter, boss.size.x / 2, start, end))
        {
            damageBoss(game, boss, dmg, true, true);
            recordDamage(game.run, DamageSource::Sniper, dmg);
        }
    }
}

void updateSniperShots(GameplayState& run, float deltaTime)
{
    for (auto& bolt : run.sniperShots)
    {
        bolt.timer -= deltaTime;
    }
    std::erase_if(run.sniperShots, [](const ChainLightningBolt& bolt)
                  { return bolt.timer <= 0; });

}

namespace
{
// Laser bolts hit along their whole drawn shape; every other bullet at its head.
auto bulletTouchesCircle(const Bullet& bullet, Vector2 center, float radius) -> bool
{
    if (bullet.streak <= 0)
    {
        return CheckCollisionCircles(bullet.position, bullet.radius, center, radius);
    }
    const LaserShape shape = laserShape(bullet);
    for (int k = 0; k + 1 < shape.count; k++)
    {
        if (CheckCollisionCircleLine(center, radius + bullet.halfWidth,
                                     shape.points.at(static_cast<size_t>(k)),
                                     shape.points.at(static_cast<size_t>(k) + 1)))
        {
            return true;
        }
    }
    return false;
}

auto bulletTouchesRect(const Bullet& bullet, Rectangle rect) -> bool
{
    if (bullet.streak <= 0)
    {
        return CheckCollisionCircleRec(bullet.position, bullet.radius, rect);
    }
    // ponytail: samples the bolt's points, not its segments; fine while points sit closer
    // together than a boss is wide (an arc spaces 21 points over its length).
    const LaserShape shape = laserShape(bullet);
    for (int k = 0; k < shape.count; k++)
    {
        if (CheckCollisionCircleRec(shape.points.at(static_cast<size_t>(k)), bullet.halfWidth, rect))
        {
            return true;
        }
    }
    return false;
}

// Laser Storm streaks pile onto anything big that absorbs them, so a whole fan landing on a boss,
// tentacle or hazard deals one Nerve burst, not one per streak.
auto bulletDamageVsLarge(const Bullet& bullet) -> int32_t
{
    return bullet.source == DamageSource::Nerve ? nerveBurstDamage / nerveStormStreaks
                                                : bullet.damage;
}

void noteHit(Bullet& bullet, uint32_t enemyId)
{
    bullet.phasedThrough.at(bullet.phasedCount % bullet.phasedThrough.size()) = enemyId;
    bullet.phasedCount++;
}

auto alreadyHit(const Bullet& bullet, uint32_t enemyId) -> bool
{
    return std::ranges::find(bullet.phasedThrough, enemyId) != bullet.phasedThrough.end();
}

// Sends the shot to the nearest enemy in reach, one it hasn't hit yet if there is any; with no enemy
// left, to a boss it hasn't hit. False: nowhere to bounce, the shot is unchanged.
auto bounceBullet(const GameplayState& run, Bullet& bullet) -> bool
{
    if (bullet.ricochetRemaining <= 0)
    {
        return false;
    }
    const Enemy* best = nullptr;
    float bestDist = 0;
    for (const Enemy& enemy : run.enemies)
    {
        if (!enemy.active || enemy.phased || enemy.id == bullet.ricochetLastHit)
        {
            continue;
        }
        const float gap = Vector2Distance(bullet.position, enemy.position);
        // An enemy hit before ranks behind every fresh one.
        const float dist = gap + (alreadyHit(bullet, enemy.id) ? ricochetRange : 0.0F);
        if (gap <= ricochetRange && (best == nullptr || dist < bestDist))
        {
            best = &enemy;
            bestDist = dist;
        }
    }

    std::optional<Vector2> to;
    if (best != nullptr)
    {
        to = best->position;
    }
    else if (!bullet.ricochetOffBoss)
    {
        bestDist = ricochetRange;
        for (const Boss& boss : run.bosses)
        {
            const Vector2 center = Vector2Add(boss.position, Vector2Scale(boss.size, 0.5F));
            const float dist = Vector2Distance(bullet.position, center);
            // The Kraken and the Banished take no hits on the body most of the time (the chase aside).
            if (boss.health > 0 && !boss.isKraken && (!boss.isBanished || chaseRunning(run)) && dist <= bestDist)
            {
                to = center;
                bestDist = dist;
            }
        }
    }
    if (!to.has_value())
    {
        return false;
    }
    bullet.velocity = Vector2Scale(Vector2Normalize(Vector2Subtract(*to, bullet.position)),
                                   Vector2Length(bullet.velocity));
    bullet.ricochetTarget = best != nullptr ? best->id : 0;
    bullet.ricochetRemaining--;
    bullet.bouncePop = ricochetPopTime;
    return true;
}

// A bounced shot follows its target, so a moving enemy can't slip out from under the bounce.
void steerBounce(const GameplayState& run, Bullet& bullet)
{
    if (bullet.ricochetTarget == 0)
    {
        return;
    }
    const auto target = std::ranges::find(run.enemies, bullet.ricochetTarget, &Enemy::id);
    if (target == run.enemies.end() || !target->active || target->phased)
    {
        bullet.ricochetTarget = 0; // gone: fly straight on
        return;
    }
    bullet.velocity = Vector2Scale(Vector2Normalize(Vector2Subtract(target->position, bullet.position)),
                                   Vector2Length(bullet.velocity));
}
} // namespace

void updateBullets(Game& game, float deltaTime)
{
    for (auto& bullet : game.run.bullets)
    {
        if (!bullet.active)
        {
            continue;
        }

        bullet.bouncePop = std::max(0.0F, bullet.bouncePop - deltaTime);
        // A phasing shot hits on a fixed clock, not once a frame, so its damage is the same at any FPS.
        int32_t phaseHits = 1;
        if (bullet.phasing)
        {
            bullet.phaseClock += deltaTime;
            // The nudge keeps a steady 60 or 120 FPS from slipping a hit to rounding.
            phaseHits = static_cast<int32_t>(bullet.phaseClock / phasingHitInterval + 0.01F);
            bullet.phaseClock -= static_cast<float>(phaseHits) * phasingHitInterval;
        }
        steerBounce(game.run, bullet);
        bullet.position =
            Vector2Add(bullet.position, Vector2Scale(bullet.velocity, deltaTime * frameScale));
        bullet.traveled += Vector2Length(bullet.velocity) * deltaTime * frameScale;
        applyWormholeTransit(game.run, bullet.position, bullet.velocity, bullet.radius);

        for (auto& boss : game.run.bosses)
        {
            if (!bullet.active || boss.health <= 0 || bullet.ricochetOffBoss)
            {
                continue;
            }

            if (boss.isKraken)
            {
                for (int32_t slot = 0; slot < Boss::krakenLimbSlots; slot++)
                {
                    if (bullet.active && boss.tentacleStaggered.at(static_cast<size_t>(slot)) &&
                        bulletTouchesCircle(bullet,
                                            boss.tentacleStaggerPos.at(static_cast<size_t>(slot)),
                                            krakenTentacleHitRadius))
                    {
                        bullet.active = false;
                        const int32_t dmg = bulletDamageVsLarge(bullet);
                        damageBoss(game, boss, dmg, true, false, true);
                        recordDamage(game.run, bullet.source, dmg);
                    }
                }
                continue;
            }

            const Rectangle bossRect{.x = boss.position.x,
                                     .y = boss.position.y,
                                     .width = boss.size.x,
                                     .height = boss.size.y};
            if (bullet.active && (boss.isBanished ? banishedBodyTouches(boss, bullet.position, bullet.radius) : bulletTouchesRect(bullet, bossRect)))
            {
                bullet.active = false;
                if (bullet.source == DamageSource::Nerve && boss.isBanished &&
                    boss.banishedStage == 1 && !boss.banishedEyeChargeBurstUsed)
                {
                    // Laser Storm opens the Banished's eye, as the Nerve cone it replaced did.
                    damageBanishedEyeBurst(game, boss, banishedEyeBurstDamageDivisor);
                    continue;
                }
                const int32_t bossDamage = bulletDamageVsLarge(bullet);
                damageBoss(game, boss, bossDamage, true, bullet.source == DamageSource::Railgun);
                recordDamage(game.run, bullet.source, bossDamage);
                bullet.ricochetOffBoss = true;
                bullet.active = bounceBullet(game.run, bullet);
            }
        }

        for (auto& asteroid : game.run.asteroids)
        {
            if (bullet.active && asteroid.active &&
                bulletTouchesCircle(bullet, asteroid.position, asteroid.radius))
            {
                // Laser bolts shatter rocks and fly on, as they phase through enemies; a wide arc
                // would otherwise vanish whenever any part of an arm brushed a rock.
                bullet.active = bullet.streak > 0 || bounceBullet(game.run, bullet);
                asteroid.active = false;
                game.run.score += asteroidScore(asteroid.tier);
                breakAsteroid(game.run, asteroid);
            }
        }

        for (size_t j = 0; j < game.run.eliteHazards.size(); j++)
        {
            auto& hazard = game.run.eliteHazards.at(j);
            if (bullet.active && hazard.active &&
                bulletTouchesCircle(bullet, hazard.position, EliteHazardConstants::radius))
            {
                bullet.active = false;
                const int32_t dmg = bulletDamageVsLarge(bullet);
                damageEliteHazard(game, j, dmg);
                recordDamage(game.run, bullet.source, dmg);
            }
        }

        for (size_t j = 0; j < game.run.enemies.size(); j++)
        {
            auto& enemy = game.run.enemies.at(j);
            if (!bullet.active || !enemy.active || enemy.phased || phaseHits == 0 ||
                (bullet.ricochetLastHit != 0 && enemy.id == bullet.ricochetLastHit) ||
                (enemy.id != bullet.ricochetTarget && alreadyHit(bullet, enemy.id)))
            {
                continue;
            }
            if (bulletTouchesCircle(bullet, enemy.position, enemyCollisionRadius(enemy)))
            {
                const int32_t damage = bullet.damage * (bullet.phasing ? phaseHits : 1);
                damageEnemy(game, j, damage);
                recordDamage(game.run, bullet.source, damage);
                // damageEnemy can spawn enemies (Hive Node), invalidating `enemy`.
                const Enemy& hit = game.run.enemies.at(j);
                if (!hit.active)
                {
                    if (bullet.source == DamageSource::Forward)
                    {
                        recordWeaponKill(game, WeaponType::Forward);
                    }
                    else if (bullet.source == DamageSource::FlakCannon)
                    {
                        recordWeaponKill(game, WeaponType::FlakCannon);
                    }
                    else if (bullet.source == DamageSource::Railgun)
                    {
                        recordWeaponKill(game, WeaponType::Railgun);
                    }
                    else if (bullet.source == DamageSource::TurretDeploy)
                    {
                        recordWeaponKill(game, WeaponType::TurretDeploy);
                    }
                    else if (bullet.source == DamageSource::LaserShots)
                    {
                        recordWeaponKill(game, WeaponType::LaserShots);
                    }
                    else if (bullet.source == DamageSource::Ricochet)
                    {
                        recordWeaponKill(game, WeaponType::Ricochet);
                    }
                    else if (bullet.source == DamageSource::Nerve)
                    {
                        recordDashOrNerveKill(game);
                    }
                }

                if (bullet.splashRadius > 0)
                {
                    aoePulse(game, bullet.position, bullet.splashRadius, bullet.damage / 2,
                             bullet.source);
                }

                if (bullet.streak > 0)
                {
                    // Laser bolt: phases on through, never hitting this enemy again.
                    noteHit(bullet, hit.id);
                }
                else if (bullet.pierceRemaining > 0)
                {

                    bullet.pierceRemaining--;
                }
                else if (bullet.ricochetRemaining > 0)
                {
                    // No bounce target: keep flying straight, past the enemy just hit.
                    bullet.ricochetLastHit = hit.id;
                    bullet.ricochetTarget = 0;
                    noteHit(bullet, hit.id);
                    bounceBullet(game.run, bullet);
                    break;
                }
                else if (bullet.phasing)
                {
                    // already phasing: keeps flying and keeps damaging everything it touches
                }
                else if (bullet.ricochetThenPhase)
                {
                    bullet.phasing = true;
                    bullet.ricochetTarget = 0;
                }
                else if (bullet.ricochetLastHit != 0)
                {
                    // Bounces spent: the shot goes on through, hitting each enemy it passes once.
                    bullet.ricochetLastHit = hit.id;
                    bullet.ricochetTarget = 0;
                    noteHit(bullet, hit.id);
                }
                else
                {
                    bullet.active = false;
                }
            }
        }

        for (auto& projectile : game.run.bossProjectiles)
        {
            if (bullet.active && projectile.active && !projectile.fromPlayer &&
                CheckCollisionCircles(bullet.position, bullet.radius, projectile.position,
                                      projectile.radius))
            {
                bullet.active = false;
                projectile.health -= 1;
                if (projectile.health <= 0)
                {
                    projectile.active = false;
                    game.run.score += 5;
                }
            }
        }

        if (Vector2Distance(bullet.position, game.run.player.position) > entityDespawnRadius)
        {
            bullet.active = false;
        }
    }
}

void fireChainLightning(Game& game, const Weapon& weapon)
{
    const auto dmg = static_cast<int32_t>(static_cast<float>(weaponDamage(game, weapon.level)) *
                                          chainLightningDamageMult);
    // Jumps 2 + level times, never back to an enemy it already struck.
    std::vector<size_t> struck;
    Vector2 from = game.run.player.position;
    float reach = chainLightningRange;
    for (int32_t hit = 0; hit < 2 + weapon.level; hit++)
    {
        std::optional<size_t> best;
        float bestDist = reach;
        for (size_t j = 0; j < game.run.enemies.size(); j++)
        {
            const auto& enemy = game.run.enemies.at(j);
            const float dist = Vector2Distance(from, enemy.position);
            if (enemy.active && !enemy.phased && dist <= bestDist && std::ranges::find(struck, j) == struck.end())
            {
                best = j;
                bestDist = dist;
            }
        }
        if (!best.has_value())
        {
            break;
        }
        struck.push_back(*best);
        const Vector2 to = game.run.enemies.at(*best).position;
        damageEnemy(game, *best, dmg);
        recordDamage(game.run, DamageSource::ChainLightning, dmg);
        if (!game.run.enemies.at(*best).active)
        {
            recordWeaponKill(game, WeaponType::ChainLightning);
        }
        game.run.chainLightningBolts.push_back(ChainLightningBolt{.from = from, .to = to, .timer = chainLightningBoltLife});
        from = to;
        reach = chainLightningJumpRange;
    }

    // The chain ends in the nearest boss within reach (the first strike, when no enemy is near).
    for (auto& boss : game.run.bosses)
    {
        const Vector2 center{.x = boss.position.x + boss.size.x / 2, .y = boss.position.y + boss.size.y / 2};
        if (boss.health > 0 && Vector2Distance(from, center) <= reach + boss.size.x / 2)
        {
            damageBoss(game, boss, dmg);
            recordDamage(game.run, DamageSource::ChainLightning, dmg);
            game.run.chainLightningBolts.push_back(
                ChainLightningBolt{.from = from, .to = center, .timer = chainLightningBoltLife});
            break;
        }
    }
    if (!game.run.chainLightningBolts.empty())
    {
        playSFX(game, game.resources.sounds.shoot);
    }
}

void updateChainLightningBolts(GameplayState& run, float deltaTime)
{
    for (auto& bolt : run.chainLightningBolts)
    {
        bolt.timer -= deltaTime;
    }
    std::erase_if(run.chainLightningBolts,
                  [](const ChainLightningBolt& bolt) { return bolt.timer <= 0; });
}
