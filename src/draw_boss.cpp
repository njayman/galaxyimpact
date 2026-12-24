#include "draw_internal.hpp"

#include <algorithm>
#include <array>
#include <numbers>

namespace DrawDetail
{
// A flat plate of hull or rock: body, a lighter face raised toward the light (upper left) and two
// darker pits. Parts are told apart by shade alone, no lines.
void drawPanelShape(Vector2 center, float radius, int32_t sides, float rotationDeg, Color baseColor,
                    float seed)
{
    const auto plate = [&](Vector2 at, float size, float turn, Color color)
    {
        if (sides <= 2)
        {
            DrawCircleV(at, size, color);
        }
        else
        {
            DrawPoly(at, sides, size, turn, color);
        }
    };
    const auto tone = [&](Color toward, float amount)
    {
        Color c = ColorLerp(baseColor, toward, amount);
        c.a = baseColor.a;
        return c;
    };
    plate(center, radius, rotationDeg, baseColor);
    plate(Vector2Add(center, Vector2{.x = -radius * 0.08F, .y = -radius * 0.1F}), radius * 0.7F, rotationDeg,
          tone(Palette::StructLight, 0.1F));
    for (int32_t i = 0; i < 2; i++)
    {
        const float pit = seed * 19.0F + static_cast<float>(i) * 29.0F;
        const float angle = (hashNoise(pit) + static_cast<float>(i)) * std::numbers::pi_v<float>;
        const float dist = (0.2F + 0.2F * hashNoise(pit + 1.0F)) * radius;
        const Vector2 at = Vector2Add(center, Vector2{.x = std::cos(angle) * dist, .y = std::sin(angle) * dist});
        DrawPoly(at, 5, radius * (0.1F + 0.1F * hashNoise(pit + 2.0F)), hashNoise(pit + 3.0F) * 360.0F, tone(Palette::Void, 0.3F));
    }
}

void drawPanelHex(Vector2 center, float radius, float rotationDeg, Color baseColor, float seed)
{
    drawPanelShape(center, radius, 6, rotationDeg, baseColor, seed);
}

// Dazed: stars circling overhead. Read: a pulsing ring when the boss picks a counter-pattern.
void drawBossDirectorTells(const Boss& boss, Vector2 center)
{
    const float r = std::max(boss.size.x, boss.size.y) / 2;
    const auto t = static_cast<float>(GetTime());
    if (boss.dazedTimer > 0)
    {
        for (int i = 0; i < 3; i++)
        {
            const float a = t * 4.0F + static_cast<float>(i) * 2.094F;
            DrawCircleV(Vector2{.x = center.x + std::cos(a) * r * 0.6F,
                                .y = center.y - r * 0.9F + std::sin(a) * r * 0.2F},
                        r * 0.08F, Palette::Accent);
        }
    }
    if (boss.readTellTimer > 0)
    {
        const float pulse = 1.0F + 0.15F * std::sin(t * 20.0F);
        DrawRing(center, r * 1.15F * pulse, r * 1.25F * pulse, 0, 360, 48,
                 Fade(Palette::Crit, std::min(1.0F, boss.readTellTimer * 2.0F)));
    }
}

namespace
{
// The cord between the Pair: slack links, amber while it is raising a downed twin.
void drawTwinCord(const Boss& boss, const Boss& twin, Vector2 from, Vector2 to)
{
    const bool raising = boss.downedTimer > 0 || twin.downedTimer > 0;
    const Color light = raising ? Palette::Charge : ColorLerp(boss.baseColor, Palette::StructLight, 0.35F);
    const Vector2 span = Vector2Subtract(to, from);
    const Vector2 side = Vector2Scale(Vector2Normalize(Vector2{.x = -span.y, .y = span.x}), 14.0F);
    std::array<Vector2, 7> pts{};
    for (size_t i = 0; i < pts.size(); i++)
    {
        const float f = static_cast<float>(i) / static_cast<float>(pts.size() - 1);
        const float sway = std::sin(f * std::numbers::pi_v<float>) * std::sin(static_cast<float>(GetTime()) * 2.0F + f * 7.0F);
        pts.at(i) = Vector2Add(Vector2Lerp(from, to, f), Vector2Scale(side, sway));
    }
    drawChain(pts, 9, 9, Fade(light, 0.55F), Fade(ColorLerp(light, Palette::Void, 0.5F), 0.55F));
}

// What the hull signatures put on the field, warnings first (see boss_signatures.cpp).
void drawBossSignature(const Boss& boss, const Boss* twin, Vector2 center)
{
    const auto t = static_cast<float>(GetTime());
    const float progress = 1.0F - std::clamp(boss.attackTimer / std::max(0.01F, boss.runTell), 0.0F, 1.0F);
    const float radius = boss.size.x / 2;
    if (boss.pattern == BossPattern::TetherSweep && boss.tetherLead && boss.patternStep >= 2 && twin != nullptr)
    {
        // Where the cord goes next, then the cord itself.
        const Vector2 arm = Vector2Scale(boss.runDir, boss.runTravel);
        for (const float ahead : {0.5F, 0.25F})
        {
            const Vector2 a = Vector2Rotate(arm, ahead * boss.sweepSpin);
            drawDangerLane(Vector2Add(boss.runStart, a), Vector2Subtract(boss.runStart, a), 8, 0, false, Palette::Accent);
        }
        if (boss.patternStep == 2)
        {
            drawDangerLane(Vector2Add(boss.runStart, arm), Vector2Subtract(boss.runStart, arm), 11, progress, true, Palette::Accent);
        }
        else
        {
            drawBeam(Vector2Add(boss.runStart, arm), Vector2Subtract(boss.runStart, arm), 16.0F, -1.0F, Palette::Accent);
        }
    }
    if (boss.pattern == BossPattern::Pylons && boss.patternStep != 0)
    {
        for (size_t i = 0; i + 1 < static_cast<size_t>(boss.prismPoints); i++)
        {
            const Vector2 from = boss.prismPath.at(i);
            const Vector2 to = boss.prismPath.at(i + 1);
            if (boss.patternStep == 1)
            {
                drawDangerLane(from, to, 10, progress, true, Palette::Accent);
            }
            else
            {
                drawBeam(from, to, 15.0F, -1.0F, Palette::Accent);
            }
        }
    }
    if (boss.prismShielded)
    {
        plateRing(center, radius * 1.3F, radius * 1.42F, 6, t * 35.0F, 14.0F, Fade(Palette::Shield, 0.75F));
        DrawCircleV(center, radius * 1.3F, Fade(Palette::Shield, 0.12F));
    }
    if (boss.pattern == BossPattern::PlateShed && boss.patternStep == 1)
    {
        for (int32_t i = -1; i <= 1; i++)
        {
            const Vector2 dir = Vector2Rotate(boss.runDir, static_cast<float>(i) * shedFanDeg * DEG2RAD);
            drawDangerLane(center, Vector2Add(center, Vector2Scale(dir, boss.runTravel)), 20, progress, true, Palette::Accent);
        }
    }
    if (boss.downedTimer > 0)
    {
        // Fills as it comes back.
        const float back = 1.0F - boss.downedTimer / twinDownTime;
        DrawRing(center, radius * 1.25F, radius * 1.37F, 0, 360, 40, Fade(Palette::StructMid, 0.5F));
        DrawRing(center, radius * 1.25F, radius * 1.37F, -90, -90 + 360 * back, 40, Palette::Charge);
    }
}
} // namespace

void drawBoss(const GameplayState& run, const Boss& boss)
{
    if (boss.isBanished && chaseRunning(run))
    {
        drawChaseBanished(run, boss);
        return;
    }
    const Vector2 bossCenter{.x = boss.position.x + boss.size.x / 2,
                             .y = boss.position.y + boss.size.y / 2};
    Color ufoColor = boss.health <= 0 ? Palette::StructDark : boss.color;
    // Beltbreaker plates and the Wreckworm's body show their health on themselves, no bars.
    const float partDamage = boss.isBeltbreakerPlate || boss.isWreckwormSegment
                                 ? 1.0F - std::clamp(static_cast<float>(boss.health) / static_cast<float>(std::max(1, boss.maxHealth)), 0.0F, 1.0F)
                                 : 0.0F;
    if (boss.hitFlashTimer > 0)
    {
        ufoColor =
            ColorLerp(ufoColor, WHITE, boss.hitFlashTimer / UpdateConstants::hitFlashDuration);
    }
    if (boss.burnDps > 0)
    {
        const float flicker = 0.6F + 0.4F * std::sin(static_cast<float>(GetTime()) * 10.0F);
        ufoColor = ColorLerp(ufoColor, Palette::ElementBurn, 0.5F * flicker);
    }
    if (boss.debuffFreeze)
    {
        ufoColor = ColorLerp(ufoColor, Palette::ElementFreeze, 0.35F);
    }
    if (boss.debuffStatic)
    {
        const float flicker = 0.5F + 0.5F * std::sin(static_cast<float>(GetTime()) * 18.0F);
        ufoColor = ColorLerp(ufoColor, Palette::ElementStatic, 0.4F * flicker);
    }
    if (boss.phaseInvulnTimer > 0)
    {
        const float flicker = 0.5F + 0.5F * std::sin(static_cast<float>(GetTime()) * 25.0F);
        ufoColor = ColorLerp(ufoColor, WHITE, 0.7F * flicker);
    }

    if (boss.isWreckwormHead && !boss.krakenSnakeVariant && boss.state == BossState::WINDING_UP &&
        boss.attack == BossAttack::Barrage)
    {
        // Spore Spit tell: the head flares pale green.
        const float flare = 0.5F + 0.5F * std::sin(static_cast<float>(GetTime()) * 24.0F);
        ufoColor = ColorLerp(ufoColor, ColorLerp(Palette::RustbloomAccent, WHITE, 0.5F), flare);
    }

    const float deathElapsed = bossDeathAnimDuration - boss.deathAnimTimer;
    if (boss.deathAnimTimer >= 0 && deathElapsed < bossDeathBlinkDuration)
    {
        const float blink = std::sin(static_cast<float>(GetTime()) * 30.0F) > 0 ? 1.0F : 0.0F;
        ufoColor = ColorLerp(ufoColor, WHITE, blink);
    }

    const auto twinIt = std::ranges::find_if(run.bosses, [&](const Boss& other)
                                             { return &other != &boss && boss.pairKey != 0 && other.pairKey == boss.pairKey && other.health > 0; });
    const Boss* twin = twinIt != run.bosses.end() && boss.health > 0 ? &*twinIt : nullptr;
    const auto sweeping = [](const Boss& b) { return b.tetherLead && b.pattern == BossPattern::TetherSweep && b.patternStep == 3; };
    if (twin != nullptr && !boss.pairSecond && !sweeping(boss) && !sweeping(*twin))
    {
        drawTwinCord(boss, *twin, bossCenter, Vector2Add(twin->position, Vector2Scale(twin->size, 0.5F)));
    }
    if (boss.downedTimer > 0)
    {
        ufoColor = ColorLerp(ufoColor, Palette::StructDark, 0.7F);
    }

    if (boss.isSlagmaw)
    {
        const float flash = boss.hitFlashTimer > 0 ? boss.hitFlashTimer / UpdateConstants::hitFlashDuration : 0.0F;
        drawLavaMole(run, boss, bossCenter, flash);
    }
    else if (boss.isWreckwormHead && boss.krakenSnakeVariant)
    {
        const bool green = ColorIsEqual(boss.color, Palette::RustbloomAccent); // the Wreckworm's signal, not this one's
        drawStormSerpentHead(bossCenter, boss.size.x / 2, green ? Palette::ElementFreeze : ufoColor, boss.wreckwormVelocity);
    }
    else if (boss.isWreckwormHead)
    {
        // The mouth gapes and turns on the player for Spore Spit, half-opens while coiling.
        const bool spitting = boss.attack == BossAttack::Barrage && boss.state != BossState::IDLE;
        const bool coiling = boss.attack == BossAttack::CoilClamp && boss.state != BossState::IDLE;
        const Vector2 toPlayer = Vector2Subtract(run.player.position, bossCenter);
        const Vector2 facing = spitting || Vector2Length(boss.wreckwormVelocity) < 1.0F
                                   ? toPlayer
                                   : boss.wreckwormVelocity;
        // Shut while it travels, breathing a crack; it opens to spit, half-opens to coil, and
        // hangs open while stunned.
        const float idleMouth = 0.04F + 0.04F * std::sin(static_cast<float>(GetTime()) * 2.0F);
        const float flash = std::clamp(boss.hitFlashTimer / UpdateConstants::hitFlashDuration, 0.0F, 1.0F);
        drawWreckwormHeadShape(bossCenter, boss.size.x / 2, static_cast<float>(boss.instanceId),
                               ColorLerp(ufoColor, WHITE, flash), facing,
                               [&]() -> float { if (spitting || boss.wreckwormPunishTimer > 0) { return 1.0F; } if (coiling) { return 0.55F; } return idleMouth; }());
    }
    else if (boss.isWreckwormSegment && boss.krakenSnakeVariant)
    {
        drawBossHull(BossShape::HexPlated, bossCenter, boss.size, ufoColor, partDamage);
    }
    else if (boss.isWreckwormSegment)
    {
        // Goo strand to the part ahead (the previous segment, or the head for the first).
        const Boss* ahead = nullptr;
        const Boss* head = nullptr;
        for (const auto& other : run.bosses)
        {
            if (other.health <= 0)
            {
                continue;
            }
            if (other.isWreckwormHead && other.instanceId == boss.segmentOwnerId)
            {
                head = &other;
            }
            else if (other.isWreckwormSegment && other.segmentOwnerId == boss.segmentOwnerId &&
                     other.segmentIndex == boss.segmentIndex - 1)
            {
                ahead = &other;
            }
        }
        if (boss.segmentIndex == 0)
        {
            ahead = head;
        }
        Vector2 spine{};
        if (ahead != nullptr && boss.health > 0)
        {
            const Vector2 aheadCenter{.x = ahead->position.x + ahead->size.x / 2,
                                      .y = ahead->position.y + ahead->size.y / 2};
            spine = Vector2Normalize(Vector2Subtract(aheadCenter, bossCenter));
            drawWreckwormGooBridge(bossCenter, aheadCenter, boss.size.x / 2,
                                   std::min(ahead->size.x / 2, boss.size.x * 0.8F),
                                   static_cast<float>(boss.segmentIndex));
        }
        // Bind: the whole body spins up while the coil closes.
        const bool binding = head != nullptr && head->attack == BossAttack::CoilClamp &&
                             head->state != BossState::IDLE;
        const float spinDir = boss.segmentIndex % 2 == 0 ? 1.0F : -1.0F;
        drawWreckwormSegmentShape(bossCenter, boss.size.x / 2,
                                  static_cast<float>(boss.segmentIndex + 1), ufoColor,
                                  boss.isArmorSegment,
                                  binding ? static_cast<float>(GetTime()) * 900.0F * spinDir : 0.0F,
                                  spine, partDamage);
        if (!boss.isArmorSegment && boss.health > 0)
        {
            const float lead = std::clamp(1.0F - boss.segmentVolleyTimer / wreckwormGunPopLead, 0.0F, 1.0F);
            const float ext = std::max(lead, boss.gunPopTimer / wreckwormGunRetractDuration);
            if (ext > 0.01F)
            {
                const Vector2 aim =
                    Vector2Normalize(Vector2Subtract(run.player.position, bossCenter));
                drawWreckwormSegmentGun(bossCenter, boss.size.x / 2, aim, ext,
                                        boss.gunPopTimer > wreckwormGunRetractDuration - 0.08F);
            }
        }
    }
    else if (boss.isKraken && boss.krakenEncounter >= 3 && run.bossCutscenePhase == 4)
    {
        // Hauled down the tear: it spirals in head first, shrinking and going dark.
        const float progress =
            std::clamp(1.0F - run.bossCutsceneTimer / krakenOutroTwirlDuration, 0.0F, 1.0F);
        const Vector2 hole = run.blackhole.position;
        const Vector2 arm = Vector2Rotate(Vector2Subtract(bossCenter, hole), progress * progress * 9.0F);
        drawKrakenShape(Vector2Add(hole, arm), boss.size.x / 2 * std::max(0.04F, 1.0F - progress),
                        static_cast<float>(boss.instanceId),
                        ColorLerp(ColorLerp(boss.baseColor, Palette::StructMid, 0.75F), BLACK, progress * 0.8F),
                        Vector2Rotate(Vector2Negate(arm), 0.9F), 0.35F + 1.5F * progress, Palette::StructDark);
    }
    else if (boss.isKraken)
    {
        // The body keeps its lavender; the attack colour shows in the eye and arm tips.
        const bool drained = boss.health <= 0 || run.bossCutscenePhase != 0;
        const bool idle = boss.color.r == Palette::StructMid.r && boss.color.g == Palette::StructMid.g;
        const float flash = std::clamp(boss.hitFlashTimer / UpdateConstants::hitFlashDuration, 0.0F, 1.0F);
        drawKrakenShape(bossCenter, boss.size.x / 2, static_cast<float>(boss.instanceId),
                        ColorLerp(drained ? ColorLerp(boss.baseColor, Palette::StructMid, 0.75F) : boss.baseColor, WHITE, flash),
                        Vector2Subtract(run.player.position, bossCenter), drained ? 0.35F : 1.0F,
                        idle || drained ? Palette::ElementFreeze : boss.color);
    }
    else if (boss.isBanished)
    {
        drawBanishedShape(bossCenter, boss, run.player.position);
    }
    else if (isFortress(boss))
    {
        drawFortressHull(bossCenter, boss.size, ufoColor, boss.armourFacing * RAD2DEG, fortressArmourUp(boss) && boss.health > 0,
                         std::clamp(boss.armourFlash / UpdateConstants::hitFlashDuration, 0.0F, 1.0F));
    }
    else
    {
        drawBossHull(boss.shape, bossCenter, boss.size, ufoColor, partDamage);
    }
    if (boss.usesDirector && boss.health > 0)
    {
        drawBossSignature(boss, twin, bossCenter);
    }
    drawElementalDebuffEffects(bossCenter, std::max(boss.size.x, boss.size.y) / 2, boss.burnDps > 0,
                               boss.debuffStatic, boss.debuffFreeze);
    drawBossDirectorTells(boss, bossCenter);
    if (boss.pattern == BossPattern::StrafeRun && boss.patternStep == 2)
    {
        // Telegraph the run lines (the start can sit near the screen edge).
        const float progress = 1.0F - boss.attackTimer / std::max(0.01F, boss.runTell);
        drawDangerLane(boss.runStart, boss.runEnd, boss.size.x / 2, progress, false, Palette::Accent);
        if (boss.phase >= 1)
        {
            drawDangerLane(Vector2Add(boss.runStart, boss.runMirrorShift), Vector2Add(boss.runEnd, boss.runMirrorShift),
                           boss.size.x / 2, progress, false, Palette::Accent);
        }
    }
    if (boss.decoyActive)
    {
        // P2 Hunter decoy: a flickering ghost of the hull on the mirror run.
        const float flicker = 0.5F + 0.15F * std::sin(static_cast<float>(GetTime()) * 22.0F);
        drawBossHull(boss.shape, boss.decoyCenter, boss.size, Fade(boss.color, flicker));
    }

    if (boss.isKraken)
    {
        for (int32_t slot = 0; slot < Boss::krakenLimbSlots; slot++)
        {
            if (boss.tentaclePhase.at(static_cast<size_t>(slot)) != 0)
            {
                drawKrakenTentacle(boss, slot);
            }
            if (boss.tentacleStaggered.at(static_cast<size_t>(slot)))
            {
                drawKrakenStaggeredTentacle(boss, slot);
            }
            drawKrakenLimb(boss, slot);
        }
        drawKrakenSnatch(boss);
    }
    if (boss.isBanished)
    {
        for (int32_t slot = 0; slot < Boss::banishedTentacleCount; slot++)
        {
            drawBanishedTentacle(boss, slot);
        }
        drawBanishedToss(boss, run.player.position);
        drawBanishedEye(boss, run.player.position);
    }

    if (boss.deathAnimTimer >= 0)
    {
        const float radius = std::max(boss.size.x, boss.size.y) / 2;
        if (deathElapsed >= bossDeathBlinkDuration &&
            deathElapsed < bossDeathBlinkDuration + bossDeathCrackDuration)
        {
            const float crackProgress =
                (deathElapsed - bossDeathBlinkDuration) / bossDeathCrackDuration;
            constexpr int32_t maxCracks = 8;
            const auto crackCount = static_cast<int32_t>(crackProgress * maxCracks);
            for (int32_t i = 0; i < crackCount; i++)
            {
                const float seed =
                    static_cast<float>(boss.instanceId) * 13.0F + static_cast<float>(i) * 7.0F;
                const float angle = hashNoise(seed) * 2.0F * std::numbers::pi_v<float>;
                const Vector2 start =
                    Vector2Add(bossCenter, Vector2{.x = std::cos(angle) * radius * 0.15F,
                                                   .y = std::sin(angle) * radius * 0.15F});
                const Vector2 end =
                    Vector2Add(bossCenter, Vector2{.x = std::cos(angle) * radius * 0.95F,
                                                   .y = std::sin(angle) * radius * 0.95F});
                // a split, widest at the middle of the hull and closing at its edge
                const Vector2 across{.x = -std::sin(angle) * radius * 0.07F, .y = std::cos(angle) * radius * 0.07F};
                flatTriangle(Vector2Add(start, across), Vector2Subtract(start, across), end, Fade(Palette::Void, 0.75F));
            }
        }
        else if (deathElapsed >= bossDeathBlinkDuration + bossDeathCrackDuration)
        {
            const float gatherElapsed =
                deathElapsed - bossDeathBlinkDuration - bossDeathCrackDuration;
            const float gatherProgress =
                std::clamp(gatherElapsed / bossDeathGatherDuration, 0.0F, 1.0F);
            constexpr int32_t particleCount = 14;
            for (int32_t i = 0; i < particleCount; i++)
            {
                const float seed =
                    static_cast<float>(boss.instanceId) * 17.0F + static_cast<float>(i) * 11.0F;
                const float angle = hashNoise(seed) * 2.0F * std::numbers::pi_v<float>;
                const float startDist = radius * (1.3F + hashNoise(seed + 1.0F) * 0.6F);
                const float dist = startDist * (1.0F - gatherProgress);
                const Vector2 pos = Vector2Add(
                    bossCenter, Vector2{.x = std::cos(angle) * dist, .y = std::sin(angle) * dist});
                DrawCircleV(pos, 4.0F, Fade(WHITE, 0.7F));
            }
            DrawCircleV(bossCenter, radius * (0.3F + gatherProgress * 0.5F),
                        Fade(WHITE, gatherProgress * 0.6F));
        }
    }

    if (boss.mirror) // a mirror: knock it away and the shot is lost
    {
        const float spin = static_cast<float>(GetTime()) * 160.0F;
        plateRing(bossCenter, boss.size.x * 0.78F, boss.size.x * 0.92F, 4, spin, 34.0F, Palette::Crit);
    }
    if (boss.isBeltbreakerPlate && boss.plateAttached)
    {
        DrawCircleV(bossCenter, boss.size.x * 0.75F, Fade(Palette::Shield, 0.12F));
    }

    if (boss.isBeltbreaker && !boss.beltbreakerShielded)
    {

        const float ringRadius = boss.size.x * 0.65F;
        DrawRing(bossCenter, ringRadius - 3, ringRadius + 3, -90.0F,
                 -90.0F + 360.0F * std::clamp(boss.shieldGenProgress, 0.0F, 1.0F), 48,
                 Palette::Shield);
    }

    if ((boss.isBeltbreaker && boss.beltbreakerPunishTimer > 0) ||
        (boss.isWreckwormHead && boss.wreckwormPunishTimer > 0) ||
        (boss.isSlagmaw && boss.slagmawPunishTimer > 0) || boss.qteStunTimer > 0)
    {
        // Punish Window: pulsing fragments ring the open core (Beltbreaker) or stunned head.
        const float pulse = 0.6F + 0.4F * std::sin(static_cast<float>(GetTime()) * 14.0F);
        const float ringRadius = boss.size.x * 0.62F;
        for (int32_t i = 0; i < 10; i++)
        {
            const float a = static_cast<float>(i) * 36.0F + static_cast<float>(GetTime()) * 40.0F;
            DrawRing(bossCenter, ringRadius - 3, ringRadius + 3, a, a + 22.0F, 6, Fade(Palette::Crit, pulse));
        }
    }

    if (boss.isBeltbreaker && boss.beltbreakerShielded)
    {

        const float total = UpdateConstants::beltbreakerShieldedDuration(boss.plateCount);
        const float frac = std::clamp(boss.beltbreakerShieldTimer / total, 0.0F, 1.0F);
        const float alpha =
            0.35F + 0.25F * (std::sin(static_cast<float>(GetTime()) * 3.0F) + 1.0F) * 0.5F;
        const float ringRadius = boss.size.x * 0.65F;
        DrawRing(bossCenter, ringRadius - 3, ringRadius + 3, -90.0F, -90.0F + 360.0F * frac, 48,
                 ColorAlpha(Palette::Shield, alpha + 0.3F));
    }

    // Afterimages behind a charging boss, so its speed and line read at a glance.
    if (boss.state == BossState::SHOOTING &&
        (boss.attack == BossAttack::ChargeDash || boss.attack == BossAttack::DashRush ||
         boss.attack == BossAttack::BurrowCharge) &&
        Vector2LengthSqr(boss.chargeVelocity) > 0.01F && !boss.isWreckwormHead &&
        !boss.isWreckwormSegment && !boss.isKraken && !boss.isBanished &&
        (!boss.isSlagmaw || boss.attack != BossAttack::ChargeDash)) // a leaping mole trails nothing
    {
        const Vector2 back = Vector2Normalize(Vector2Negate(boss.chargeVelocity));
        for (int32_t k = 1; k <= 4; k++)
        {
            const auto f = static_cast<float>(k);
            const Vector2 ghost = Vector2Add(bossCenter, Vector2Scale(back, f * boss.size.x * 0.45F));
            if (boss.isSlagmaw)
            {
                DrawCircleV(ghost, boss.size.x / 2 * (1.0F - f * 0.12F), Fade(boss.color, 0.22F - f * 0.04F));
            }
            else
            {
                drawBossHull(boss.shape, ghost, Vector2Scale(boss.size, 1.0F - f * 0.1F), Fade(boss.color, 0.22F - f * 0.04F), partDamage);
            }
        }
    }

    if (boss.state == BossState::WINDING_UP)
    {
        const float total = boss.windupTotal > 0 ? boss.windupTotal : bossWindupDuration(boss.attack);
        const float progress = std::clamp(1 - boss.stateTimer / total, 0.0F, 1.0F);
        const bool locked = isAimLockedAttack(boss.attack) && boss.stateTimer <= aimLockTime;
        drawChargeParticles(bossCenter, progress, boss.color, 100, 65);

        if (boss.isWreckwormHead && !boss.krakenSnakeVariant && boss.attack == BossAttack::Barrage)
        {
            // Spore Spit tell: a pulsing green ring round the flaring head.
            const float pulse = 0.5F + 0.5F * std::sin(static_cast<float>(GetTime()) * 24.0F);
            const float r = boss.size.x / 2;
            DrawRing(bossCenter, r * 1.15F, r * (1.25F + 0.1F * pulse), 0, 360, 48,
                     ColorLerp(Palette::RustbloomAccent, WHITE, 0.2F + 0.3F * pulse));
        }

        if (boss.attack == BossAttack::ShockwaveStomp)
        {
            drawDangerCircle(bossCenter, UpdateConstants::shockwaveStompRadius, progress, Palette::Accent);
        }

        // Beam and dash tells: a lane along the coming shot. It follows the aim, then freezes for the
        // last aimLockTime, where it pulses: step out of the lane to dodge.
        const bool beam = boss.attack == BossAttack::Beam || boss.attack == BossAttack::WormholeBeam;
        const bool dash = boss.attack == BossAttack::ChargeDash || boss.attack == BossAttack::DashRush;
        if (beam || dash)
        {
            const Vector2 origin = boss.attack == BossAttack::WormholeBeam && Vector2LengthSqr(boss.wormholeBeamOrigin) > 0
                                       ? boss.wormholeBeamOrigin
                                       : bossCenter;
            const Vector2 dir = Vector2Normalize(Vector2Subtract(boss.targetPosition, origin));
            const float length = beam ? 2000.0F
                                      : chargeDashSpeed * chargeDashDuration *
                                            (boss.isBeltbreakerPlate ? beltbreakerPlateAttackScale : 1.0F);
            const float half = beam ? 10.0F + run.player.radius : boss.size.x / 2;
            const Vector2 end = Vector2Add(origin, Vector2Scale(dir, length));
            if (boss.beamRelays > 0)
            {
                for (const auto& [from, to] : bossBeamSegments(run, boss, bossCenter))
                {
                    drawDangerLane(from, to, half, progress, locked, Palette::Accent);
                }
            }
            else
            {
                drawDangerLane(origin, end, half, progress, locked, Palette::Accent);
            }
            if (beam) // energy gathering where the beam will leave
            {
                drawBeamCharge(origin, 22.0F, progress, locked ? 1.0F : 0.0F,
                               boss.attack == BossAttack::WormholeBeam ? Palette::Shield : Palette::Accent);
            }
            if (boss.attack == BossAttack::WormholeBeam) // the portal opening
            {
                DrawCircleV(origin, 10.0F + 8.0F * progress, Fade(Palette::Shield, 0.2F + 0.4F * progress));
            }
        }
    }

    if (boss.state == BossState::SHOOTING && boss.attack == BossAttack::Beam)
    {
        for (const auto& [segStart, segEnd] : bossBeamSegments(run, boss, bossCenter))
        {
            float beamLength = Vector2Distance(segStart, segEnd);
            for (const auto& a : run.asteroids)
            {
                if (CheckCollisionCircleLine(a.position, a.radius, segStart, segEnd))
                {
                    if (const float dist = Vector2Distance(segStart, a.position) - a.radius;
                        dist < beamLength)
                    {
                        beamLength = dist;
                    }
                }
            }

            const Vector2 segDir = Vector2Normalize(Vector2Subtract(segEnd, segStart));
            const float rotation = std::atan2(segDir.y, segDir.x) * RAD2DEG;
            const Rectangle beamRec{
                .x = segStart.x, .y = segStart.y, .width = beamLength, .height = 20};
            const Vector2 beamOrigin{.x = 0, .y = beamRec.height / 2};

            (void)beamRec;
            (void)beamOrigin;
            (void)rotation;
            drawBeam(segStart, Vector2Add(segStart, Vector2Scale(segDir, beamLength)), 20.0F, -1.0F, Palette::Accent);
        }
    }

    if (boss.isKraken && boss.beamRelays > 0) // over the beam: the arm tips passing it on, open to the shield
    {
        for (size_t s = 0; s < boss.tentaclePhase.size(); s++)
        {
            if (boss.tentaclePhase.at(s) == krakenRelayPhase)
            {
                const Vector2 tip = boss.ropePos.at(s).back();
                DrawCircleV(tip, 9.0F, Palette::ElementFreeze);
                plateRing(tip, 26.0F, 33.0F, 3, static_cast<float>(GetTime()) * 160.0F, 40.0F, Palette::Crit);
            }
        }
    }

    if (boss.state == BossState::SHOOTING && boss.attack == BossAttack::Slam)
    {
        const float progress =
            std::clamp(1 - boss.stateTimer / UpdateConstants::slamDuration, 0.0F, 1.0F);
        drawDangerWave(bossCenter, bossConstants::maxSlamRadius * progress, 1.0F - progress * 0.5F, Palette::Accent);
    }

    if (boss.state == BossState::SHOOTING && boss.attack == BossAttack::WormholeBeam)
    {
        const Vector2 direction =
            Vector2Normalize(Vector2Subtract(boss.targetPosition, boss.wormholeBeamOrigin));
        const float rotation = std::atan2(direction.y, direction.x) * RAD2DEG;

        const Rectangle beamRec{.x = boss.wormholeBeamOrigin.x,
                                .y = boss.wormholeBeamOrigin.y,
                                .width = 2000,
                                .height = 20};
        const Vector2 beamOrigin{.x = 0, .y = beamRec.height / 2};
        (void)beamRec;
        (void)beamOrigin;
        (void)rotation;
        drawBeam(boss.wormholeBeamOrigin, Vector2Add(boss.wormholeBeamOrigin, Vector2Scale(direction, 2000.0F)), 20.0F, -1.0F,
                 Palette::Shield);

        DrawCircleV(bossCenter, 14, Fade(Palette::Shield, 0.6F));
        DrawCircleV(boss.wormholeBeamOrigin, 18, Fade(Palette::Shield, 0.5F));
    }

    if (boss.state == BossState::SHOOTING && boss.attack == BossAttack::ShockwaveStomp)
    {
        const float progress =
            std::clamp(1 - boss.stateTimer / UpdateConstants::shockwaveStompDuration, 0.0F, 1.0F);
        // It hit the moment it left; this is only the blast dying away.
        DrawCircleV(bossCenter, UpdateConstants::shockwaveStompRadius, Fade(Palette::Accent, 0.45F * (1.0F - progress)));
    }

    if (boss.isBeltbreaker && boss.state == BossState::SHOOTING && boss.attack == BossAttack::GravityWell)
    {
        // Ring Crush: an amber arc behind each attached plate; missing plates leave gaps.
        const float radius = boss.size.x * 0.75F * boss.plateRadiusMult;
        const float slotWidth = 360.0F / static_cast<float>(boss.plateCount);
        for (const auto& plate : run.bosses)
        {
            if (plate.isBeltbreakerPlate && plate.plateOwnerId == boss.instanceId && plate.plateAttached &&
                plate.health > 0)
            {
                const float mid = boss.plateAngleDeg + static_cast<float>(plate.plateSlotIndex) * slotWidth;
                const float half = slotWidth * ringCrushArcFrac / 2;
                DrawRing(bossCenter, radius - 6, radius + 6, mid - half, mid + half, 24,
                         Fade(Palette::ShatteredBeltAccent, 0.7F));
            }
        }
    }

    if (!boss.isBeltbreaker && boss.state == BossState::SHOOTING && boss.attack == BossAttack::GravityWell)
    {
        DrawCircleV(bossCenter, 80, Fade(Palette::StructLight, 0.1F));
        for (int32_t i = 0; i < 7; i++) // chips drawn off the ship toward the boss: it is being pulled
        {
            const float u = std::fmod(static_cast<float>(GetTime()) * 0.9F + static_cast<float>(i) / 7.0F, 1.0F);
            DrawCircleV(Vector2Lerp(run.player.position, bossCenter, u * u), 3.0F, Fade(Palette::StructLight, 0.7F * u));
        }

        for (int i = 0; i < 6; i++)
        {
            const float angle = static_cast<float>(GetTime()) * 3 +
                                static_cast<float>(i) * (2 * std::numbers::pi_v<float> / 6);
            const float radius =
                80.0F -
                std::fmod(static_cast<float>(GetTime()) * 40 + static_cast<float>(i) * 13, 80.0F);
            const Vector2 pos = Vector2Add(
                bossCenter, Vector2{.x = std::cos(angle) * radius, .y = std::sin(angle) * radius});
            DrawCircleV(pos, 3, Palette::StructLight);
        }
    }

    if (boss.state == BossState::SHOOTING && boss.attack == BossAttack::ChargeDash)
    {
        const Vector2 trailDir = Vector2Normalize(boss.chargeVelocity);
        for (int i = 1; i <= 4; i++)
        {
            const Vector2 trailPos =
                Vector2Subtract(bossCenter, Vector2Scale(trailDir, static_cast<float>(i) * 18));
            DrawCircleV(trailPos, boss.size.x / 3.5F * (1 - static_cast<float>(i) * 0.15F),
                        Fade(Palette::Crit, 0.3F / static_cast<float>(i)));
        }
    }
}

void drawSporeProjectile(const BossProjectile& projectile)
{
    // Wreckworm Spore Spit: a ribbed hexagonal spore with a ring of spines and a pale nucleus.
    constexpr int32_t spineCount = 8;
    constexpr int32_t trailCount = 3;
    constexpr float spinDegPerSec = 90.0F;
    const Color accent = Palette::RustbloomAccent;
    const Color dark = ColorLerp(accent, Palette::Void, 0.55F);
    const Color pale = ColorLerp(accent, WHITE, 0.5F);
    const float r = projectile.radius * 1.4F;
    const float rot = static_cast<float>(GetTime()) * spinDegPerSec;

    const float speed = Vector2Length(projectile.velocity);
    const Vector2 tailDir =
        speed > 0 ? Vector2Scale(projectile.velocity, -1 / speed) : Vector2{.x = 0, .y = -1};
    for (int32_t i = trailCount; i >= 1; i--)
    {
        const float frac = static_cast<float>(i) / static_cast<float>(trailCount);
        const Vector2 puff =
            Vector2Add(projectile.position, Vector2Scale(tailDir, r * 1.8F * static_cast<float>(i)));
        DrawPoly(puff, 6, r * (0.8F - frac * 0.4F), rot, Fade(accent, 0.3F * (1 - frac * 0.7F)));
    }

    for (int32_t i = 0; i < spineCount; i++)
    {
        const float angle = (rot + static_cast<float>(i) * (360.0F / spineCount)) * DEG2RAD;
        const Vector2 dir{.x = std::cos(angle), .y = std::sin(angle)};
        const float len = i % 2 == 0 ? 1.9F : 1.55F;
        const Vector2 tip = Vector2Add(projectile.position, Vector2Scale(dir, r * len));
        DrawLineEx(Vector2Add(projectile.position, Vector2Scale(dir, r * 0.8F)), tip, 1.5F, dark);
        DrawCircleV(tip, r * 0.18F, pale);
    }

    DrawPoly(projectile.position, 6, r * 1.2F, rot, dark);
    DrawPoly(projectile.position, 6, r * 0.95F, rot + 30, accent);
    DrawPoly(projectile.position, 3, r * 0.45F, -rot, pale);
}

} // namespace DrawDetail
