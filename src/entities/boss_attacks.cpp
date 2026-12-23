#include "boss_internal.hpp"

#include <numbers>

auto isGenericMovesetAttack(BossAttack attack) -> bool
{
    switch (attack)
    {
    case BossAttack::ShockwaveStomp:
    case BossAttack::PlateHurl:
    case BossAttack::BurrowCharge:
    case BossAttack::CoilClamp:
    case BossAttack::MeteorHell:
    case BossAttack::MeteorSwarm:
    case BossAttack::DashRush:
    case BossAttack::CloudBreath:
    case BossAttack::TailWrap:
    case BossAttack::Devour:
        return false;
    default:
        return true;
    }
}

auto sampleBossMoveset(int count) -> std::vector<BossAttack>
{
    std::vector<BossAttack> pool;
    pool.reserve(bossAttackCount);
    for (int i = 0; i < bossAttackCount; i++)
    {
        if (const auto attack = static_cast<BossAttack>(i);
            isGenericMovesetAttack(attack) && DemoConfig::isBossAttackAllowed(attack))
        {
            pool.push_back(attack);
        }
    }

    count = std::min(count, static_cast<int>(pool.size()));
    for (int i = 0; i < count; i++)
    {
        const int32_t j = i + GetRandomValue(0, static_cast<int32_t>(pool.size()) - i - 1);
        std::swap(pool.at(static_cast<size_t>(i)), pool.at(static_cast<size_t>(j)));
    }
    pool.resize(static_cast<size_t>(count));
    return pool;
}

// Boss state WINDING_UP: one step.
void updateBossWindup(Game& game, float deltaTime, Boss& boss, Vector2 bossCenter)
{
    if (boss.windupTotal <= 0)
    {
        beginWindup(game.run, boss);
    }
    boss.stateTimer -= deltaTime;
    if (!isAimLockedAttack(boss.attack) || boss.stateTimer > aimLockTime)
    {
        boss.targetPosition = bossAimPoint(game.run, boss); // frozen for the last aimLockTime
    }
    if (boss.isSlagmaw && boss.attack == BossAttack::Devour)
    {
        if (boss.stateTimer > eruptLockTime)
        {
            boss.eruptAt = game.run.player.position;
        }
        if (boss.moleUnder > 0.9F) // the swell runs under toward the ring
        {
            const Vector2 to = Vector2Subtract(boss.eruptAt, bossCenter);
            const float len = Vector2Length(to);
            if (len > 1.0F)
            {
                boss.position = Vector2Add(boss.position,
                                           Vector2Scale(to, std::min(len, moleTunnelSpeed * deltaTime) / len));
            }
        }
    }

    if (boss.stateTimer <= 0)
    {
        startBossAttack(game, boss, bossCenter);
    }
}

// Slam: the firing phase, one step.
static void bossShootSlam(Game& game, float /*deltaTime*/, Boss& boss, Vector2 bossCenter)
{
    const float progress =
        std::clamp(1 - boss.stateTimer / UpdateConstants::slamDuration, 0.0F, 1.0F);
    const float radius = bossConstants::maxSlamRadius * progress;

    for (auto& asteroid : game.run.asteroids)
    {
        if (asteroid.active &&
            Vector2Distance(bossCenter, asteroid.position) <= radius + asteroid.radius)
        {
            asteroid.active = false;
            breakAsteroid(game.run, asteroid);
        }
    }

    for (size_t i = 0; i < game.run.enemies.size(); i++)
    {
        const auto& e = game.run.enemies.at(i);
        if (e.active && !e.phased &&
            Vector2Distance(bossCenter, e.position) <=
                radius + enemyCollisionRadius(e))
        {
            killEnemyForBossAttack(game, i, false);
        }
    }

    if (!boss.slamHit)
    {
        if (const auto result = resolveExpandingWaveHit(game.run, bossCenter, radius, true);
            result.resolved)
        {
            boss.slamHit = true;
            if (result.hit)
            {
                damagePlayer(game, enemyDamage(game.run, 1));
            }
        }
    }
}

// Spread: the firing phase, one step.
static void bossShootSpread(Game& game, float deltaTime, Boss& boss, Vector2 bossCenter)
{
    boss.barrageTimer -= deltaTime;
    if (boss.barrageTimer <= 0 && boss.spreadWindupShots < spreadRounds)
    {
        boss.barrageTimer = spreadRoundInterval;
        boss.spreadWindupShots++;
        playSFX(game, game.resources.sounds.spreadBurst);
        triggerShake(game, 5, 0.2F);

        const Vector2 aimDir =
            Vector2Normalize(Vector2Subtract(game.run.player.position, bossCenter));
        const float baseAngle = std::atan2(aimDir.y, aimDir.x);
        const auto roundProjectileHealth = static_cast<int32_t>(
            std::max(1.0F, static_cast<float>(baseProjectileHealth) * enemyHealthMult *
                               enemyHealthScale(game)));
        constexpr int32_t half = spreadBulletsPerRound / 2;
        for (int32_t i = -half; i < spreadBulletsPerRound - half; i++)
        {
            const float angle = baseAngle + static_cast<float>(i) * 15 * DEG2RAD;
            const Vector2 vel{.x = std::cos(angle) * spreadProjSpeed,
                              .y = std::sin(angle) * spreadProjSpeed};

            game.run.bossProjectiles.push_back(
                BossProjectile{.position = bossCenter,
                               .velocity = vel,
                               .radius = 7,
                               .homing = false,
                               .active = true,
                               .fromPlayer = false,
                               .damage = enemyDamage(game.run, crossfireProjectileDamage),
                               .health = roundProjectileHealth});
        }
    }
}

