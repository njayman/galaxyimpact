#pragma once

#include "raylib.h"
#include <cstdint>
#include <vector>

struct Game;
struct GameplayState;

namespace SpaceConstants
{
constexpr float LargeRadius = 32.0F;
constexpr float MediumRadius = 20.0F;
constexpr float SmallRadius = 12.0F;
constexpr int LargeScore = 10;
constexpr int MediumScore = 20;
constexpr int SmallScore = 30;
}

class Star
{
  public:
    Vector2 position;
    float radius;
};

class Particle
{
  public:
    Vector2 position;
    Vector2 velocity;
    float radius;
    float life;
    float maxLife;
    Color color;
};

class DamageNumber
{
  public:
    Vector2 position;
    int32_t amount;
    float timer;
    float maxTimer;
};

class GasCloud
{
  public:
    Vector2 position;
    float radius;
    Color color;
};

class BgParticle
{
  public:
    Vector2 position;
    Vector2 velocity;
    float radius;
    Color color;
};

class BlackHole
{
  public:
    Vector2 position{};
    float radius{};
    float influenceRadius{};
    bool active{};
    float timer{};
    bool isKrakenPortal = false;
};

class BlackHoleDustParticle
{
  public:
    float radiusFrac;
    float armPeakAngle;
    float jitter;
    float brightness;
    bool accelerating;
    float fixedSpeed;
    Color color;
};

enum class WormholeFacing : std::uint8_t
{
    East,
    South,
    West,
    North
};

auto wormholeFacingVector(WormholeFacing facing) -> Vector2;

class Wormhole
{
  public:
    Vector2 positionA;
    Vector2 positionB;
    WormholeFacing facingA;
    WormholeFacing facingB;
    float radius;
    bool active;
    float timer;
};

enum class AsteroidTier : std::uint8_t
{
    Large,
    Medium,
    Small
};

class Asteroid
{
  public:
    Vector2 position{};
    Vector2 velocity{};
    float radius{};
    AsteroidTier tier{};
    bool active{};

    bool inCluster = false;
    Vector2 clusterCenter{};
    float clusterOrbitRadius = 0;
    float clusterAngleDeg = 0;
    float clusterRotationSpeed = 0;

    bool isFluid = false;
    bool grinderOrbit = false; // Shattered Belt: caught by the black hole, orbiting it
};

const int maxAsteroid = 40;

auto asteroidRadius(AsteroidTier tier) -> float;
auto asteroidScore(AsteroidTier tier) -> int;

auto isSolarForgeCaveOpen(Vector2 worldPos) -> bool;
void setSolarForgeCaveWidthScale(float scale);
auto solarForgeCaveWidthScale() -> float;

auto rustbloomNearestPodCenter(Vector2 worldPos) -> Vector2;

void breakAsteroid(GameplayState& run, const Asteroid& asteroid);
