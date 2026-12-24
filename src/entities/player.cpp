#include "update.hpp"

#include "draw.hpp"
#include "entities/ship.hpp"
#include "menu.hpp"
#include "raymath.h"
#include "update_constants.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <utility>
#include <vector>

auto playerConstant(const GameplayState& run) -> float
{
    return 1 + static_cast<float>(run.level - 1) * UpdateConstants::playerConstantPerLevel;
}

auto nerveFrac(const GameplayState& run) -> float
{
    return run.player.nerve / UpdateConstants::nerveMax;
}

void gainNerve(GameplayState& run)
{
    run.player.nerve += nerveKillGain * (1.0F + nerveJunkieGain * ascension(run, AscensionType::NerveJunkie)) *
                        (1.0F - overdriveNerveCost * ascension(run, AscensionType::Overdrive));
    if (run.player.nerve > UpdateConstants::nerveMax)
    {
        run.player.nerve = UpdateConstants::nerveMax;
    }
}

auto isNerveChargeFeeding(const GameplayState& run) -> bool
{
    return run.player.charges < chargeCap(run) && run.player.nerve > 0 &&
           run.player.nerveChargeFeedTimer >= chargeFeedDelay;
}

void updateNerve(Game& game, float deltaTime)
{
    auto& player = game.run.player;

    if (player.charges >= chargeCap(game.run))
    {
        player.nerveChargeFeedTimer = 0;
    }
    else
    {
        player.nerveChargeFeedTimer += deltaTime;
        if (isNerveChargeFeeding(game.run))
        {
            const float drain = std::min(player.nerve, chargeFeedDrainRate * deltaTime);
            player.nerve -= drain;
            player.chargeRegenTimer -= deltaTime * (chargeFeedRegenMult - 1.0F);
        }
    }

    if (!player.nerveCharging)
    {
        return;
    }

    if (!nerveDown(game))
    {
        player.nerveCharging = false;
        return;
    }

    player.nerveChargeTimer -= deltaTime;
    if (player.nerveChargeTimer <= 0)
    {
        player.nerveCharging = false;
        player.nerve = 0;
        fireNerveBurst(game);
    }
}

void updateNerveBurstInput(Game& game)
{
    if (bossQteActive(game.run))
    {
        return;
    }
    auto& player = game.run.player;
    if (game.run.inBanishedRealm && !chaseRunning(game.run))
    {
        player.nerve = UpdateConstants::nerveMax;
    }
    if (!player.nerveCharging && nervePressed(game) &&
        player.nerve >= UpdateConstants::nerveMax)
    {
        player.nerveCharging = true;
        player.nerveChargeTimer = UpdateConstants::nerveBurstWindup;
        playSFX(game, game.resources.sounds.nerveCharge);
    }
}

void damagePlayer(Game& game, int32_t amount)
{
    if (game.sandbox && !game.sandboxDeathEnabled)
    {
        return;
    }

    if (game.run.player.invulnerable || game.tutorial.active)
    {
        return; // the tutorial ship cannot be hurt
    }

    if (bossQteActive(game.run))
    {
        return; // only a failed prompt hurts, and that ends the cutscene first
    }
    if (game.run.shipBreakup.active)
    {
        return; // already dying; updateShipBreakup lands the last hit
    }

    if (game.run.player.nerveCharging)
    {
        game.run.player.nerveCharging = false;
        game.run.player.nerve = 0;
        playSFX(game, game.resources.sounds.nerveFizzle);
    }

    if (game.run.player.shieldStacks > 0)
    {
        game.run.player.shieldStacks--;
        game.run.player.immunityTimer = 1.0F;
        playSFX(game, game.resources.sounds.hit);
        triggerPlayerHitShake(game.run, 3, 0.15F);
        return;
    }

    const float reduced =
        std::max(1.0F, static_cast<float>(amount + ascensionCount(game.run, AscensionType::NerveJunkie)) -
                           currentShip(game).armor);
    game.run.player.health -= reduced;
    game.run.player.immunityTimer = 1.0F;

    if (game.run.player.health <= 0 && game.run.player.secondWindReady)
    {
        game.run.player.secondWindReady = false;
        game.run.player.health = 1.0F;
        playSFX(game, game.resources.sounds.victory);
        triggerPlayerHitShake(game.run, 8, 0.3F);
        return;
    }

    if (game.run.player.health <= 0)
    {
        game.state = GameState::GAME_OVER;
        game.menuIndex = 0;
        playSFX(game, game.resources.sounds.defeat);
        triggerPlayerHitShake(game.run, 12, 0.5F);
        triggerHitPause(game, 0.15F);
        spawnDeathExplosion(game.run);
    }
    else
    {
        playSFX(game, game.resources.sounds.hit);
        triggerPlayerHitShake(game.run, 4, 0.2F);
    }
}

void spawnDeathExplosion(GameplayState& run)
{
    const std::array<Color, 3> debrisColors{Palette::Accent, Palette::Crit, Palette::Haze};

    for (int i = 0; i < 28; i++)
    {
        const float angle = static_cast<float>(GetRandomValue(0, 359)) * DEG2RAD;
        const float speed = static_cast<float>(GetRandomValue(20, 80)) / 10.0F;
        const Vector2 velocity{.x = std::cos(angle) * speed, .y = std::sin(angle) * speed};
        const float life = static_cast<float>(GetRandomValue(60, 100)) / 100.0F;

        run.deathParticles.push_back(
            Particle{.position = run.player.position,
                     .velocity = velocity,
                     .radius = static_cast<float>(GetRandomValue(2, 5)),
                     .life = life,
                     .maxLife = life,
                     .color = debrisColors.at(static_cast<size_t>(
                         GetRandomValue(0, static_cast<int32_t>(debrisColors.size() - 1))))});
    }
}

void updateDeathParticles(GameplayState& run, float deltaTime)
{
    for (auto& p : run.deathParticles)
    {
        p.position = Vector2Add(p.position, Vector2Scale(p.velocity, deltaTime * frameScale));
        p.life -= deltaTime;
    }

    std::erase_if(run.deathParticles, [](const Particle& p) { return p.life <= 0; });
}