// MeteorHell: the firing phase, one step.
static void bossShootMeteorHell(Game& game, float deltaTime, Boss& boss, Vector2 /*bossCenter*/)
{
    boss.barrageTimer -= deltaTime;
    if (boss.barrageTimer <= 0)
    {
        boss.barrageTimer = meteorHellSpawnInterval;
        playSFX(game, game.resources.sounds.spreadBurst);
        triggerShake(game, 5, 0.2F);

        const auto roundProjectileHealth = static_cast<int32_t>(
            std::max(1.0F, static_cast<float>(baseProjectileHealth) * meteorHellHealthMult *
                               enemyHealthMult * enemyHealthScale(game)));
        const auto spawnCount =
            static_cast<int32_t>(static_cast<float>(GetRandomValue(meteorHellSpawnPerBatchMin,
                                                                   meteorHellSpawnPerBatchMax)) *
                                 (boss.isSlagmaw ? slagmawSwarmMult : 1.0F));
        for (int32_t i = 0; i < spawnCount; i++)
        {

            const float angle = static_cast<float>(GetRandomValue(0, 359)) * DEG2RAD;
            const auto dist = static_cast<float>(
                GetRandomValue(static_cast<int32_t>(meteorHellSpawnDistMin),
                               static_cast<int32_t>(meteorHellSpawnDistMax)));
            const Vector2 spawnPos = Vector2Add(
                game.run.player.position,
                Vector2{.x = std::cos(angle) * dist, .y = std::sin(angle) * dist});
            const Vector2 vel = Vector2Scale(
                Vector2Normalize(Vector2Subtract(game.run.player.position, spawnPos)),
                meteorHellProjSpeed * (boss.isSlagmaw ? slagmawShotSpeedMult : 1.0F));

            game.run.bossProjectiles.push_back(
                BossProjectile{.position = spawnPos,
                               .velocity = vel,
                               .radius = 10,
                               .homing = false,
                               .active = true,
                               .fromPlayer = false,
                               .damage = enemyDamage(game.run, crossfireProjectileDamage),
                               .health = roundProjectileHealth,
                               .isMeteor = true});
        }
    }
}

// ChargeDash: the firing phase, one step.
static void bossShootChargeDash(Game& game, float deltaTime, Boss& boss, Vector2 bossCenter)
{
    // The charge bends toward the player while they are still ahead of it.
    const Vector2 toPlayer = Vector2Subtract(game.run.player.position, bossCenter);
    if (!boss.isBeltbreakerPlate && !boss.isSlagmaw && Vector2DotProduct(toPlayer, boss.chargeVelocity) > 0)
    {
        const float speed = Vector2Length(boss.chargeVelocity);
        boss.chargeVelocity = Vector2Scale(
            steerHeading(boss.chargeVelocity, toPlayer, bossChargeCurveRate * deltaTime), speed);
    }
    const Vector2 step = Vector2Scale(boss.chargeVelocity,
                                      deltaTime * (boss.shockwaveSlowTimer > 0 ? boss.shockwaveSlowMult : 1.0F));
    boss.position = Vector2Add(boss.position, step);
    tryBeginRushQte(game, boss, bossCenter);
}

// DashRush: the firing phase, one step.
static void bossShootDashRush(Game& game, float deltaTime, Boss& boss, Vector2 bossCenter)
{
    boss.barrageTimer -= deltaTime;
    if (boss.slamHit)
    {
        tryBeginRushQte(game, boss, bossCenter);
        boss.position =
            Vector2Add(boss.position, Vector2Scale(boss.chargeVelocity,
                                    deltaTime * (boss.shockwaveSlowTimer > 0 ? boss.shockwaveSlowMult : 1.0F)));
        if (boss.barrageTimer <= 0)
        {
            boss.slamHit = false;
            boss.chargeVelocity = Vector2{};
            boss.barrageTimer = wreckwormDashRushGapDuration;
        }
    }
    else if (boss.wreckwormRepositioning)
    {
        boss.position =
            Vector2Add(boss.position, Vector2Scale(boss.chargeVelocity,
                                    deltaTime * (boss.shockwaveSlowTimer > 0 ? boss.shockwaveSlowMult : 1.0F)));
        if (boss.barrageTimer <= 0)
        {
            boss.wreckwormRepositioning = false;
            const Vector2 launchCenter{.x = boss.position.x + boss.size.x / 2,
                                       .y = boss.position.y + boss.size.y / 2};
            const Vector2 aimDir = Vector2Normalize(
                Vector2Subtract(game.run.player.position, launchCenter));
            boss.chargeVelocity =
                Vector2Scale(aimDir, chargeDashSpeed * wreckwormDashSpeedMult);
            boss.slamHit = true;
            boss.spreadWindupShots++;
            boss.barrageTimer = wreckwormDashRushTravelDuration(game, boss.segmentCount);
            playSFX(game, game.resources.sounds.bossWindUp);
            triggerShake(game, 6, 0.2F);
        }
    }
    else if (boss.barrageTimer <= 0 &&
             boss.spreadWindupShots < wreckwormDashRushCount(game.run.waveNumber))
    {
        const float offDist = wreckwormDashRushOffDist(game);
        const float targetAngle = static_cast<float>(GetRandomValue(0, 359)) * DEG2RAD;
        boss.targetPosition = Vector2Add(
            game.run.player.position,
            Vector2{.x = std::cos(targetAngle) * offDist,
                    .y = std::sin(targetAngle) * offDist});

        const Vector2 headCenter{.x = boss.position.x + boss.size.x / 2,
                                 .y = boss.position.y + boss.size.y / 2};
        const Vector2 toTarget = Vector2Subtract(boss.targetPosition, headCenter);
        const float travelDist = Vector2Length(toTarget);
        boss.chargeVelocity = travelDist > 0
                                  ? Vector2Scale(toTarget, wreckwormDashRepositionSpeed / travelDist)
                                  : Vector2{};
        boss.barrageTimer = travelDist / wreckwormDashRepositionSpeed;
        boss.wreckwormRepositioning = true;
    }
}

