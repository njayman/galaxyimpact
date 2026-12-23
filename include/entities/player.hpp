#pragma once

#include "entities/item.hpp"
#include "raylib.h"
#include "raymath.h"
#include <algorithm>
#include <array>
#include <cstdint>

class Player
{
  public:
    Vector2 position{};

    Vector2 velocity{};
    float radius{};
    Color color{};
    float speed{};
    float health{};
    float maxHealth{};
    bool shieldActive{};
    float shieldTimer{};
    float shieldCooldownTimer{};
    float immunityTimer{};
    float blackHoleCoreTimer{}; // build-up toward destruction, 0 to 1 (seconds in the field, weighted by pull)
    float blackHolePull{};      // 0 outside the gravity field, 1 at the core: drives the visual pull
    float boundaryWallTimer = 0;
    float bossBodyTimer{};
    float slowTimer{};
    int charges{};
    float chargeRegenTimer{};
    bool dashing{};
    float dashTimer{};
    Vector2 dashVelocity{};
    int shieldStacks{};
    float nerve{};
    bool nerveCharging{};
    float nerveChargeTimer{};
    float nerveChargeFeedTimer{};
    std::array<float, static_cast<size_t>(ElementType::Count)> elementalBuffTimer{};
    float regenTimer{};
    float regenRate{};
    float overchargeTimer{};

    bool secondWindReady{};

    float overdriveTimer{};

    float blindTimer = 0;  // Danger pickup: view shrunk to a circle
    float frenzyTimer = 0; // Danger pickup: enemies sped up

    float burnDps = 0;
    float burnDamageAccum = 0;
    float burnRefreshTimer = 0;

    bool grabbed = false;
    int32_t grabbingTentacle = -1;

    bool launched = false;
    Vector2 launchVelocity{};
    int32_t launchRound = 0;
    int32_t launchTargetTentacle = -1;

    bool comboActive = false;
    bool comboRefundEligible = false;
    bool invulnerable = false;
    float lastDashClickTime = -100.0F;
    float lastShieldClickTime = -100.0F;

    bool shieldDashing = false;
    bool shieldDashKill = false;
    float dashBlastTimer = 0; // next delayed-blast marker while dashing
    int32_t dashBlastCount = 0; // markers dropped this dash
    float shieldDashGraceTimer = 0;
};

class Bullet
{
  public:
    Vector2 position{};
    Vector2 velocity{};
    float radius{};
    Color color{};
    bool active{};
    int damage{};
    int pierceRemaining = 0;
    int ricochetRemaining = 0;
    uint32_t ricochetLastHit = 0; // Enemy::id bounced off last; never re-hit in a row
    uint32_t ricochetTarget = 0;  // Enemy::id it is bouncing to; the shot steers after it until it hits
    bool ricochetOffBoss = false; // already hit a boss: flies clear of it
    float bouncePop = 0;          // seconds left of the swell drawn on a bounce
    float splashRadius = 0;
    DamageSource source = DamageSource::Forward;
    bool ricochetThenPhase = false;
    bool phasing = false;
    float phaseClock = 0; // time banked toward the next phasing hit
    // > 0: a laser bolt, a streak this long trailing behind position.
    float streak = 0;
    float halfWidth = 0;
    // Distance flown since leaving the nose (accumulated, so a wormhole jump doesn't count);
    // the bolt grows out of the nose by this much instead of appearing through the hull.
    float traveled = 0;
    // Laser bolts phase through enemies, hitting each once; bouncing shots note theirs here too.
    // ponytail: fixed ring of 64, plenty for a bolt crossing a crowd (it overlaps an enemy for a few frames).
    std::array<uint32_t, 64> phasedThrough{};
    uint8_t phasedCount = 0;
    bool evolved = false; // from an evolved weapon: its colour and a sharper shape
};

// A laser bolt as a segment, shared by hit-testing and drawing so they can't drift.
struct LaserShape
{
    std::array<Vector2, 2> points{};
    int count = 2;
};

inline auto laserShape(const Bullet& b) -> LaserShape
{
    // Grows out of the nose instead of appearing full-length through the hull.
    const Vector2 fwd = Vector2Normalize(b.velocity);
    return LaserShape{.points = {Vector2Subtract(b.position, Vector2Scale(fwd, std::min(b.streak, b.traveled))),
                                 b.position}};
}

class FollowerDrone
{
  public:
    Vector2 position;
    float attackTimer;
    float shotTimer;
};

class LaserDrone
{
  public:
    Vector2 position;
    float attackTimer;
    float beamFlashTimer;
    Vector2 beamTarget;
};

class Turret
{
  public:
    Vector2 position;
    float life;
    float fireTimer;
};

class ChainLightningBolt
{
  public:
    Vector2 from;
    Vector2 to;
    float timer;
};

class Mine
{
  public:
    Vector2 position;
    Vector2 velocity;
    float fuse;
    float radius;
    int damage;
    bool active;
    bool evolved;
};

class OrbitBladeProjectile
{
  public:
    Vector2 position{};
    Vector2 velocity{};
    float radius{};
    int damage{};
    bool active{};
    bool evolved = false;
};

class NerveSpiralProjectile
{
  public:
    Vector2 origin{};
    Vector2 direction{};
    float age{};
    float speed{};
    float life{};
    float spinRadius{};
    int32_t bladeCount{};
    int32_t damagePerBlade{};
    bool active{};
    bool evolved = false;
};