void updateBossDeathShockwave(Game& game, float deltaTime)
{
    for (auto& wave : game.run.bossDeathShockwaves)
    {
        wave.timer -= deltaTime;

        const float progress =
            std::clamp(1 - wave.timer / UpdateConstants::bossDeathShockwaveDuration, 0.0F, 1.0F);
        const float radius = bossConstants::maxSlamRadius * progress;

        for (size_t i = 0; i < game.run.enemies.size(); i++)
        {
            if (game.run.enemies.at(i).active &&
                Vector2Distance(wave.position, game.run.enemies.at(i).position) <= radius)
            {
                killEnemyForBossAttack(game, i, true);
            }
        }

        for (auto& asteroid : game.run.asteroids)
        {
            if (asteroid.active && Vector2Distance(wave.position, asteroid.position) <= radius)
            {
                asteroid.active = false;
            }
        }

        const float prevProgress = std::clamp(
            1 - (wave.timer + deltaTime) / UpdateConstants::bossDeathShockwaveDuration, 0.0F, 1.0F);
        const float prevRadius = bossConstants::maxSlamRadius * prevProgress;
        for (auto& other : game.run.bosses)
        {
            const Vector2 otherCenter{.x = other.position.x + other.size.x / 2,
                                      .y = other.position.y + other.size.y / 2};
            const float distToBoss = Vector2Distance(wave.position, otherCenter);
            if (distToBoss <= radius && distToBoss > prevRadius)
            {
                other.health -= std::max(1, other.maxHealth / 50);
            }
        }

        if (!wave.hit)
        {
            if (const auto result = resolveExpandingWaveHit(game.run, wave.position, radius, false);
                result.resolved)
            {
                wave.hit = true;
                if (result.hit)
                {
                    damagePlayer(game, enemyDamage(game.run, 1));
                }
            }
        }
    }

    std::erase_if(game.run.bossDeathShockwaves,
                  [](const BossDeathShockwave& wave) { return wave.timer <= 0; });
}

// Blight Gate: the exit mouth the player just came out of leaves (or refreshes) a spore cloud.
void leaveBlightGateSpores(GameplayState& run)
{
    const Vector2 playerPos = run.player.position;
    const Vector2 exitMouth = Vector2Distance(playerPos, run.wormhole.positionA) <
                                      Vector2Distance(playerPos, run.wormhole.positionB)
                                  ? run.wormhole.positionA
                                  : run.wormhole.positionB;
    for (auto& cloud : run.gasHazards)
    {
        if (cloud.spores && Vector2Equals(cloud.position, exitMouth) != 0)
        {
            cloud.life = blightGateSporeLifetime;
            return;
        }
    }
    run.gasHazards.push_back(GasHazard{.position = exitMouth,
                                            .radius = blightGateSporeRadius,
                                            .seed = static_cast<float>(GetRandomValue(0, 10000)),
                                            .life = blightGateSporeLifetime,
                                            .anchored = true,
                                            .spores = true});
}