// Barrage: the firing phase, one step.
static void bossShootBarrage(Game& game, float deltaTime, Boss& boss, Vector2 bossCenter)
{
    boss.barrageTimer -= deltaTime;
    if (boss.barrageTimer <= 0)
    {

        const float attackScale =
            boss.isBeltbreakerPlate ? beltbreakerPlateAttackScale : 1.0F;
        boss.barrageTimer = barrageFireInterval / attackScale / (boss.isSlagmaw ? slagmawSwarmMult : 1.0F);
        // Generic bosses: a turning spiral or gapped rings instead of the aimed stream.
        const bool generic = (!boss.isBeltbreaker && !boss.isBeltbreakerPlate && !boss.isWreckwormHead &&
                              !boss.isWreckwormSegment && !boss.isSlagmaw) ||
                             boss.isBeltbreaker; // a Beltbreaker's pattern is 0 unless shard nova
        if (generic && boss.barragePattern != 0)
        {
            constexpr float tau = 2.0F * std::numbers::pi_v<float>;
            const int32_t damage = enemyDamage(game.run, crossfireProjectileDamage);
            const auto shoot = [&](float angle)
            {
                const Vector2 dir{.x = std::cos(angle), .y = std::sin(angle)};
                game.run.bossProjectiles.push_back(BossProjectile{
                    .position = Vector2Add(bossCenter, Vector2Scale(dir, boss.size.x * 0.4F)),
                    .velocity = Vector2Scale(dir, barrageProjSpeed * 0.6F),
                    .radius = 6,
                    .homing = false,
                    .active = true,
                    .fromPlayer = false,
                    .damage = damage,
                    .health = 1,
                    .isShard = boss.isBeltbreaker});
            };
            if (boss.barragePattern == 1)
            {
                boss.barrageAngle += barrageSpiralStepDeg * DEG2RAD;
                for (int32_t arm = 0; arm < barrageSpiralArms; arm++)
                {
                    shoot(boss.barrageAngle + static_cast<float>(arm) * tau / barrageSpiralArms);
                }
            }
            else
            {
                spawnBlastRing(game.run, bossCenter, boss.size.x * 0.4F + 140.0F);
                boss.barrageTimer *= barrageRingIntervalMult;
                boss.barrageAngle += 23.0F * DEG2RAD;
                for (int32_t shot = barrageRingGap; shot < barrageRingCount; shot++)
                {
                    shoot(boss.barrageAngle + static_cast<float>(shot) * tau / barrageRingCount);
                }
            }
            playSFX(game, game.resources.sounds.spreadBurst);
        }
        else
        {
        const Vector2 direction =
            Vector2Normalize(Vector2Subtract(game.run.player.position, bossCenter));

        const bool isSporeSpit = boss.isWreckwormHead && !boss.krakenSnakeVariant;
        const bool isWreckworm =
            !isSporeSpit && (boss.isWreckwormHead || boss.isWreckwormSegment);
        constexpr std::array<Color, 3> fluidColors{Palette::RustbloomAccent, Palette::Charge,
                                                    Palette::Accent};
        // Spores leave the slime head's mouth, which turns to face the player; Slag
        // Spray sprays from Slagmaw's maw in a loose fan.
        const Vector2 muzzle = [&]() -> Vector2
        {
            if (isSporeSpit) { return Vector2Add(bossCenter, Vector2Scale(direction, boss.size.x * 0.3F)); }
            if (boss.isSlagmaw) { return slagmawMawCenter(boss); }
            return bossCenter;
        }();
        const Vector2 shotDir =
            boss.isSlagmaw
                ? Vector2Rotate(direction, static_cast<float>(GetRandomValue(-100, 100)) / 100.0F *
                                               slagSpraySpreadDeg * DEG2RAD)
                : direction;
        game.run.bossProjectiles.push_back(BossProjectile{
            .position = muzzle,
            .velocity = Vector2Scale(shotDir, barrageProjSpeed * attackScale *
                                             [&]() -> float
                                             {
                                                 if (boss.isSlagmaw) { return slagmawShotSpeedMult; }
                                                 if (isSporeSpit) { return wreckwormShotSpeedMult; }
                                                 return 1.0F;
                                             }()),
            .radius = 6,
            .homing = false,
            .active = true,
            .fromPlayer = false,
            .damage = std::max(
                1, static_cast<int32_t>(
                       static_cast<float>(enemyDamage(game.run, crossfireProjectileDamage)) *
                       attackScale)),
            .health = 1,
            .isMeteor = boss.isSlagmaw,
            .isShard = boss.isBeltbreaker,
            .isSpore = isSporeSpit,
            .isFluid = isWreckworm,
            .fluidColor = fluidColors.at(static_cast<size_t>(GetRandomValue(0, 2)))});
        playSFX(game, game.resources.sounds.spreadBurst);
        }
    }
}

// HomingBarrage: the firing phase, one step.
static void bossShootHomingBarrage(Game& game, float deltaTime, Boss& boss, Vector2 bossCenter)
{
    boss.barrageTimer -= deltaTime;
    if (boss.barrageTimer <= 0)
    {
        boss.barrageTimer = homingBarrageFireInterval / (boss.isSlagmaw ? slagmawSwarmMult : 1.0F);
        const Vector2 direction =
            Vector2Normalize(Vector2Subtract(game.run.player.position, bossCenter));
        game.run.bossProjectiles.push_back(
            BossProjectile{.position = bossCenter,
                           .velocity = Vector2Scale(direction, homingProjSpeed * (boss.isSlagmaw ? slagmawShotSpeedMult : 1.0F)),
                           .radius = 6,
                           .homing = true,
                           .active = true,
                           .fromPlayer = false,
                           .damage = enemyDamage(game.run, crossfireProjectileDamage),
                           .health = 1});
        game.run.bossProjectiles.back().isEmber = boss.isSlagmaw;
        playSFX(game, game.resources.sounds.spreadBurst);
    }
}

// PlateHurl: the firing phase, one step.
static void bossShootPlateHurl(GameplayState& run, float /*deltaTime*/, Boss& boss, Vector2 /*bossCenter*/)
{

    for (auto& plate : run.bosses)
    {
        if (!plate.isBeltbreakerPlate || plate.plateOwnerId != boss.instanceId ||
            !plate.plateAttached || plate.health < plate.maxHealth)
        {
            continue;
        }
        const Vector2 plateCenter{.x = plate.position.x + plate.size.x / 2,
                                  .y = plate.position.y + plate.size.y / 2};
        const Vector2 dir =
            Vector2Normalize(Vector2Subtract(run.player.position, plateCenter));
        sendPlateOnExcursion(plate, beltbreakerPlateHurlDuration);
        plate.state = BossState::SHOOTING;
        plate.attack = BossAttack::ChargeDash;
        plate.stateTimer = chargeDashDuration;
        plate.chargeVelocity =
            Vector2Scale(dir, chargeDashSpeed * beltbreakerPlateAttackScale);
        plate.dashHitPlayer = false;
    }
}

