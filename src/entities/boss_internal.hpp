#pragma once

// Declarations shared by the files split out of src/entities/boss.cpp; not a public interface.

#include "update.hpp"
#include "progression.hpp"
#include "democonfig.hpp"
#include "entities/ship.hpp"
#include "raymath.h"
#include "update_constants.hpp"
#include <algorithm>
#include <cmath>
#include <array>
#include <cstddef>
#include <span>
#include <string_view>
#include <vector>

void hitByBanished(Game& game, int32_t base);
// The Banished's tentacle stage (boss_banished_tentacles.cpp).
void watchBanishedPrey(const GameplayState& run, Boss& boss, float deltaTime);
void recallBanishedTentacles(Boss& boss);
auto pickBanishedAttack(const GameplayState& run, const Boss& boss, int32_t active) -> int32_t;
auto startBanishedAttack(Game& game, Boss& boss, int32_t slot, int32_t kind) -> bool;
auto updateBanishedCage(Game& game, Boss& boss, float deltaTime) -> bool;
auto updateBanishedShapedAttack(Game& game, Boss& boss, int32_t slot, float deltaTime) -> bool;
void seedWreckwormTrail(Boss& head, Vector2 headCenter, Vector2 trailDir);
void beginWreckwormConstrict(Game& game, Boss& head);
void updateLavaMole(Game& game, Boss& boss, Vector2 bossCenter, float deltaTime);
void moleBreach(Game& game, Boss& boss, Vector2 at, float radius);
void slagmawErupt(Game& game, Boss& boss);
void shedPetals(Game& game, Boss& boss, Vector2 bossCenter);
void dropMagmaTrail(GameplayState& run, Boss& boss, Vector2 bossCenter, Vector2 step);
void endKrakenDraggedUnder(Game& game, Boss& kraken, bool clean);
auto wreckwormCoilSegmentDeg(const Boss& head, int32_t segmentIndex) -> float;

auto isGenericMovesetAttack(BossAttack attack) -> bool;
auto steerHeading(Vector2 heading, Vector2 desired, float maxTurn) -> Vector2;
auto bossQteStunned(const Boss& boss) -> bool;
void endRushQte(Game& game, Boss& boss, bool clean);
auto ringCrushDuration(const Boss& core) -> float;
void updateRingCrush(Game& game, Boss& core);
auto beltbreakerRushOffscreenDist(const Game& game) -> float;
auto isRushPlateOf(const Boss& plate, const Boss& core) -> bool;
void endBeltbreakerPlateRush(Game& game, Boss& core, bool clean);
void launchBeltbreakerRushAttack(Game& game, Boss& core, Boss& plate);
void resolveBeltbreakerRushHit(Game& game, Boss& plate);
void endWreckwormConstrict(Game& game, Boss& head, bool clean);
void launchWreckwormConstrictStrike(Game& game, Boss& head);
auto wreckwormDashRushOffDist(const Game& game) -> float;
auto wreckwormDashRushTravelDuration(const Game& game, int32_t segmentCount) -> float;
auto pointAlongWreckwormTrail(Vector2 headCenter, const std::vector<Vector2>& trail, float dist) -> Vector2;
void moveWreckwormSegmentToward(Boss& seg, Vector2 targetCenter, float speed, float deltaTime);
void beginSlagmawSwallowed(Game& game, Boss& slagmaw);
void endSlagmawSwallowed(Game& game, Boss& slagmaw, bool clean);
void throwSlagRing(GameplayState& run, Vector2 at, int32_t count);
auto findMagmaBlob(Vector2 near, float minDist, float maxDist) -> Vector2;
auto krakenStaggerDuration(int32_t encounter) -> float;
auto krakenTentacleSlotIdle(const Boss& boss, int32_t slot) -> bool;
auto krakenBodyCenter(const Boss& boss) -> Vector2;
void seedKrakenRope(Boss& boss, int32_t rope, Vector2 root, Vector2 dir, float length);
void stepKrakenRope(Boss& boss, int32_t rope, Vector2 root, Vector2 target, float length, float pull, float deltaTime);
auto krakenRopeHits(const Boss& boss, int32_t rope, Vector2 point, float radius) -> bool;
auto krakenLashRoot(const Boss& boss, int32_t slot) -> Vector2;
void staggerKrakenSlot(Boss& boss, int32_t slot);
void startKrakenArmAttack(Game& game, Boss& boss, int32_t slot, int32_t kind);
void updateKrakenSlot(Game& game, Boss& boss, int32_t slot, float deltaTime);
void releaseKrakenGrip(Boss& kraken);
void flingFromKrakenGrip(Game& game, Boss& kraken);
void beginKrakenDraggedUnder(Game& game, Boss& kraken);
auto krakenFeedRest(const Boss& kraken, float sign) -> Vector2;
void beginBanishedCoil(Boss& boss, Player& player, int32_t idx, Vector2 contactPoint);
void resolveBanishedCoil(Game& game, Boss& boss, int32_t idx);
void beginBanishedJuggled(Game& game, Boss& boss, int32_t slot);
void endBanishedJuggled(GameplayState& run, Boss& boss, bool clean);
// Beams passed on through mirrors, arms or portals (boss_beam_relay.cpp).
void flyMirrorPlate(Boss& plate, float deltaTime);
void updateBeltbreakerMirrors(Game& game, Boss& core);
void updateKrakenRelay(Game& game, Boss& boss);
// Hull signatures (boss_signatures.cpp). The run* functions return true when the pattern is over.
constexpr float bladeReachPad = 60;    // thrown blades turn back this far past the ship's spot
constexpr float bladeOutTime = 0.75F;  // seconds until a blade turns back
constexpr int32_t shedPlates = 3;
void throwReturningBlades(Game& game, Vector2 from, float angle, float reach, int32_t count, float fanDeg, bool plates);
auto canStartTetherSweep(GameplayState& run, const Boss& boss) -> bool;
auto livingPylons(const GameplayState& run, const Boss& boss) -> std::vector<Vector2>;
void placePylons(Game& game, Boss& boss);
auto runTetherSweep(Game& game, Boss& boss, float deltaTime, float timeMult) -> bool;
auto runPylons(Game& game, Boss& boss, Vector2 bossCenter, float timeMult) -> bool;
auto runPlateShed(Game& game, Boss& boss, Vector2 bossCenter, float timeMult) -> bool;
void updateFortressArmour(const GameplayState& run, Boss& boss, Vector2 bossCenter, float deltaTime);
auto signatureDamageMult(const GameplayState& run, Boss& boss) -> float;
void resolveTwinDeath(Game& game, Boss& boss);
auto updateDownedTwin(Game& game, Boss& boss, float deltaTime) -> bool;
void updateBossWindup(Game& game, float deltaTime, Boss& boss, Vector2 bossCenter);
void updateBossShooting(Game& game, float deltaTime, Boss& boss, Vector2 bossCenter, float rateMult);