void updatePlayerMovement(Game& game, float deltaTime)
{
    if (bossQteActive(game.run))
    {
        return; // the QTE drives the ship (qte.cpp)
    }
    if (game.run.shipBreakup.active)
    {
        return; // torn apart: nothing left to steer
    }

    const Vector2 startPosition = game.run.player.position;

    const bool inBlackHole =
        game.run.blackhole.active &&
        Vector2Distance(game.run.player.position, game.run.blackhole.position) <=
            game.run.blackhole.influenceRadius;

    if (game.run.player.slowTimer > 0)
    {
        game.run.player.slowTimer -= deltaTime;
    }
    // Solar Forge rock is a dense gel that drags the ship.
    const bool inGel = currentBiome(game.run.waveNumber) == Biome::SolarForge &&
                       !isSolarForgeCaveOpen(game.run.player.position);
    if (game.run.player.dashing)
    {
        game.run.player.position = Vector2Add(
            game.run.player.position,
            Vector2Scale(game.run.player.dashVelocity,
                         deltaTime * frameScale * (inGel ? solarForgeGelDashMult : 1.0F)));
    }
    else
    {
        float effectiveSpeed = game.run.player.speed *
                               (1.0F + thrustersSpeed * ascension(game.run, AscensionType::Thrusters) -
                                bulwarkSpeedCost * ascension(game.run, AscensionType::Bulwark));
        if (inBlackHole)
        {
            effectiveSpeed -= blackHoleSlow;
        }
        if (game.run.player.slowTimer > 0)
        {
            effectiveSpeed *= 0.5F;
        }
        if (inGel)
        {
            effectiveSpeed *= solarForgeGelSpeedMult;
        }
        if (effectiveSpeed < 1)
        {
            effectiveSpeed = 1;
        }

        Vector2 moveDelta{};

        if (IsKeyDown(KEY_D))
        {
            moveDelta.x += effectiveSpeed;
        }
        if (IsKeyDown(KEY_A))
        {
            moveDelta.x -= effectiveSpeed;
        }
        if (IsKeyDown(KEY_W))
        {
            moveDelta.y -= effectiveSpeed;
        }
        if (IsKeyDown(KEY_S))
        {
            moveDelta.y += effectiveSpeed;
        }

        if (game.touch.visible)
        {
            moveDelta.x += game.touch.moveStick.axis.x * effectiveSpeed;
            moveDelta.y += game.touch.moveStick.axis.y * effectiveSpeed;
        }

        if (game.run.punctumTrapActive && !game.run.inBanishedRealm && Vector2Length(moveDelta) == 0)
        {
            const Vector2 toCenter =
                Vector2Subtract(game.run.blackhole.position, game.run.player.position);
            if (Vector2Length(toCenter) > 1.0F)
            {
                moveDelta = Vector2Scale(Vector2Normalize(toCenter), punctumTrapIdlePullSpeed);
            }
        }

        game.run.player.position =
            Vector2Add(game.run.player.position, Vector2Scale(moveDelta, deltaTime * frameScale));
    }

    if (inBlackHole)
    {
        blackHoleDrag(game.run.blackhole, game.run.player.position, blackHolePull,
                      game.run.player.dashing ? 0.0F : blackHoleSwirl, deltaTime);
    }

    bool exitedWormhole = false;
    if (game.run.player.dashing)
    {
        exitedWormhole = applyWormholeTransit(game.run, game.run.player.position,
                                              game.run.player.dashVelocity, game.run.player.radius);
    }
    else
    {
        Vector2 noVelocity{};
        exitedWormhole = applyWormholeTransit(game.run, game.run.player.position, noVelocity,
                                              game.run.player.radius);
    }
    if (exitedWormhole && currentBiome(game.run.waveNumber) == Biome::Rustbloom)
    {
        leaveBlightGateSpores(game.run);
    }

    game.run.player.velocity = Vector2Subtract(game.run.player.position, startPosition);

    if (chaseRunning(game.run))
    {
        keepShipInChase(game);
        return; // no edges, and its body hurts nobody
    }

    const Vector2 beforeWrap = game.run.player.position;
    if (game.run.inBanishedRealm || game.run.punctumTrapActive)
    {
        // Whole laps only: a throw can end several arenas away.
        game.run.player.position.x = Wrap(game.run.player.position.x, -punctumTrapHalfWidth, punctumTrapHalfWidth);
        game.run.player.position.y = Wrap(game.run.player.position.y, -punctumTrapHalfHeight, punctumTrapHalfHeight);
        // The wrap must not show in the backdrop: shift each layer by its share of the jump.
        if (const Vector2 jump = Vector2Subtract(game.run.player.position, beforeWrap); Vector2LengthSqr(jump) > 1.0F)
        {
            if (game.run.inBanishedRealm)
            {
                shiftBanishedRealm(game.run, jump);
            }
            const Vector2 tile{.x = static_cast<float>(game.resources.screenWidth), .y = static_cast<float>(game.resources.screenHeight)};
            const auto shift = [&](Vector2& pos, float parallax)
            {
                pos.x = Wrap(pos.x + jump.x * parallax, 0, tile.x);
                pos.y = Wrap(pos.y + jump.y * parallax, 0, tile.y);
            };
            for (auto& star : game.run.stars)
            {
                shift(star.position, starParallax(star.radius));
            }
            for (auto& mote : game.run.bgParticles)
            {
                shift(mote.position, dustParallax(mote.radius));
            }
        }
    }
    else if (const float dist = Vector2Length(game.run.player.position);
            dist > GameConstants::arenaHalf)
    {
        game.run.player.position =
            Vector2Scale(Vector2Normalize(game.run.player.position), GameConstants::arenaHalf);
    }

    // The gas wall eats the hull fast, ignoring hit immunity.
    if (Vector2Length(game.run.player.position) > GameConstants::wallInner &&
        game.run.player.health > 0)
    {
        game.run.player.boundaryWallTimer += deltaTime;
        if (game.run.player.boundaryWallTimer >= GameConstants::wallTick)
        {
            game.run.player.boundaryWallTimer -= GameConstants::wallTick;
            damagePlayer(game, GameConstants::wallTickDamage);
        }
    }
    else
    {
        game.run.player.boundaryWallTimer = 0;
    }

    bool touchingAnyBoss = false;
    for (auto& boss : game.run.bosses)
    {
        const Rectangle bossRect{.x = boss.position.x,
                                 .y = boss.position.y,
                                 .width = boss.size.x,
                                 .height = boss.size.y};
        if ((boss.health <= 0 && !boss.isBanished) || (boss.isSlagmaw && boss.moleUnder > 0.5F) ||
            !CheckCollisionCircleRec(game.run.player.position, game.run.player.radius, bossRect))
        {
            continue;
        }

        if (boss.isBanished && !banishedBodyTouches(boss, game.run.player.position, game.run.player.radius))
        {
            continue;
        }

        touchingAnyBoss = touchingAnyBoss || !boss.isBanished; // it hurts with its attacks, not by being there

        if ((boss.isBeltbreakerPlate || boss.isBeltbreaker || boss.usesDirector || boss.isSlagmaw) &&
            boss.state == BossState::SHOOTING &&
            boss.attack == BossAttack::ChargeDash && !boss.dashHitPlayer &&
            !game.run.player.dashing && !game.run.player.shieldActive &&
            game.run.player.immunityTimer <= 0)
        {
            // A dashing plate should land its hit immediately, not rely on the multi-second
            // "standing inside a boss" linger timer below — it's gone long before that fires.
            boss.dashHitPlayer = true;
            damagePlayer(game, enemyDamage(game.run, 2));
        }

        if (boss.isBanished)
        {
            if (game.run.player.dashing && !boss.hitByDash)
            {
                boss.hitByDash = true;
                if (boss.banishedStage == 1 && boss.banishedFinaleEyeDash && boss.banishedFinaleMove == Boss::BanishedMove::lunge && game.run.player.shieldActive)
                {
                    ramBanishedEye(game, boss);
                }
                else if (boss.banishedStage == 1 && !boss.banishedEyeChargeBurstUsed)
                {
                    damageBanishedEyeBurst(game, boss, banishedEyeBurstDamageDivisor);
                }
            }
            continue;
        }

        if (!game.run.player.dashing && game.run.player.shieldActive && boss.parryStunTimer <= 0)
        {
            boss.parryStunTimer = parryStunDuration;
            tryComboRefund(game.run);
            triggerBossShieldDashShake(game);
        }

        if (game.run.player.dashing && !boss.hitByDash)
        {
            boss.hitByDash = true;

            const bool coreVulnerable = boss.isBeltbreaker && !boss.beltbreakerShielded &&
                                        countAttachedAlivePlates(game.run, boss) == 0;
            const float coreBonusMult = coreVulnerable ? beltbreakerVulnerableDashDamageMult : 1.0F;
            const auto ramDamage = static_cast<int32_t>(
                static_cast<float>(game.run.player.shieldActive ? bossRamDamage * 2 : bossRamDamage) *
                currentShip(game).damageMult * coreBonusMult);
            damageBoss(game, boss, ramDamage, true, true);
            if (game.run.player.shieldActive)
            {
                game.run.player.chargeRegenTimer =
                    std::max(0.0F, game.run.player.chargeRegenTimer - shieldKillChargeRefund);
            }

            const bool plateShieldDash = boss.isBeltbreakerPlate && game.run.player.shieldActive;
            const bool segmentShieldDash =
                boss.isWreckwormSegment && boss.wreckwormDetached && game.run.player.shieldActive;
            const bool bonusShieldDash = plateShieldDash || segmentShieldDash;

            if (plateShieldDash)
            {
                boss.plateAttached = false;
                boss.plateReturning = boss.mirror; // knocked out of the beam's path: back to the core
                boss.mirror = false;
                boss.plateExcursionTimer = 0;
            }

            if (bonusShieldDash)
            {
                game.run.player.charges =
                    std::min(chargeCap(game.run), game.run.player.charges + 1);
                game.run.player.shieldActive = true;
                game.run.player.shieldTimer =
                    std::max(game.run.player.shieldTimer, beltbreakerPlateShieldDashShieldDuration);
            }

            if (game.run.player.shieldActive)
            {
                triggerBossShieldDashShake(game);
                boss.parryStunTimer = parryStunDuration;
                tryComboRefund(game.run);
                if (boss.isKraken)
                {
                    krakenStaggerSwipingTentacle(boss);
                }
            }
        }
    }

    for (size_t hi = 0; hi < game.run.eliteHazards.size(); hi++)
    {
        auto& hazard = game.run.eliteHazards.at(hi);
        if (!hazard.active ||
            !CheckCollisionCircles(game.run.player.position, game.run.player.radius,
                                   hazard.position, EliteHazardConstants::radius))
        {
            continue;
        }

        if (game.run.player.dashing && !hazard.hitByDash)
        {
            hazard.hitByDash = true;

            const auto ramDamage = static_cast<int32_t>(
                static_cast<float>(game.run.player.shieldActive ? bossRamDamage * 2 : bossRamDamage) *
                currentShip(game).damageMult);
            damageEliteHazard(game, hi, ramDamage);
            if (game.run.player.shieldActive)
            {
                game.run.player.chargeRegenTimer =
                    std::max(0.0F, game.run.player.chargeRegenTimer - shieldKillChargeRefund);
            }

            if (game.run.player.shieldActive)
            {
                game.run.player.charges =
                    std::min(chargeCap(game.run), game.run.player.charges + 1);
                game.run.player.shieldTimer =
                    std::max(game.run.player.shieldTimer, beltbreakerPlateShieldDashShieldDuration);
            }
        }
    }

    if (touchingAnyBoss && !game.run.player.dashing && !game.run.player.shieldActive)
    {
        game.run.player.bossBodyTimer += deltaTime;
        if (game.run.player.bossBodyTimer >= bossBodyLingerLimit)
        {
            game.run.player.bossBodyTimer = 0;
            damagePlayer(game, instakillDamage);
        }
    }
    else
    {
        game.run.player.bossBodyTimer = 0;
    }

    if (game.run.player.immunityTimer > 0)
    {
        game.run.player.immunityTimer -= deltaTime;
    }
}