// CoilClamp: the firing phase, one step.
static void bossShootCoilClamp(Game& game, float /*deltaTime*/, Boss& boss, Vector2 bossCenter)
{
    const float elapsed = wreckwormCoilClampTotalDuration - boss.stateTimer;
    const float holdElapsed = std::clamp(elapsed - wreckwormCoilClampAssembleDuration, 0.0F,
                                         wreckwormCoilClampDuration);
    const float progress = holdElapsed / wreckwormCoilClampDuration;
    const float radius =
        wreckwormCoilClampStartRadius +
        (wreckwormCoilClampEndRadius - wreckwormCoilClampStartRadius) * progress;
    const float releaseStart = wreckwormCoilClampAssembleDuration + wreckwormCoilClampDuration;

    // Closing on a player who did not slip out through the gap starts Constrict.
    if (!boss.krakenSnakeVariant && elapsed >= wreckwormCoilClampAssembleDuration &&
        elapsed < releaseStart && bossQteCanStart(game.run, QteKind::Constrict))
    {
        const Vector2 fromCenter = Vector2Subtract(game.run.player.position, boss.targetPosition);
        const float dist = Vector2Length(fromCenter);
        const float playerDeg = std::atan2(fromCenter.y, fromCenter.x) * RAD2DEG;
        // Dead centre there is no side to slip out of.
        const bool inGap = dist > wreckwormCoilClampEndRadius / 2.0F &&
                           std::abs(std::remainder(playerDeg - boss.coilClampGapDeg, 360.0F)) <
                               wreckwormCoilClampGapDeg / 2.0F;
        if (dist <= radius && radius - dist <= UpdateConstants::wreckwormConstrictCatchBand &&
            !inGap)
        {
            beginWreckwormConstrict(game, boss);
        }
    }

    for (int32_t i = 0; i < boss.segmentCount; i++)
    {
        Boss* seg = findWreckwormSegment(game.run, boss.instanceId, i);
        if (seg == nullptr)
        {
            continue;
        }

        const int32_t group = i * 3 / boss.segmentCount;
        const float assembleTime =
            static_cast<float>(group) * (wreckwormCoilClampAssembleDuration / 3.0F);
        const float releaseTime = releaseStart + static_cast<float>(group) *
                                                      (wreckwormCoilClampReleaseDuration / 3.0F);
        const bool shouldBeAssembled = elapsed >= assembleTime && elapsed < releaseTime;

        if (shouldBeAssembled != seg->wreckwormDetached)
        {
            seg->hitFlashTimer = UpdateConstants::hitFlashDuration;
            seg->wreckwormDetached = shouldBeAssembled;
        }

        if (shouldBeAssembled)
        {
            const float deg = wreckwormCoilSegmentDeg(boss, i);
            float reach = radius;
            if (i == boss.constrictLungeSegment)
            {
                // Constrict strike: rear out, then lunge onto the player at the timeout.
                const float frac = boss.constrictLungeFrac;
                const float rear = radius + UpdateConstants::wreckwormConstrictLungeRear;
                reach = frac < UpdateConstants::wreckwormConstrictLungeRearFrac
                            ? Lerp(radius, rear, frac / UpdateConstants::wreckwormConstrictLungeRearFrac)
                            : Lerp(rear, 0.0F,
                                   (frac - UpdateConstants::wreckwormConstrictLungeRearFrac) /
                                       (1.0F - UpdateConstants::wreckwormConstrictLungeRearFrac));
            }
            const Vector2 ringCenter = Vector2Add(
                boss.targetPosition, Vector2{.x = std::cos(deg * DEG2RAD) * reach,
                                             .y = std::sin(deg * DEG2RAD) * reach});
            seg->position = Vector2Subtract(
                ringCenter, Vector2{.x = seg->size.x / 2, .y = seg->size.y / 2});
        }
        else
        {
            const Vector2 chainTarget = pointAlongWreckwormTrail(
                bossCenter, boss.wreckwormTrail,
                static_cast<float>(seg->segmentIndex + 1) * wreckwormSegmentSpacing);
            seg->position = Vector2Subtract(
                chainTarget, Vector2{.x = seg->size.x / 2, .y = seg->size.y / 2});
        }
    }
}

// TailWrap: the firing phase, one step.
static void bossShootTailWrap(GameplayState& run, float deltaTime, Boss& boss, Vector2 bossCenter)
{
    const float elapsed = wreckwormTailWrapDuration - boss.stateTimer;
    const bool returningIn = boss.stateTimer < wreckwormTailWrapReleaseDuration;
    const bool wrapInPhase = !returningIn && elapsed < wreckwormTailWrapCoilInDuration;
    const bool chasePhase = !returningIn && !wrapInPhase;

    if (chasePhase)
    {
        const Vector2 toPlayer = Vector2Subtract(run.player.position, bossCenter);
        if (Vector2Length(toPlayer) > 1)
        {
            boss.position = Vector2Add(
                boss.position, Vector2Scale(Vector2Normalize(toPlayer),
                                            wreckwormTailWrapMoveSpeed * deltaTime));
        }
    }

    const float spinPhaseElapsed = std::max(0.0F, elapsed - wreckwormTailWrapCoilInDuration);
    const float spinAngle =
        std::fmod(spinPhaseElapsed * wreckwormTailWrapSpinSpeedDeg, 360.0F);

    int32_t aliveCount = 0;
    for (int32_t i = 0; i < boss.segmentCount; i++)
    {
        Boss* seg = findWreckwormSegment(run, boss.instanceId, i);
        if (seg == nullptr)
        {
            continue;
        }
        aliveCount++;

        if (returningIn)
        {
            const Vector2 chainTarget = pointAlongWreckwormTrail(
                bossCenter, boss.wreckwormTrail,
                static_cast<float>(seg->segmentIndex + 1) * wreckwormSegmentSpacing);
            moveWreckwormSegmentToward(*seg, chainTarget, wreckwormDetachSpeed, deltaTime);
        }
        else
        {
            seg->wreckwormDetached = true;

            const float targetDeg = std::fmod(
                spinAngle + static_cast<float>(i) * (360.0F / static_cast<float>(boss.segmentCount)),
                360.0F);
            float angleDiff = std::fmod(targetDeg - seg->plateAngleDeg, 360.0F);
            if (angleDiff < 0)
            {
                angleDiff += 360.0F;
            }
            const float step = std::min(angleDiff, wreckwormTailWrapCoilSpeedDeg * deltaTime);
            seg->plateAngleDeg = std::fmod(seg->plateAngleDeg + step, 360.0F);

            const Vector2 ringCenter = Vector2Add(
                bossCenter,
                Vector2{.x = std::cos(seg->plateAngleDeg * DEG2RAD) * wreckwormTailWrapRadius,
                       .y = std::sin(seg->plateAngleDeg * DEG2RAD) * wreckwormTailWrapRadius});
            seg->position = Vector2Subtract(
                ringCenter, Vector2{.x = seg->size.x / 2, .y = seg->size.y / 2});
        }
    }
    boss.plateCount = aliveCount;
}

