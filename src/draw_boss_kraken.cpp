#include "draw_internal.hpp"

namespace DrawDetail
{
void drawKrakenHurledEnemy(const BossProjectile& projectile)
{
    const float speed = Vector2Length(projectile.velocity);
    Vector2 tailDir{.x = 0, .y = -1};
    if (speed > 0)
    {
        tailDir = Vector2Scale(projectile.velocity, -1 / speed);
    }
    const Vector2 perp{.x = -tailDir.y, .y = tailDir.x};

    constexpr int32_t lineCount = 5;
    for (int32_t i = 0; i < lineCount; i++)
    {
        const float side = (i % 2 == 0) ? 1.0F : -1.0F;
        const float offset =
            std::floor(static_cast<float>(i + 1) / 2.0F) * projectile.radius * 0.55F;
        const Vector2 start = Vector2Add(projectile.position, Vector2Scale(perp, offset * side));
        const Vector2 end = Vector2Add(
            start, Vector2Scale(tailDir, projectile.radius * (2.5F + static_cast<float>(i))));
        DrawLineEx(start, end, 2.5F,
                   Fade(Palette::PunctumHaze, 0.5F - static_cast<float>(i) * 0.07F));
    }

    const float angle = std::atan2(-tailDir.y, -tailDir.x);
    drawKrakenGrabbedEnemy(projectile.position, projectile.visualEnemyKind, 1.0F, angle);
}

// The Kraken, facing the player: a mantle of four stacked hull chevrons trailing away, a ring
// collar round a hole for a head, and eight arms (plated limbs, see drawChain) fanned out ahead. `life` under 1
// slows and shortens the arms and puts the eye out (the drained Kraken of the outro). `signal`
// colours the eye and arm tips: the attack it is winding up.
void drawKrakenShape(Vector2 center, float radius, float seed, Color color, Vector2 facing, float life, Color signal)
{
    const auto t = static_cast<float>(GetTime());
    const int32_t luma = (color.r * 3 + color.g * 6 + color.b) / 10;
    const Color base = luma < 40 ? ColorLerp(color, Palette::StructMid, 0.55F) : color;
    const auto tone = [&](Color c)
    {
        c.a = color.a;
        return c;
    };
    const Color body = tone(ColorLerp(base, Palette::Void, 0.22F));
    const Color deep = tone(ColorLerp(base, Palette::Void, 0.58F));
    const Color part = tone(ColorLerp(base, WHITE, 0.25F));
    // The resting arms never hurt: dim, so the bright striking arms read against them.
    const Color arm = tone(ColorLerp(base, Palette::Void, 0.55F));
    const Color armDark = tone(ColorLerp(base, Palette::Void, 0.68F));

    const Vector2 f = Vector2Length(facing) > 0.001F ? Vector2Normalize(facing) : Vector2{.x = 0, .y = 1};
    const Vector2 side{.x = -f.y, .y = f.x};
    const float facingAngle = std::atan2(f.y, f.x);
    const auto at = [&](float along, float across)
    { return Vector2Add(center, Vector2Add(Vector2Scale(f, along * radius), Vector2Scale(side, across * radius))); };
    const Vector2 head = at(0.5F, 0);

    constexpr int32_t armPoints = 14;
    for (int32_t i = 0; i < 8; i++)
    {
        const auto fi = static_cast<float>(i);
        const float angle = facingAngle + (fi - 3.5F) * 0.5F + 0.2F * std::sin(t * 0.5F * life + fi * 1.3F + seed);
        const Vector2 dir{.x = std::cos(angle), .y = std::sin(angle)};
        const Vector2 perp{.x = -dir.y, .y = dir.x};
        const float length = radius * (5.2F + 1.0F * std::sin(t * 0.7F * life + fi * 2.1F)) * (0.55F + 0.45F * life);
        std::array<Vector2, armPoints> pts{};
        for (int32_t k = 0; k < armPoints; k++)
        {
            const float frac = static_cast<float>(k) / static_cast<float>(armPoints - 1);
            const float wave = (0.07F * std::sin(t * 1.5F * life - frac * 7.0F + fi * 1.7F + seed) +
                                0.16F * std::sin(t * 0.8F * life - frac * 2.6F + fi)) * length * frac;
            pts.at(static_cast<size_t>(k)) = Vector2Add(
                head, Vector2Add(Vector2Scale(dir, radius * 0.5F + length * frac), Vector2Scale(perp, wave)));
        }
        drawChain(pts, radius * 0.5F, radius * 0.12F, arm, armDark, life > 0.5F ? tone(signal) : BLANK);
    }

    // Mantle: four hull chevrons stacked back from the head, each smaller, pointing away.
    for (int32_t i = 3; i >= 0; i--)
    {
        const auto fi = static_cast<float>(i);
        const float along = 0.2F - fi * 0.55F;
        const float w = 1.0F - 0.2F * fi;
        const Color plate = (i % 2) != 0 ? deep : body;
        flatTriangle(at(along - w * 1.1F, 0), at(along, w), at(along, -w), plate);
        flatTriangle(at(along, w), at(along + w * 0.35F, 0), at(along, -w), plate);
    }
    // Head: a ring collar round a hole, the attack signal turning inside it.
    DrawCircleV(head, radius * 0.62F, deep);
    plateRing(head, radius * 0.5F, radius * 0.7F, 6, t * 16.0F * life, 12.0F, part);
    const float lit = std::clamp(life * 2.0F - 1.0F, 0.0F, 1.0F);
    plateRing(head, radius * 0.28F, radius * 0.4F, 3, t * -40.0F * life, 30.0F, tone(ColorLerp(deep, signal, lit)));
    DrawCircleV(head, radius * 0.24F, tone(Palette::Void));
}

void drawBendyTentacle(Vector2 anchor, Vector2 tip, Vector2 bodyCenter, float bodyRadius,
                       float seed, float thicknessScale, float waveScale, bool calm, Color color,
                       Color tipColor)
{
    const float length = Vector2Distance(anchor, tip);
    if (length < 4.0F)
    {
        return;
    }

    Vector2 mid = Vector2Lerp(anchor, tip, 0.5F);
    const float midDist = Vector2Distance(mid, bodyCenter);
    const float minMidDist = bodyRadius * 1.25F;
    if (midDist < minMidDist)
    {
        const Vector2 outDir = midDist > 0.01F
                                   ? Vector2Scale(Vector2Subtract(mid, bodyCenter), 1.0F / midDist)
                                   : Vector2{.x = 0, .y = -1};
        mid = Vector2Add(bodyCenter, Vector2Scale(outDir, minMidDist));
    }

    const auto bezier = [&](float tt) -> Vector2
    {
        const float u = 1.0F - tt;
        return Vector2Add(Vector2Add(Vector2Scale(anchor, u * u), Vector2Scale(mid, 2.0F * u * tt)),
                          Vector2Scale(tip, tt * tt));
    };

    const auto t = static_cast<float>(GetTime());
    const Vector2 overallDir = Vector2Scale(Vector2Subtract(tip, anchor), 1.0F / length);
    const Vector2 perp{.x = -overallDir.y, .y = overallDir.x};
    constexpr int32_t segments = 12;
    std::array<Vector2, segments + 1> pts{};
    pts.front() = anchor;
    for (int32_t i = 1; i <= segments; i++)
    {
        const float frac = static_cast<float>(i) / static_cast<float>(segments);
        const float wave =
            std::sin(t * 5.0F + frac * 7.0F + seed) * waveScale * frac * (calm ? 0.35F : 1.0F);
        pts.at(static_cast<size_t>(i)) = Vector2Add(bezier(frac), Vector2Scale(perp, wave));
    }
    drawChain(pts, 30.0F * thicknessScale, 9.0F * thicknessScale, color, ColorLerp(color, Palette::Void, 0.45F), tipColor);
}

void drawKrakenStaggeredTentacle(const Boss& boss, int32_t slot)
{
    const Vector2 bodyCenter{.x = boss.position.x + boss.size.x / 2,
                             .y = boss.position.y + boss.size.y / 2};
    const Vector2 gate = krakenPodPosition(boss, slot % 4);
    const Vector2 tip = boss.tentacleStaggerPos.at(static_cast<size_t>(slot));
    const auto t = static_cast<float>(GetTime());
    const float flash = 0.5F + 0.5F * std::sin(t * 10.0F);
    const Color hangColor = ColorLerp(Palette::Crit, WHITE, flash * 0.4F);
    drawBendyTentacle(gate, tip, bodyCenter, boss.size.x / 2,
                      static_cast<float>(boss.instanceId) + 7.0F, krakenTentacleThickness, 34.0F, true,
                      hangColor, hangColor);
    plateRing(tip, krakenTentacleHitRadius - 4.0F, krakenTentacleHitRadius, 3, t * 120.0F, 40.0F,
              Fade(Palette::Crit, 0.5F + flash * 0.3F));
}

void drawKrakenPortal(Vector2 portal, float t, float open)
{
    drawTearPortal(portal, krakenTentaclePortalRadius * (0.85F + 0.15F * std::sin(t * 6.0F)), open);
}

// A rope arm: a chain of plates, thick at the root, small at the tip.
void drawKrakenRope(const std::array<Vector2, Boss::krakenRopePoints>& pts, float rootWidth, float tipWidth, float alpha)
{
    drawChain(pts, (rootWidth + 2.0F) * 1.6F, tipWidth * 1.6F, Fade(ColorLerp(Palette::PunctumHaze, WHITE, 0.3F), alpha),
              Fade(ColorLerp(Palette::PunctumHaze, Palette::Void, 0.25F), alpha));
}

// Feeding Strike (the tell, the shot and the reel-in) and the grip of Dragged Under.
void drawKrakenSnatch(const Boss& boss)
{
    const auto t = static_cast<float>(GetTime());
    if (boss.gripping)
    {
        if (!boss.gripFromMouth)
        {
            drawKrakenPortal(boss.gripRoot, t);
        }
        drawKrakenRope(boss.ropePos.at(4), 7.0F, 4.0F, 1.0F);
        const Vector2 c = boss.snatchPos;
        for (int32_t k = 0; k < 2; k++)
        {
            // Two coils wound round the ship, turning against each other.
            const float spin = t * (k == 0 ? 220.0F : -160.0F);
            const float radius = 20.0F + static_cast<float>(k) * 6.0F;
            DrawRing(c, radius - 4.0F, radius, spin, spin + 230.0F, 24, Fade(Palette::PunctumHaze, 0.85F));
        }
        const float seed = std::floor(t * 14.0F);
        Vector2 prev = Vector2Add(c, Vector2{.x = 26.0F, .y = 0});
        for (int32_t k = 1; k <= 6; k++)
        {
            const float a = static_cast<float>(k) * 60.0F * DEG2RAD;
            const float jitter = 22.0F + 8.0F * hashNoise(seed + static_cast<float>(k));
            const Vector2 next = Vector2Add(c, Vector2{.x = std::cos(a) * jitter, .y = std::sin(a) * jitter});
            DrawLineEx(prev, next, 1.5F, Fade(Palette::ElementFreeze, 0.8F));
            prev = next;
        }
        return;
    }
    if (boss.snatchPhase == 0)
    {
        return;
    }
    if (boss.snatchPhase == 1)
    {
        // The tell: the path to where the clubs will land and the catch area, both filling.
        const float progress = 1.0F - std::clamp(boss.snatchStateTimer / krakenFeedTell, 0.0F, 1.0F);
        drawDangerLane(boss.krakenMouth, boss.feedAim, 6.0F, progress, false, Palette::Accent);
        drawDangerCircle(boss.feedAim, krakenFeedCatchRadius, progress, Palette::Accent);
    }
    for (int32_t k = 0; k < 2; k++)
    {
        const auto& rope = boss.ropePos.at(static_cast<size_t>(k) + 4);
        drawKrakenRope(rope, 6.0F, 3.0F, 1.0F);
        const float glow = boss.snatchPhase == 1 ? 0.5F + 0.5F * std::sin(t * 24.0F) : 0.6F;
        DrawCircleV(rope.back(), 10.0F, ColorLerp(Palette::PunctumHaze, Palette::Void, 0.55F)); // the club
        DrawCircleV(rope.back(), 5.0F, Fade(Palette::ElementFreeze, glow));
    }
}

void drawKrakenTentacle(const Boss& boss, int32_t slot)
{
    const auto s = static_cast<size_t>(slot);
    const auto t = static_cast<float>(GetTime());
    const int32_t phase = boss.tentaclePhase.at(s);
    const int32_t kind = boss.tentacleKind.at(s);
    const float timer = boss.tentacleStateTimer.at(s);

    if (kind == 2)
    {
        // Spear Rake: lanes fan out from the face, then the spears snap out in turn.
        const int32_t count = boss.rakeCount.at(s);
        const Vector2 mouth = boss.krakenMouth;
        if (phase == 1)
        {
            const float progress = 1.0F - std::clamp(timer / krakenRakeTell, 0.0F, 1.0F);
            for (int32_t spear = 0; spear < count; spear++)
            {
                const Vector2 dir = krakenRakeDir(boss, slot, spear);
                drawDangerLane(mouth, Vector2Add(mouth, Vector2Scale(dir, krakenTentacleReach)), krakenTentacleLineHalfWidth,
                               progress, false, Palette::Accent);
            }
            return;
        }
        const float elapsed = phase == 2 ? krakenRakeStrikeDuration(boss, slot) - timer : 0.0F;
        const float shrink = phase == 4 ? std::clamp(timer / krakenTentacleStaggerRetreatDuration, 0.0F, 1.0F) : 1.0F;
        for (int32_t spear = 0; spear < count; spear++)
        {
            const Vector2 dir = krakenRakeDir(boss, slot, spear);
            const float extent = (phase == 2 ? krakenRakeExtent(boss, slot, spear, elapsed) : krakenTentacleReach) * shrink;
            if (extent < 2.0F)
            {
                continue;
            }
            const Vector2 side{.x = -dir.y, .y = dir.x};
            const float jitter = phase == 4 ? std::sin(t * 60.0F + static_cast<float>(spear)) * 4.0F : 0.0F;
            std::array<Vector2, Boss::krakenRopePoints> pts{};
            for (size_t i = 0; i < pts.size(); i++)
            {
                const float f = static_cast<float>(i) / static_cast<float>(pts.size() - 1);
                pts.at(i) = Vector2Add(Vector2Add(mouth, Vector2Scale(dir, extent * f)), Vector2Scale(side, jitter * f));
            }
            drawKrakenRope(pts, 8.0F, 2.0F, 1.0F);
            DrawLineEx(Vector2Add(mouth, Vector2Scale(dir, extent * 0.2F)), pts.back(), 1.0F, Fade(Palette::ElementFreeze, 0.6F));
        }
        return;
    }

    // Arm Lash and Portal Lash.
    const Vector2 root = kind == 1 ? boss.tentaclePortalPos.at(s) : boss.krakenMouth;
    if (kind == 1)
    {
        float open = 1.0F;
        if (phase == 1)
        {
            open = std::clamp((krakenArmTell + krakenPortalOpen - timer) / krakenPortalOpen, 0.0F, 1.0F);
        }
        else if (phase == 3 || phase == 4)
        {
            open = std::clamp(timer / (phase == 3 ? krakenArmRecover : krakenTentacleStaggerRetreatDuration) * 1.5F, 0.0F, 1.0F);
        }
        drawKrakenPortal(root, t, open);
        if (phase == 1 && timer > krakenArmTell)
        {
            return; // the portal is still opening
        }
    }
    const auto& rope = boss.ropePos.at(s);
    if (phase == 1)
    {
        // The tell: the area the whip will sweep, filling the way it will go, and a cyan pulse running down the arm.
        const float progress = 1.0F - std::clamp(timer / krakenArmTell, 0.0F, 1.0F);
        const float from = krakenLashAngle(boss, slot, 0.0F) * RAD2DEG;
        const float to = krakenLashAngle(boss, slot, 1.0F) * RAD2DEG;
        DrawCircleSector(root, krakenTentacleReach, from, to, 40, Fade(Palette::Accent, 0.1F));
        DrawCircleSector(root, krakenTentacleReach, from, Lerp(from, to, progress), 40, Fade(Palette::Accent, 0.16F));
        drawKrakenRope(rope, 8.0F, 3.0F, 1.0F);
        const auto at = static_cast<size_t>(progress * static_cast<float>(rope.size() - 1));
        DrawCircleV(rope.at(at), 5.0F, Fade(Palette::ElementFreeze, 0.9F));
        return;
    }
    drawKrakenRope(rope, 8.0F, 3.0F, 1.0F);
    if (phase == 2)
    {
        // The crack: a pale streak where the tip just passed.
        const auto& old = boss.ropeOld.at(s);
        for (size_t i = rope.size() / 2; i < rope.size(); i++)
        {
            DrawLineEx(old.at(i), rope.at(i), 2.0F, Fade(WHITE, 0.5F * static_cast<float>(i) / static_cast<float>(rope.size())));
        }
    }
}

void drawKrakenGrabbedEnemy(Vector2 pos, int32_t kindIndex, float scale, float facingAngle)
{
    if (kindIndex < 0 || scale <= 0.01F)
    {
        return;
    }
    const auto& kind = enemyKinds.at(static_cast<size_t>(kindIndex));
    const float radius = std::clamp(kind.radius, 8.0F, 24.0F) * scale;
    DrawCircleV(pos, radius * 1.15F, Fade(Palette::Void, 0.5F));
    DrawPoly(pos, 3, radius, facingAngle * RAD2DEG - 90.0F, Fade(kind.color, 0.95F));
    DrawCircleV(pos, radius * 0.3F, Fade(WHITE, 0.6F));
}

void drawKrakenLimb(const Boss& boss, int32_t slot)
{
    const int32_t pod = boss.limbPod.at(slot);
    if (pod < 0)
    {
        return;
    }

    const Vector2 center{.x = boss.position.x + boss.size.x / 2,
                         .y = boss.position.y + boss.size.y / 2};
    const float bodyRadius = boss.size.x / 2;
    const auto seed = static_cast<float>(boss.instanceId);
    const float podAngle = static_cast<float>(pod) * 90.0F * DEG2RAD + seed;
    const Vector2 podPos =
        Vector2Add(center, Vector2{.x = std::cos(podAngle) * boss.size.x / 2 * 0.78F,
                                   .y = std::sin(podAngle) * boss.size.y / 2 * 0.78F});

    Vector2 tip = podPos;
    float openProgress = 1.0F;
    bool grabbing = false;
    float grabbedEnemyScale = 0.0F;
    if (boss.limbPhase.at(slot) == 1)
    {
        openProgress = std::clamp(1.0F - boss.limbTimer.at(slot) / krakenLimbOpenDuration, 0.0F, 1.0F);
        tip = Vector2Lerp(podPos, boss.limbGrabTarget.at(slot), openProgress);
    }
    else if (boss.limbPhase.at(slot) == 2)
    {
        if (boss.limbThrowPhase.at(slot) == 1)
        {
            grabbing = true;
            grabbedEnemyScale = 1.0F;
            const float progress =
                1.0F -
                std::clamp(boss.limbThrowTimer.at(slot) / krakenLimbLeanBackDuration, 0.0F, 1.0F);
            const Vector2 leanBackTarget = Vector2Add(
                podPos, Vector2Scale(Vector2Subtract(podPos, boss.limbGrabTarget.at(slot)),
                                     krakenLimbNearReach /
                                         std::max(1.0F, Vector2Distance(
                                                            podPos, boss.limbGrabTarget.at(slot)))));
            tip = Vector2Lerp(boss.limbPortalPos.at(slot), leanBackTarget, progress);
        }
        else if (boss.limbThrowPhase.at(slot) == 2)
        {
            grabbing = true;
            grabbedEnemyScale = 1.0F;
            const float progress =
                1.0F - std::clamp(boss.limbThrowTimer.at(slot) / krakenLimbThrowDuration, 0.0F, 1.0F);
            const Vector2 leanBackTarget = Vector2Add(
                podPos, Vector2Scale(Vector2Subtract(podPos, boss.limbGrabTarget.at(slot)),
                                     krakenLimbNearReach /
                                         std::max(1.0F, Vector2Distance(
                                                            podPos, boss.limbGrabTarget.at(slot)))));
            tip = Vector2Lerp(leanBackTarget, boss.limbGrabTarget.at(slot), progress);
        }
        else if (boss.limbGrabAnimTimer.at(slot) > 0)
        {
            grabbing = true;
            tip = boss.limbPortalPos.at(slot);
            const float elapsed = krakenLimbGrabAnimDuration - boss.limbGrabAnimTimer.at(slot);
            if (elapsed < krakenLimbGrabAnimDuration / 3.0F)
            {
                tip = Vector2Lerp(
                    podPos, boss.limbPortalPos.at(slot),
                    std::clamp(elapsed / (krakenLimbGrabAnimDuration / 3.0F), 0.0F, 1.0F));
            }
            else if (elapsed < krakenLimbGrabAnimDuration * 2.0F / 3.0F)
            {
                grabbedEnemyScale = 0.0F;
            }
            else
            {
                grabbedEnemyScale =
                    std::clamp((elapsed - krakenLimbGrabAnimDuration * 2.0F / 3.0F) /
                                   (krakenLimbGrabAnimDuration / 3.0F),
                               0.0F, 1.0F);
            }
        }
        else
        {
            tip = boss.limbGrabTarget.at(slot);
        }
    }
    else if (boss.limbPhase.at(slot) == 3)
    {
        openProgress = std::clamp(boss.limbTimer.at(slot) / krakenLimbRetreatDuration, 0.0F, 1.0F);
        tip = Vector2Lerp(podPos, boss.limbGrabTarget.at(slot), openProgress);
    }
    else
    {
        return;
    }

    const float pulse = 0.6F + 0.4F * std::sin(static_cast<float>(GetTime()) * 3.0F + seed);
    const float podRadius = boss.size.x / 2 * 0.15F * krakenLimbSizeMult * (0.7F + 0.3F * openProgress);
    DrawCircleV(podPos, podRadius, ColorLerp(Palette::PunctumHaze, Palette::Void, 0.7F));
    plateRing(podPos, podRadius * 0.55F, podRadius * 0.8F, 3, static_cast<float>(GetTime()) * 90.0F, 30.0F,
              Fade(Palette::ElementFreeze, 0.4F + 0.3F * pulse));

    const float length = Vector2Distance(podPos, tip);
    if (length < 4.0F)
    {
        return;
    }

    if (grabbing && boss.limbThrowPhase.at(slot) == 0)
    {
        const float grabPulse = 0.7F + 0.3F * std::sin(static_cast<float>(GetTime()) * 10.0F);
        drawTearPortal(tip, 16.0F * krakenLimbSizeMult * grabPulse, 1.0F);
    }

    drawBendyTentacle(podPos, tip, center, bodyRadius, seed, krakenTentacleThickness, 24.0F, grabbing,
                      ColorLerp(Palette::PunctumHaze, Palette::Void, 0.3F), Palette::Crit);

    if (grabbedEnemyScale > 0.0F)
    {
        const Vector2 overallDir = Vector2Scale(Vector2Subtract(tip, podPos), 1.0F / length);
        drawKrakenGrabbedEnemy(tip, boss.limbGrabbedKind.at(slot), grabbedEnemyScale,
                               std::atan2(overallDir.y, overallDir.x));
    }
}

} // namespace DrawDetail