void updateShieldAndBarrier(GameplayState& run, float deltaTime)
{
    if (run.player.shieldCooldownTimer > 0)
    {
        run.player.shieldCooldownTimer -= deltaTime;
    }
}

void tryComboRefund(GameplayState& run)
{
    if (run.player.comboActive && run.player.comboRefundEligible)
    {
        run.player.comboRefundEligible = false;
        run.player.charges = std::min(chargeCap(run), run.player.charges + 1);
    }
}

auto dashChunkDuration(const GameplayState& run) -> float
{
    return std::min(dashDuration + static_cast<float>(run.level - 1) * holdChunkPerLevel,
                    dashChunkCap);
}

auto chunkDuration(const GameplayState& run) -> float
{
    return holdChunkBaseDuration + static_cast<float>(run.level - 1) * holdChunkPerLevel;
}

auto chargeRegenDuration(const GameplayState& run) -> float
{
    const float duration =
        UpdateConstants::chargeRegenTime -
        static_cast<float>(run.skillLevels.at(static_cast<size_t>(SkillType::Barrier))) * 0.3F;
    return duration < 1 ? 1 : duration;
}

// Where a dash goes: where the ship points. In the chase it always points ahead, so there a dash
// goes the way it is moving.
static auto dashHeading(const Game& game) -> Vector2
{
    if (chaseRunning(game.run))
    {
        const Vector2 moving = game.touch.visible
                                   ? game.touch.moveStick.axis
                                   : Vector2{.x = static_cast<float>(IsKeyDown(KEY_D)) - static_cast<float>(IsKeyDown(KEY_A)),
                                             .y = static_cast<float>(IsKeyDown(KEY_S)) - static_cast<float>(IsKeyDown(KEY_W))};
        if (Vector2Length(moving) > 0.1F)
        {
            return Vector2Normalize(moving);
        }
    }
    return aimAtMouse(game);
}