// Boss state SHOOTING: one step.
void updateBossShooting(Game& game, float deltaTime, Boss& boss, Vector2 bossCenter, float rateMult)
{
    boss.stateTimer -= deltaTime;

    if (boss.attack == BossAttack::Slam)
    {
        bossShootSlam(game, deltaTime, boss, bossCenter);
    }

    if (boss.attack == BossAttack::Spread && !boss.isSlagmaw)
    {
        bossShootSpread(game, deltaTime, boss, bossCenter);
    }

    if (boss.attack == BossAttack::MeteorHell)
    {
        bossShootMeteorHell(game, deltaTime, boss, bossCenter);
    }

    if (boss.attack == BossAttack::Beam)
    {
        const Vector2 direction =
            Vector2Normalize(Vector2Subtract(boss.targetPosition, bossCenter));
        const Vector2 beamEnd = Vector2Add(bossCenter, Vector2Scale(direction, 2000));
        for (const auto& [segStart, segEnd] :
             wormholeBentBeamSegments(game.run, bossCenter, beamEnd))
        {
            processBeamAttack(game, boss, segStart, segEnd);
        }
    }

    if (boss.attack == BossAttack::WormholeBeam)
    {
        const Vector2 direction =
            Vector2Normalize(Vector2Subtract(boss.targetPosition, boss.wormholeBeamOrigin));
        const Vector2 beamEnd =
            Vector2Add(boss.wormholeBeamOrigin, Vector2Scale(direction, 2000));
        for (const auto& [segStart, segEnd] :
             wormholeBentBeamSegments(game.run, boss.wormholeBeamOrigin, beamEnd))
        {
            processBeamAttack(game, boss, segStart, segEnd);
        }
    }

    if (boss.attack == BossAttack::ChargeDash)
    {
        bossShootChargeDash(game, deltaTime, boss, bossCenter);
    }


    if (boss.attack == BossAttack::DashRush)
    {
        bossShootDashRush(game, deltaTime, boss, bossCenter);
    }

    if (boss.attack == BossAttack::Barrage)
    {
        bossShootBarrage(game, deltaTime, boss, bossCenter);
    }

    if (boss.attack == BossAttack::HomingBarrage)
    {
        bossShootHomingBarrage(game, deltaTime, boss, bossCenter);
    }

    if (boss.attack == BossAttack::GravityWell && !boss.isBeltbreaker)
    {
        const Vector2 toBoss = Vector2Subtract(bossCenter, game.run.player.position);
        if (Vector2Length(toBoss) > 0)
        {

            const Vector2 pull = Vector2Scale(Vector2Normalize(toBoss),
                                              game.run.player.speed * gravityWellPullFraction);
            game.run.player.position = Vector2Add(game.run.player.position,
                                                  Vector2Scale(pull, deltaTime * frameScale));
        }

    }

    if (boss.attack == BossAttack::PlateHurl)
    {
        bossShootPlateHurl(game.run, deltaTime, boss, bossCenter);
    }

    if (boss.attack == BossAttack::BurrowCharge)
    {
        const Vector2 step = Vector2Scale(boss.chargeVelocity,
                                          deltaTime * (boss.shockwaveSlowTimer > 0 ? boss.shockwaveSlowMult : 1.0F));
        boss.position = Vector2Add(boss.position, step);
        tryBeginRushQte(game, boss, bossCenter);
        dropMagmaTrail(game.run, boss, bossCenter, step); // Tunnel Run: the crust splits behind it
    }

    if (boss.attack == BossAttack::CoilClamp)
    {
        bossShootCoilClamp(game, deltaTime, boss, bossCenter);
    }

    if (boss.attack == BossAttack::TailWrap)
    {
        bossShootTailWrap(game.run, deltaTime, boss, bossCenter);
    }

    if (boss.stateTimer <= 0 && boss.isSlagmaw && boss.attack == BossAttack::BurrowCharge)
    {
        moleBreach(game, boss, bossCenter, tunnelBreachRadius);
    }
    if (boss.stateTimer <= 0 && boss.isBeltbreaker && boss.attack == BossAttack::ChargeDash &&
        boss.rampageDashesLeft > 0)
    {
        boss.rampageDashesLeft--; // rampage: straight into the next dash's tell
        boss.state = BossState::WINDING_UP;
        boss.stateTimer = beltbreakerRampageChainTell;
        return;
    }
    if (boss.stateTimer <= 0 && boss.isWreckwormHead && boss.attack == BossAttack::CloudBreath)
    {
        // The breath hangs in the air while the Wreckworm readies its rush.
        boss.attack = BossAttack::DashRush;
        boss.state = BossState::WINDING_UP;
        boss.stateTimer = bossWindupDuration(boss.attack) * rateMult;
        boss.windupTotal = 0;
        return;
    }
    if (boss.stateTimer <= 0)
    {
        if (boss.isWreckwormHead &&
            (boss.attack == BossAttack::CoilClamp || boss.attack == BossAttack::TailWrap))
        {
            for (auto& seg : game.run.bosses)
            {
                if (seg.isWreckwormSegment && seg.segmentOwnerId == boss.instanceId)
                {
                    seg.wreckwormDetached = false;
                }
            }
        }
        boss.state = BossState::IDLE;
        boss.attackTimer = static_cast<float>(GetRandomValue(15, 40)) / 10.0F * rateMult;
        boss.color = boss.baseColor;
        boss.recoveryTimer = bossRecoveryDuration;
        if (boss.isSlagmaw)
        {
            boss.moleHidden = true; // dives back into the magma and moves to another blob
            boss.moleHideTimer = moleHideTime;
            boss.moleRumble = 0;
        }
    }
}

auto isAimLockedAttack(BossAttack attack) -> bool
{
    return attack == BossAttack::Beam || attack == BossAttack::WormholeBeam || attack == BossAttack::ChargeDash ||
           attack == BossAttack::DashRush;
}

// First frame of a wind-up, whoever started it: stretch beam and dash tells to their minimum and
// place the wormhole portal now, so its tell line can show where the beam will come from.
void beginWindup(const GameplayState& run, Boss& boss)
{
    if (boss.attack == BossAttack::Beam || boss.attack == BossAttack::WormholeBeam)
    {
        boss.stateTimer = std::max(boss.stateTimer, minBeamTell);
    }
    else if (boss.attack == BossAttack::ChargeDash || boss.attack == BossAttack::DashRush)
    {
        boss.stateTimer = std::max(boss.stateTimer, minDashTell);
    }
    boss.windupTotal = std::max(boss.stateTimer, 0.01F);
    if (boss.attack == BossAttack::WormholeBeam)
    {
        const float flankAngle = static_cast<float>(GetRandomValue(0, 359)) * DEG2RAD;
        const auto flankDist =
            static_cast<float>(GetRandomValue(static_cast<int32_t>(wormholeBeamFlankMinDist),
                                              static_cast<int32_t>(wormholeBeamFlankMaxDist)));
        boss.wormholeBeamOrigin =
            Vector2Add(run.player.position, Vector2{.x = std::cos(flankAngle) * flankDist,
                                                         .y = std::sin(flankAngle) * flankDist});
    }
}

auto bossWindupDuration(BossAttack attack) -> float
{
    switch (attack)
    {
    case BossAttack::Slam:
        return 1.3F;
    case BossAttack::WormholeBeam:
        return 1.4F;
    case BossAttack::ChargeDash:
        return 1.2F;
    case BossAttack::MeteorHell:
        return 1.4F;
    case BossAttack::DashRush:
        return 1.6F;
    case BossAttack::TailWrap:
        return 1.3F;
    default:
        return 1.0F;
    }
}

void processBeamAttack(Game& game, Boss& boss, Vector2 beamStart, Vector2 beamEnd)
{
    for (auto& asteroid : game.run.asteroids)
    {
        if (asteroid.active &&
            CheckCollisionCircleLine(asteroid.position, asteroid.radius, beamStart, beamEnd))
        {
            asteroid.active = false;
            breakAsteroid(game.run, asteroid);
        }
    }

    for (size_t i = 0; i < game.run.enemies.size(); i++)
    {
        const auto& e = game.run.enemies.at(i);
        if (e.active && !e.phased &&
            CheckCollisionCircleLine(e.position, enemyCollisionRadius(e),
                                     beamStart, beamEnd))
        {
            killEnemyForBossAttack(game, i, false);
        }
    }

    if (game.run.player.health <= 0 || game.run.player.dashing)
    {
        return;
    }

    if (!CheckCollisionCircleLine(game.run.player.position, game.run.player.radius, beamStart,
                                  beamEnd))
    {
        return;
    }

    if (game.run.player.shieldActive)
    {
        boss.beamShieldLatched = true;
        if (boss.parryStunTimer <= 0)
        {
            boss.parryStunTimer = parryStunDuration;
            tryComboRefund(game.run);
        }
        return;
    }

    if (boss.beamShieldLatched)
    {
        boss.beamShieldLatched = false;
        damagePlayer(game, instakillDamage);
        return;
    }

    if (game.run.player.immunityTimer <= 0)
    {
        damagePlayer(game, enemyDamage(game.run, 1));
    }
}

void forceBossAttack(Game& game, Boss& boss, BossAttack attack)
{
    boss.attack = attack;
    boss.state = BossState::WINDING_UP;
    boss.stateTimer = bossWindupDuration(attack);
    boss.beamShieldLatched = false;

    switch (attack)
    {
    case BossAttack::Spread:
        boss.color = Palette::BossSpread;
        boss.spreadWindupShots = 0;
        break;
    case BossAttack::Slam:
        boss.color = Palette::Accent;
        break;
    case BossAttack::Beam:
        boss.color = Palette::BossBeam;
        break;
    case BossAttack::WormholeBeam:
        boss.color = Palette::Shield;
        break;
    case BossAttack::ChargeDash:
        boss.color = Palette::Crit;
        break;
    case BossAttack::SummonAdds:
        boss.color = Palette::Charge;
        break;
    case BossAttack::ShockwaveStomp:
        boss.color = Palette::Haze;
        break;
    case BossAttack::Barrage:
        // Director bosses and forced attacks come through here: pick the pattern too.
        boss.barragePattern = GetRandomValue(0, 2);
        boss.barrageAngle = std::atan2(game.run.player.position.y - (boss.position.y + boss.size.y / 2),
                                       game.run.player.position.x - (boss.position.x + boss.size.x / 2));
        boss.color = boss.isBeltbreaker ? Palette::ShatteredBeltAccent : Palette::BossSpread;
        break;
    case BossAttack::GravityWell:
        boss.color = boss.isBeltbreaker ? Palette::ShatteredBeltAccent : Palette::StructMid;
        break;
    case BossAttack::HomingBarrage:
        boss.color = Palette::BossHoming;
        break;
    case BossAttack::PlateHurl:
        boss.color = Palette::Shield;
        break;
    case BossAttack::BurrowCharge:
        boss.color = Palette::RustbloomHaze;
        break;
    case BossAttack::CoilClamp:
        boss.color = Palette::RustbloomAccent;
        break;
    case BossAttack::MeteorHell:
    case BossAttack::MeteorSwarm:
        boss.color = Palette::SolarForgeAccent;
        break;
    case BossAttack::DashRush:
    case BossAttack::TailWrap:
        boss.color = Palette::Crit;
        break;
    case BossAttack::CloudBreath:
        boss.color = Palette::RustbloomAccent;
        break;
    case BossAttack::Devour:
        boss.color = Palette::Charge;
        break;
    case BossAttack::Count:
        break;
    }

    playSFX(game, game.resources.sounds.bossWindUp);
}