void updateAbilityCharges(Game& game, float deltaTime)
{
    if (bossQteActive(game.run))
    {
        return;
    }
    if (game.run.player.charges < chargeCap(game.run))
    {
        game.run.player.chargeRegenTimer -=
            deltaTime / (1.0F + thrustersChargeRegen * ascension(game.run, AscensionType::Thrusters) +
                         reserveCellRegenCost * ascension(game.run, AscensionType::ReserveCell));
        if (game.run.player.chargeRegenTimer <= 0)
        {
            game.run.player.charges++;
            game.run.player.chargeRegenTimer = chargeRegenDuration(game.run);
        }
    }

    auto& player = game.run.player;
    const float chunk = chunkDuration(game.run);
    const float dashChunk = dashChunkDuration(game.run);
    const bool infiniteCharges = game.run.inBanishedRealm;

    const auto resetDashHitFlags = [&]()
    {
        for (auto& enemy : game.run.enemies)
        {
            enemy.hitByDash = false;
        }
        for (auto& boss : game.run.bosses)
        {
            boss.hitByDash = false;
        }
        for (auto& hazard : game.run.eliteHazards)
        {
            hazard.hitByDash = false;
        }
    };

    const bool comboTrigger =
        !player.dashing && !player.shieldActive &&
        (IsMouseButtonPressed(MOUSE_BUTTON_MIDDLE) ||
         (dashPressed(game) &&
          (shieldDown(game) ||
           static_cast<float>(GetTime()) - player.lastShieldClickTime <= comboClickWindow)) ||
         (shieldPressed(game) &&
          (dashDown(game) ||
           static_cast<float>(GetTime()) - player.lastDashClickTime <= comboClickWindow)));

    if (dashPressed(game))
    {
        player.lastDashClickTime = static_cast<float>(GetTime());
    }
    if (shieldPressed(game))
    {
        player.lastShieldClickTime = static_cast<float>(GetTime());
    }

    if (comboTrigger &&
        (infiniteCharges || player.charges >= comboBaseCost || player.overdriveTimer > 0))
    {
        if (!infiniteCharges && player.overdriveTimer <= 0)
        {
            player.charges = std::max(0, player.charges - comboBaseCost);
        }
        player.comboActive = true;
        player.comboRefundEligible = true;
        player.dashing = true;
        player.shieldActive = true;
        player.invulnerable = true;
        player.dashTimer = dashChunk;
        player.shieldTimer = dashChunk;
        player.dashVelocity =
            Vector2Scale(dashHeading(game), dashSpeed * currentShip(game).dashDistanceMult);
        resetDashHitFlags();
    }
    else if (dashPressed(game) && !player.dashing && !player.comboActive)
    {
        if (infiniteCharges || player.charges > 0 || player.overdriveTimer > 0)
        {
            if (!infiniteCharges && player.overdriveTimer <= 0)
            {
                player.charges--;
            }
            player.dashing = true;
            player.dashTimer = dashChunk;
            player.dashVelocity =
                Vector2Scale(dashHeading(game), dashSpeed * currentShip(game).dashDistanceMult);
            resetDashHitFlags();
        }
    }
    else if (shieldPressed(game) && !player.shieldActive && !player.comboActive)
    {
        if (infiniteCharges || player.charges > 0 || player.overdriveTimer > 0)
        {
            if (!infiniteCharges && player.overdriveTimer <= 0)
            {
                player.charges--;
            }
            player.shieldActive = true;
            player.shieldTimer = chunk;
        }
    }

    if (player.comboActive)
    {
        const bool stillHeld =
            dashDown(game) || shieldDown(game) || IsMouseButtonDown(MOUSE_BUTTON_MIDDLE);
        if (!stillHeld)
        {
            player.comboActive = false;
            player.dashing = false;
            player.shieldActive = false;
            player.invulnerable = false;
            player.shieldCooldownTimer = UpdateConstants::shieldCooldownDuration;
        }
        else
        {
            player.dashVelocity =
                Vector2Scale(dashHeading(game), dashSpeed * currentShip(game).dashDistanceMult);
            player.dashTimer -= deltaTime;
            if (player.dashTimer <= 0)
            {
                if (infiniteCharges || player.charges > 0 || player.overdriveTimer > 0)
                {
                    if (!infiniteCharges && player.overdriveTimer <= 0)
                    {
                        player.charges--;
                    }
                    player.dashTimer = dashChunk;
                    player.shieldTimer = dashChunk;
                    resetDashHitFlags();
                }
                else
                {
                    player.comboActive = false;
                    player.dashing = false;
                    player.shieldActive = false;
                    player.invulnerable = false;
                    player.shieldCooldownTimer = UpdateConstants::shieldCooldownDuration;
                }
            }
            else
            {
                player.shieldTimer = player.dashTimer;
            }
        }
    }
    else
    {
        const bool dashWasActive = player.dashing;

        if (player.dashing)
        {
            if (!dashDown(game))
            {
                player.dashing = false;
            }
            else
            {
                player.dashVelocity = Vector2Scale(dashHeading(game),
                                                   dashSpeed * currentShip(game).dashDistanceMult);
                player.dashTimer -= deltaTime;
                if (player.dashTimer <= 0)
                {
                    if (infiniteCharges || player.charges > 0 || player.overdriveTimer > 0)
                    {
                        if (!infiniteCharges && player.overdriveTimer <= 0)
                        {
                            player.charges--;
                        }
                        player.dashTimer = dashChunk;
                        resetDashHitFlags();
                    }
                    else
                    {
                        player.dashing = false;
                    }
                }
            }
        }

        if (dashWasActive && !player.dashing && player.shieldDashKill)
        {
            player.shieldDashKill = false;
            player.shieldDashGraceTimer = shieldDashKillGraceDuration;
            player.shieldActive = true;
        }

        if (player.shieldDashGraceTimer > 0)
        {
            player.shieldActive = true;
            player.shieldDashGraceTimer -= deltaTime;
            if (player.shieldDashGraceTimer <= 0)
            {
                player.shieldDashGraceTimer = 0;
                player.shieldActive = false;
                player.shieldCooldownTimer = UpdateConstants::shieldCooldownDuration;
            }
        }
        else if (player.shieldActive)
        {
            player.shieldTimer -= deltaTime;
            if (player.shieldTimer <= 0)
            {
                const bool stillHeld = shieldDown(game);
                if (stillHeld && (infiniteCharges || player.charges > 0 || player.overdriveTimer > 0))
                {
                    if (!infiniteCharges && player.overdriveTimer <= 0)
                    {
                        player.charges--;
                    }
                    player.shieldTimer = chunk;
                }
                else
                {
                    player.shieldActive = false;
                    player.shieldCooldownTimer = UpdateConstants::shieldCooldownDuration;
                }
            }
        }
    }

    player.shieldDashing = player.dashing && player.shieldActive;

    updateNerveBurstInput(game);
}

static auto mouseAim(const Game& game) -> Vector2;

auto aimAtMouse(const Game& game) -> Vector2
{
    if (chaseRunning(game.run))
    {
        return game.run.chase.aim;
    }
    if (game.run.qteFinisherPhase > 0 || game.run.qteStrike || game.run.qteAimHeld)
    {
        return game.run.qteAimDir; // the QTE finisher (or strike) turns the ship
    }
    if (game.run.qteActionTimer > 0 && game.run.player.dashing)
    {
        return Vector2Normalize(game.run.qteActionVelocity); // an answered dash goes nose first
    }
    const Vector2 aim = mouseAim(game);
    if (game.run.qteAimRelease > 0)
    {
        // Given back after a cutscene: it turns to the mouse instead of snapping to it.
        const float left = game.run.qteAimRelease / UpdateConstants::qteAimReleaseTime;
        return Vector2Rotate(aim, Vector2Angle(aim, game.run.qteAimDir) * left * left);
    }
    return aim;
}

static auto mouseAim(const Game& game) -> Vector2
{
    if (game.touch.visible)
    {
        return game.touch.aimDir;
    }

    const Vector2 mouse = GetMousePosition();
    const Rectangle box = letterBoxRect(game);
    const Vector2 center{.x = box.x + box.width / 2, .y = box.y + box.height / 2};
    const Vector2 dir = Vector2Subtract(mouse, center);
    if (Vector2Length(dir) == 0)
    {
        return Vector2{.x = 0, .y = -1};
    }
    return Vector2Normalize(dir);
}