// Point s along the rectangle of half extents hx, hy round `view`: top edge left to right, then down,
// bottom edge right to left, then up.
static auto breathWallPoint(Vector2 view, float hx, float hy, float s) -> Vector2
{
    const float w = 2 * hx;
    const float h = 2 * hy;
    if (s < w)
    {
        return Vector2{.x = view.x - hx + s, .y = view.y - hy};
    }
    s -= w;
    if (s < h)
    {
        return Vector2{.x = view.x + hx, .y = view.y - hy + s};
    }
    s -= h;
    if (s < w)
    {
        return Vector2{.x = view.x + hx - s, .y = view.y + hy};
    }
    s -= w;
    return Vector2{.x = view.x - hx, .y = view.y + hy - s};
}

void startBossAttack(Game& game, Boss& boss, Vector2 bossCenter)
{
    const Vector2 direction = Vector2Subtract(boss.targetPosition, bossCenter);
    const Vector2 aimDirection = Vector2Normalize(direction);

    boss.state = BossState::SHOOTING;

    switch (boss.attack)
    {
    case BossAttack::Beam:
        boss.stateTimer = beamAttackDuration;
        playSFX(game, game.resources.sounds.beamFire);
        triggerShake(game, 5, 0.2F);
        break;
    case BossAttack::Spread:
    {
        if (boss.isSlagmaw)
        {
            shedPetals(game, boss, bossCenter);
            boss.stateTimer = 0.5F;
            break;
        }
        boss.stateTimer = static_cast<float>(spreadRounds) * spreadRoundInterval + 0.2F;
        boss.barrageTimer = 0;
        boss.spreadWindupShots = 0;
        break;
    }
    case BossAttack::Slam:
        boss.stateTimer = UpdateConstants::slamDuration;
        boss.slamHit = false;
        playSFX(game, game.resources.sounds.slamBoom);
        duckBGM(game);
        triggerShake(game, 10, 0.4F);
        break;
    case BossAttack::WormholeBeam:
    {
        boss.stateTimer = wormholeBeamDuration;
        boss.beamShieldLatched = false; // the portal was placed when the wind-up began
        playSFX(game, game.resources.sounds.beamFire);
        triggerShake(game, 6, 0.25F);
        break;
    }
    case BossAttack::ChargeDash:
        if (boss.isSlagmaw)
        {
            // Pounce: launch through the ship into the first blob past it.
            const float toShip = Vector2Length(direction);
            float travel = toShip + 600.0F;
            for (int32_t di = 0; toShip + 150.0F + static_cast<float>(di) * 30.0F < toShip + 900.0F; di++)
            {
                const float d = toShip + 150.0F + static_cast<float>(di) * 30.0F;
                if (!isSolarForgeCaveOpen(Vector2Add(bossCenter, Vector2Scale(aimDirection, d))))
                {
                    travel = d;
                    break;
                }
            }
            boss.stateTimer = travel / pounceSpeed;
            boss.moleLeapTotal = boss.stateTimer;
            boss.moleLeapFrom = bossCenter;
            boss.chargeVelocity = Vector2Scale(aimDirection, pounceSpeed);
            boss.dashHitPlayer = false;
            boss.magmaTrailDist = 0;
            spawnBlastRing(game.run, bossCenter, boss.size.x * 0.5F + 60.0F);
            playSFX(game, game.resources.sounds.bossWindUp);
            triggerShake(game, 6, 0.2F);
            break;
        }
        boss.stateTimer = chargeDashDuration;
        boss.chargeVelocity = Vector2Scale(
            aimDirection,
            chargeDashSpeed * [&]() -> float
            {
                if (boss.isBeltbreakerPlate) { return beltbreakerPlateAttackScale; }
                if (boss.isSlagmaw) { return 1.6F; }
                return 1.0F;
            }());
        boss.dashHitPlayer = false;
        playSFX(game, game.resources.sounds.bossWindUp);
        triggerShake(game, 8, 0.3F);
        break;
    case BossAttack::SummonAdds:
    {
        boss.stateTimer = 0.6F;
        playSFX(game, game.resources.sounds.spreadBurst);
        for (int i = 0; i < summonAddsCount; i++)
        {
            spawnEnemy(game);
        }
        break;
    }
    case BossAttack::ShockwaveStomp:
        boss.stateTimer = UpdateConstants::shockwaveStompDuration;
        playSFX(game, game.resources.sounds.slamBoom);
        duckBGM(game);
        triggerShake(game, 10, 0.35F);
        for (auto& asteroid : game.run.asteroids)
        {
            if (asteroid.active && Vector2Distance(bossCenter, asteroid.position) <=
                                       UpdateConstants::shockwaveStompRadius + asteroid.radius)
            {
                asteroid.active = false;
                breakAsteroid(game.run, asteroid);
            }
        }
        for (size_t i = 0; i < game.run.enemies.size(); i++)
        {
            const auto& e = game.run.enemies.at(i);
            if (e.active && !e.phased &&
                Vector2Distance(bossCenter, e.position) <=
                    UpdateConstants::shockwaveStompRadius +
                        enemyCollisionRadius(e))
            {
                killEnemyForBossAttack(game, i, false);
            }
        }
        if (game.run.player.health > 0 && !game.run.player.shieldActive &&
            !game.run.player.dashing &&
            Vector2Distance(bossCenter, game.run.player.position) <=
                UpdateConstants::shockwaveStompRadius + game.run.player.radius)
        {
            damagePlayer(game, enemyDamage(game.run, 2));
        }
        break;
    case BossAttack::Barrage:
        boss.stateTimer = barrageDuration;
        boss.barrageTimer = 0;
        playSFX(game, game.resources.sounds.spreadBurst);
        break;
    case BossAttack::GravityWell:
        boss.stateTimer = boss.isBeltbreaker ? ringCrushDuration(boss) : gravityWellDuration;
        playSFX(game, game.resources.sounds.bossWindUp);
        break;
    case BossAttack::HomingBarrage:
        boss.stateTimer = barrageDuration;
        boss.barrageTimer = 0;
        playSFX(game, game.resources.sounds.homingLaunch);
        break;
    case BossAttack::PlateHurl:
        boss.stateTimer = beltbreakerPlateHurlDuration;
        playSFX(game, game.resources.sounds.bossWindUp);
        triggerShake(game, 6, 0.25F);
        break;
    case BossAttack::BurrowCharge:
        if (boss.isSlagmaw)
        {
            // Tunnel Run: race under the locked line to just past the player.
            const float travel = Vector2Length(direction) + tunnelOvershoot;
            boss.stateTimer = travel / moleTunnelSpeed;
            boss.chargeVelocity = Vector2Scale(aimDirection, moleTunnelSpeed);
            boss.magmaTrailDist = 0;
            playSFX(game, game.resources.sounds.rockBreak);
            break;
        }
        boss.stateTimer = wreckwormBurrowChargeDuration;
        boss.chargeVelocity = Vector2Scale(aimDirection, chargeDashSpeed * 1.6F); // Wreckworm: fast
        playSFX(game, game.resources.sounds.bossWindUp);
        triggerShake(game, 8, 0.3F);
        break;
    case BossAttack::CoilClamp:
    {
        boss.stateTimer = wreckwormCoilClampTotalDuration;
        boss.coilClampGapDeg = static_cast<float>(GetRandomValue(0, 359));
        for (int32_t i = 0; i < boss.segmentCount; i++)
        {
            Boss* seg = findWreckwormSegment(game.run, boss.instanceId, i);
            if (seg != nullptr)
            {
                seg->wreckwormDetached = false;
            }
        }
        playSFX(game, game.resources.sounds.bossWindUp);
        break;
    }
    case BossAttack::MeteorHell:
        boss.stateTimer = meteorHellDuration(game.run.waveNumber);
        boss.barrageTimer = 0;
        playSFX(game, game.resources.sounds.spreadBurst);
        triggerShake(game, 8, 0.3F);
        break;
    case BossAttack::MeteorSwarm:
        boss.stateTimer = 0.6F;
        playSFX(game, game.resources.sounds.spreadBurst);
        triggerShake(game, 6, 0.25F);
        for (int32_t i = 0; i < static_cast<int32_t>(static_cast<float>(meteorSwarmSpawnCount) * (boss.isSlagmaw ? slagmawSwarmMult : 1.0F)); i++)
        {
            Vector2 pos = spawnRingPosition(game.run);
            for (int32_t attempt = 0; attempt < 8 && !isSolarForgeCaveOpen(pos); attempt++)
            {
                pos = spawnRingPosition(game.run);
            }
            spawnEnemyAt(game, enemyKindMeteorChunk, pos);
        }
        break;
    case BossAttack::DashRush:
    {
        const int32_t dashCount = wreckwormDashRushCount(game.run.waveNumber);
        const float repositionEstimate =
            3.0F * wreckwormDashRushOffDist(game) / wreckwormDashRepositionSpeed;
        boss.stateTimer =
            static_cast<float>(dashCount) *
                (wreckwormDashRushTravelDuration(game, boss.segmentCount) + wreckwormDashRushGapDuration +
                 repositionEstimate) +
            0.5F;
        boss.spreadWindupShots = 0;
        boss.barrageTimer = 0;
        boss.slamHit = false;
        boss.wreckwormRepositioning = false;
        boss.chargeVelocity = Vector2{};
        break;
    }
    case BossAttack::CloudBreath:
    {
        boss.stateTimer = 1.0F;
        const Vector2 bossCenter{.x = boss.position.x + boss.size.x / 2,
                                 .y = boss.position.y + boss.size.y / 2};
        // Out of the mouth, and each puff eases out to its spot on a rectangle round the visible screen.
        const Vector2 facing = Vector2Normalize(Vector2Subtract(game.run.player.position, bossCenter));
        const Vector2 mouth = Vector2Add(bossCenter, Vector2Scale(facing, boss.size.x / 2 * 0.95F));
        const Vector2 view = game.run.player.position;
        const float hx = static_cast<float>(game.resources.screenWidth) / 2;
        const float hy = static_cast<float>(game.resources.screenHeight) / 2;
        const float perimeter = 4 * (hx + hy);
        for (int32_t si = 0; static_cast<float>(si) * wreckwormWallSpacing < perimeter; si++)
        {
            const float s = static_cast<float>(si) * wreckwormWallSpacing;
            game.run.gasHazards.push_back(GasHazard{
                .position = mouth,
                .radius = wreckwormWallRadius,
                .seed = static_cast<float>(GetRandomValue(0, 10000)),
                .life = wreckwormCloudLifespan,
                .isFire = boss.krakenSnakeVariant,
                .breath = true,
                .target = breathWallPoint(view, hx, hy, s)});
        }
        playSFX(game, game.resources.sounds.spreadBurst);
        break;
    }
    case BossAttack::Devour:
        slagmawErupt(game, boss);
        break;
    case BossAttack::TailWrap:
    {
        boss.stateTimer = wreckwormTailWrapDuration;
        boss.plateCount = 0;
        for (int32_t i = 0; i < boss.segmentCount; i++)
        {
            Boss* seg = findWreckwormSegment(game.run, boss.instanceId, i);
            if (seg == nullptr)
            {
                continue;
            }
            const Vector2 segCenter{.x = seg->position.x + seg->size.x / 2,
                                    .y = seg->position.y + seg->size.y / 2};
            const Vector2 rel = Vector2Subtract(segCenter, bossCenter);
            seg->plateAngleDeg = Vector2Length(rel) > 0.01F
                                     ? std::atan2(rel.y, rel.x) * RAD2DEG
                                     : 0.0F;
        }
        playSFX(game, game.resources.sounds.bossWindUp);
        triggerShake(game, 6, 0.25F);
        break;
    }
    case BossAttack::Count:
        break;
    }
}