// raylib synthesizes MOUSE_BUTTON_LEFT from any touch (for basic
// mouse-code compatibility), so once touch controls are active, real mouse
// state is unreliable - a stick drag would otherwise alias to a dash press.
// Touch mode is exclusive: only the dedicated buttons count.
auto dashPressed(const Game& game) -> bool
{
    if (game.touch.visible)
    {
        return game.touch.leftDash.pressed || game.touch.rightDash.pressed ||
              game.touch.leftCombo.pressed || game.touch.rightCombo.pressed;
    }
    return IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

auto dashDown(const Game& game) -> bool
{
    if (game.touch.visible)
    {
        return game.touch.leftDash.down || game.touch.rightDash.down || game.touch.leftCombo.down ||
              game.touch.rightCombo.down;
    }
    return IsMouseButtonDown(MOUSE_BUTTON_LEFT);
}

auto shieldPressed(const Game& game) -> bool
{
    if (game.touch.visible)
    {
        return game.touch.leftShield.pressed || game.touch.rightShield.pressed ||
              game.touch.leftCombo.pressed || game.touch.rightCombo.pressed;
    }
    return IsMouseButtonPressed(MOUSE_BUTTON_RIGHT);
}

auto shieldDown(const Game& game) -> bool
{
    if (game.touch.visible)
    {
        return game.touch.leftShield.down || game.touch.rightShield.down ||
              game.touch.leftCombo.down || game.touch.rightCombo.down;
    }
    return IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
}

auto nerveDown(const Game& game) -> bool
{
    if (game.touch.visible)
    {
        return game.touch.nerve.down;
    }
    return IsKeyDown(KEY_SPACE);
}

auto nervePressed(const Game& game) -> bool
{
    if (game.touch.visible)
    {
        return game.touch.nerve.pressed;
    }
    return IsKeyPressed(KEY_SPACE);
}

auto pausePressed(const Game& game) -> bool
{
    return game.touch.visible && game.touch.pause.pressed;
}

auto touchControlLayout(const Game& game) -> TouchLayout
{
    const float scale = guiUiScale(game);
    const auto w = static_cast<float>(game.resources.windowWidth);
    const auto h = static_cast<float>(game.resources.windowHeight);

    // 2x the original sizing - touch targets sized for a desktop-DPI
    // assumption were too small on Android's much higher pixel density.
    constexpr float margin = 180.0F;
    constexpr float stickRadius = 170.0F;
    constexpr float pauseMargin = 80.0F;
    constexpr float pauseRadius = 68.0F;
    constexpr float nerveRadius = 70.0F;
    constexpr float nerveGap = 30.0F; // gap above the cluster
    // Shield and dash stacked vertically as one panel (split by a gap),
    // combo as a separate full-height bar next to that panel - real,
    // distinct button shapes rather than a connected outline.
    constexpr float panelHeight = 240.0F;
    constexpr float panelWidth = 150.0F;
    constexpr float comboBarWidth = 64.0F;
    constexpr float innerGap = 14.0F; // between shield/dash halves, and panel/combo bar
    constexpr float clusterGap = 40.0F; // gap from the stick's edge
    constexpr float buttonChamfer = 18.0F; // corner cut size, drawn shape only

    const float scaledMargin = margin * scale;
    const float scaledStickRadius = stickRadius * scale;
    const float scaledPauseMargin = pauseMargin * scale;
    const float scaledPauseRadius = pauseRadius * scale;
    const float scaledNerveRadius = nerveRadius * scale;
    const float scaledPanelHeight = panelHeight * scale;
    const float scaledPanelWidth = panelWidth * scale;
    const float scaledComboBarWidth = comboBarWidth * scale;
    const float scaledInnerGap = innerGap * scale;
    const float scaledClusterGap = clusterGap * scale;
    const float scaledButtonChamfer = buttonChamfer * scale;
    const float scaledHalfHeight = (scaledPanelHeight - scaledInnerGap) / 2.0F;

    // Fixed physical positions, independent of the move/aim swap below - the
    // clusters sit next to whichever stick is physically on that side, and
    // provide the same dash+shield either way.
    const Vector2 leftStickAnchor{.x = scaledMargin + scaledStickRadius,
                                  .y = h - scaledMargin - scaledStickRadius};
    const Vector2 rightStickAnchor{.x = w - scaledMargin - scaledStickRadius,
                                   .y = h - scaledMargin - scaledStickRadius};
    const bool swap = game.resources.settings.swapTouchSticks;

    const float clusterY = leftStickAnchor.y;
    const float panelTop = clusterY - scaledPanelHeight / 2.0F;

    // Combo bar sits nearest the stick; the shield/dash panel sits further
    // out towards the screen edge. Mirrored for the right side.
    const float leftComboX = leftStickAnchor.x + scaledStickRadius + scaledClusterGap;
    const float leftPanelX = leftComboX + scaledComboBarWidth + scaledInnerGap;
    const float rightComboX =
        rightStickAnchor.x - scaledStickRadius - scaledClusterGap - scaledComboBarWidth;
    const float rightPanelX = rightComboX - scaledInnerGap - scaledPanelWidth;

    const auto stackedRects = [&](float panelX) -> std::pair<Rectangle, Rectangle>
    {
        const Rectangle shieldRect{
            .x = panelX, .y = panelTop, .width = scaledPanelWidth, .height = scaledHalfHeight};
        const Rectangle dashRect{.x = panelX,
                                 .y = panelTop + scaledHalfHeight + scaledInnerGap,
                                 .width = scaledPanelWidth,
                                 .height = scaledHalfHeight};
        return {shieldRect, dashRect};
    };
    const auto comboRect = [&](float comboX) -> Rectangle
    {
        return Rectangle{
            .x = comboX, .y = panelTop, .width = scaledComboBarWidth, .height = scaledPanelHeight};
    };

    const auto [leftShieldRect, leftDashRect] = stackedRects(leftPanelX);
    const auto [rightShieldRect, rightDashRect] = stackedRects(rightPanelX);

    return TouchLayout{
        // Move/aim can swap which physical side they're on (Settings ->
        // Swap Sticks), for players who prefer the other hand on movement.
        .moveStickAnchor = swap ? rightStickAnchor : leftStickAnchor,
        .aimStickAnchor = swap ? leftStickAnchor : rightStickAnchor,
        .stickRadius = scaledStickRadius,
        // Above the left panel.
        .nerveCenter = Vector2{.x = leftPanelX + scaledPanelWidth / 2.0F,
                               .y = panelTop - nerveGap * scale - scaledNerveRadius},
        .nerveRadius = scaledNerveRadius,
        // Top-center - the HUD hugs both top corners (health/score/XP on the
        // left, ability slots/status icons on the right), so this is the one
        // top-edge spot that stays clear of it.
        .pauseCenter = Vector2{.x = w / 2, .y = scaledPauseMargin + scaledPauseRadius},
        .pauseRadius = scaledPauseRadius,
        .buttonChamfer = scaledButtonChamfer,
        .leftShieldRect = leftShieldRect,
        .leftComboRect = comboRect(leftComboX),
        .leftDashRect = leftDashRect,
        .rightShieldRect = rightShieldRect,
        .rightComboRect = comboRect(rightComboX),
        .rightDashRect = rightDashRect,
    };
}

namespace
{

constexpr float touchStickDeadzone = 0.08F;

// Advances one stick's live drag, or springs it back to center on release
// (normal joystick behavior).
void updateTouchStick(TouchStick& stick, Vector2 anchor, float radius, int32_t touchCount)
{
    if (stick.touchId == -1)
    {
        return;
    }

    for (int32_t i = 0; i < touchCount; i++)
    {
        if (GetTouchPointId(i) != stick.touchId)
        {
            continue;
        }

        const Vector2 pos = GetTouchPosition(i);
        Vector2 offset = Vector2Subtract(pos, anchor);
        const float len = Vector2Length(offset);
        if (len > radius)
        {
            offset = Vector2Scale(offset, radius / len);
        }
        stick.offset = offset;
        return;
    }

    // Touch is gone this frame - released, spring back to center.
    stick.touchId = -1;
    stick.offset = Vector2{};
}

// Deadzone with rescaling: response ramps up smoothly from 0 right at the
// deadzone edge instead of jumping straight to a fraction of full strength,
// so small pushes register - more sensitive than a plain cutoff.
auto resolveAxis(const TouchStick& stick, float radius) -> Vector2
{
    if (radius <= 0)
    {
        return Vector2{};
    }
    const Vector2 raw = Vector2Scale(stick.offset, 1.0F / radius);
    const float len = Vector2Length(raw);
    if (len < touchStickDeadzone)
    {
        return Vector2{};
    }
    const float rescaled = std::min(1.0F, (len - touchStickDeadzone) / (1.0F - touchStickDeadzone));
    return Vector2Scale(raw, rescaled / len);
}

void releaseIfGone(int32_t& touchId, int32_t touchCount)
{
    if (touchId == -1)
    {
        return;
    }
    for (int32_t i = 0; i < touchCount; i++)
    {
        if (GetTouchPointId(i) == touchId)
        {
            return;
        }
    }
    touchId = -1;
}

}

auto touchInputActive(const Game& game) -> bool
{
#if defined(PLATFORM_ANDROID)
    (void)game;
    return true;
#else
    return game.touch.hasEverTouched;
#endif
}

void updateTouchControls(Game& game)
{
    auto& touch = game.touch;

    if (GetTouchPointCount() > 0)
    {
        touch.hasEverTouched = true;
    }

    const bool wasVisible = touch.visible;
    touch.visible = game.state == GameState::GAMEPLAY && touchInputActive(game);

    if (!touch.visible)
    {
        if (wasVisible)
        {
            const bool hadEverTouched = touch.hasEverTouched;
            touch = TouchControls{};
            touch.hasEverTouched = hadEverTouched;
        }
        return;
    }

    const TouchLayout layout = touchControlLayout(game);
    const int32_t count = GetTouchPointCount();

    releaseIfGone(touch.leftShield.touchId, count);
    releaseIfGone(touch.leftCombo.touchId, count);
    releaseIfGone(touch.leftDash.touchId, count);
    releaseIfGone(touch.rightShield.touchId, count);
    releaseIfGone(touch.rightCombo.touchId, count);
    releaseIfGone(touch.rightDash.touchId, count);
    releaseIfGone(touch.nerve.touchId, count);
    releaseIfGone(touch.pause.touchId, count);

    const std::array<std::pair<TouchButton*, std::pair<Vector2, float>>, 2> circleButtons{{
        {&touch.pause, {layout.pauseCenter, layout.pauseRadius}},
        {&touch.nerve, {layout.nerveCenter, layout.nerveRadius}},
    }};
    const std::array<std::pair<TouchButton*, Rectangle>, 6> rectButtons{{
        {&touch.leftShield, layout.leftShieldRect},
        {&touch.leftCombo, layout.leftComboRect},
        {&touch.leftDash, layout.leftDashRect},
        {&touch.rightShield, layout.rightShieldRect},
        {&touch.rightCombo, layout.rightComboRect},
        {&touch.rightDash, layout.rightDashRect},
    }};

    const std::array<bool, 2> circleWasDown{touch.pause.down, touch.nerve.down};
    const std::array<bool, 6> rectWasDown{touch.leftShield.down,  touch.leftCombo.down,
                                          touch.leftDash.down,    touch.rightShield.down,
                                          touch.rightCombo.down,  touch.rightDash.down};

    for (int32_t i = 0; i < count; i++)
    {
        const int32_t id = GetTouchPointId(i);
        const Vector2 pos = GetTouchPosition(i);

        bool claimed = id == touch.moveStick.touchId || id == touch.aimStick.touchId;
        for (const auto& [button, zone] : circleButtons)
        {
            claimed = claimed || id == button->touchId;
        }
        for (const auto& [button, zone] : rectButtons)
        {
            claimed = claimed || id == button->touchId;
        }
        if (claimed)
        {
            continue;
        }

        bool claimedByButton = false;
        for (const auto& [button, zone] : circleButtons)
        {
            if (button->touchId == -1 && CheckCollisionPointCircle(pos, zone.first, zone.second))
            {
                button->touchId = id;
                claimedByButton = true;
                break;
            }
        }
        for (const auto& [button, zone] : rectButtons)
        {
            if (claimedByButton)
            {
                break;
            }
            if (button->touchId == -1 && CheckCollisionPointRec(pos, zone))
            {
                button->touchId = id;
                claimedByButton = true;
            }
        }
        if (claimedByButton)
        {
            continue;
        }

        if (touch.moveStick.touchId == -1 &&
            CheckCollisionPointCircle(pos, layout.moveStickAnchor, layout.stickRadius))
        {
            touch.moveStick.touchId = id;
        }
        else if (touch.aimStick.touchId == -1 &&
                CheckCollisionPointCircle(pos, layout.aimStickAnchor, layout.stickRadius))
        {
            touch.aimStick.touchId = id;
        }
    }

    for (size_t i = 0; i < circleButtons.size(); i++)
    {
        TouchButton& button = *circleButtons.at(i).first;
        button.down = button.touchId != -1;
        button.pressed = button.down && !circleWasDown.at(i);
    }
    for (size_t i = 0; i < rectButtons.size(); i++)
    {
        TouchButton& button = *rectButtons.at(i).first;
        button.down = button.touchId != -1;
        button.pressed = button.down && !rectWasDown.at(i);
    }

    updateTouchStick(touch.moveStick, layout.moveStickAnchor, layout.stickRadius, count);
    updateTouchStick(touch.aimStick, layout.aimStickAnchor, layout.stickRadius, count);

    touch.moveStick.axis = resolveAxis(touch.moveStick, layout.stickRadius);
    touch.aimStick.axis = resolveAxis(touch.aimStick, layout.stickRadius);

    if (Vector2Length(touch.aimStick.axis) > 0.001F)
    {
        touch.aimDir = Vector2Normalize(touch.aimStick.axis);
    }
    else if (Vector2Length(touch.moveStick.axis) > 0.001F)
    {
        touch.aimDir = Vector2Normalize(touch.moveStick.axis);
    }
}

auto mouseWorldPos(const Game& game) -> Vector2
{
    const Vector2 mouse = GetMousePosition();
    const Rectangle box = letterBoxRect(game);
    const Vector2 center{.x = box.x + box.width / 2, .y = box.y + box.height / 2};
    const float scale = game.resources.renderScale;
    if (scale <= 0)
    {
        return game.run.player.position;
    }
    return Vector2Add(game.run.player.position,
                      Vector2Scale(Vector2Subtract(mouse, center), 1.0F / scale));
}

void updatePlayerBuffs(Game& game, float deltaTime)
{
    auto& player = game.run.player;

    for (auto& timer : player.elementalBuffTimer)
    {
        if (timer > 0)
        {
            timer = std::max(0.0F, timer - deltaTime);
        }
    }

    if (player.regenTimer > 0)
    {
        player.regenTimer = std::max(0.0F, player.regenTimer - deltaTime);
        if (pickupsHeal(game.run))
        {
            player.health = std::min(player.maxHealth, player.health + player.regenRate * deltaTime);
        }
    }

    if (player.burnRefreshTimer > 0)
    {
        player.burnRefreshTimer -= deltaTime;
        if (player.burnRefreshTimer <= 0)
        {
            player.burnDps = 0;
        }
    }
    if (player.burnDps > 0 && player.health > 0)
    {
        player.burnDamageAccum += player.burnDps * deltaTime;
        if (player.burnDamageAccum >= 1.0F)
        {
            const auto tick = static_cast<int32_t>(player.burnDamageAccum);
            damagePlayer(game, tick);
            player.burnDamageAccum -= static_cast<float>(tick);
        }
    }

    if (player.overchargeTimer > 0)
    {
        player.overchargeTimer = std::max(0.0F, player.overchargeTimer - deltaTime);
    }
    player.blindTimer = std::max(0.0F, player.blindTimer - deltaTime);
    player.frenzyTimer = std::max(0.0F, player.frenzyTimer - deltaTime);

    if (player.overdriveTimer > 0)
    {
        player.overdriveTimer = std::max(0.0F, player.overdriveTimer - deltaTime);
    }

    updateDashBlasts(game, deltaTime);
    updateChainBlasts(game, deltaTime);
}

// While dashing: blast markers dropped along the path that detonate a beat later.
void updateDashBlasts(Game& game, float deltaTime)
{
    auto& player = game.run.player;
    if (player.dashing && Vector2Length(player.dashVelocity) > 0.01F)
    {
        player.dashBlastTimer -= deltaTime;
        if (player.dashBlastTimer <= 0 && player.dashBlastCount < dashBlastMax)
        {
            player.dashBlastTimer = dashBlastInterval;
            player.dashBlastCount++;
            game.run.dashBlasts.push_back(Particle{.position = player.position,
                                                   .life = dashBlastFuse,
                                                   .maxLife = dashBlastFuse,
                                                   .color = Palette::Accent});
        }
    }
    else
    {
        player.dashBlastCount = 0;
        player.dashBlastTimer = dashBlastInterval * 0.5F; // the first marker lands just after the start
    }

    const auto dmg = static_cast<int32_t>(static_cast<float>(dashDamage) * dashBlastDamageMult *
                                          currentShip(game).damageMult);
    for (auto& blast : game.run.dashBlasts)
    {
        blast.life -= deltaTime;
        if (blast.life > 0)
        {
            continue;
        }
        for (size_t i = 0; i < game.run.enemies.size(); i++)
        {
            auto& enemy = game.run.enemies.at(i);
            if (enemy.active && !enemy.phased &&
                CheckCollisionCircles(blast.position, dashBlastRadius, enemy.position, enemyCollisionRadius(enemy)))
            {
                damageEnemy(game, i, dmg);
                recordDamage(game.run, DamageSource::Dash, dmg);
            }
        }
        for (auto& boss : game.run.bosses)
        {
            const Vector2 center{.x = boss.position.x + boss.size.x / 2, .y = boss.position.y + boss.size.y / 2};
            if (boss.health > 0 && Vector2Distance(center, blast.position) <= dashBlastRadius + boss.size.x / 2)
            {
                damageBoss(game, boss, dmg, false);
                recordDamage(game.run, DamageSource::Dash, dmg);
            }
        }
        spawnKillExplosion(game.run, blast.position, Palette::Charge, 10, 0.9F);
    }
    std::erase_if(game.run.dashBlasts, [](const Particle& p) { return p.life <= 0; });
}

void collectLifeOrb(Game& game)
{
    if (!pickupsHeal(game.run))
    {
        return;
    }
    game.run.player.health = std::min(game.run.player.health + 0.5F, game.run.player.maxHealth);
    playSFX(game, game.resources.sounds.heal);
}
