#pragma once

#include "palette.hpp"
#include "raylib.h"
#include <array>
#include <cstdint>
#include <string_view>
#include <vector>

namespace bossConstants
{
constexpr float maxSlamRadius = 1000;
}

enum class BossShape : std::uint8_t
{
    Saucer,
    SpikedRing,
    TwinDome,
    Crystal,
    HexPlated,

    Segment
};

enum class BossState : std::uint8_t
{
    IDLE,
    WINDING_UP,
    SHOOTING
};

enum class BossAttack : std::uint8_t
{
    Beam,
    Spread,
    Slam,
    WormholeBeam,
    ChargeDash,
    SummonAdds,
    ShockwaveStomp,
    Barrage,
    GravityWell,
    HomingBarrage,

    PlateHurl,

    BurrowCharge,

    CoilClamp,

    MeteorHell,

    MeteorSwarm,

    DashRush,
    CloudBreath,
    TailWrap,

    Devour,

    Count
};

constexpr int bossAttackCount = static_cast<int>(BossAttack::Count);

constexpr std::array<std::string_view, bossAttackCount> bossAttackNames{
    "Beam",          "Spread",         "Slam",       "WormholeBeam", "ChargeDash",
    "SummonAdds",    "ShockwaveStomp", "Barrage",    "GravityWell",  "HomingBarrage",
    "PlateHurl",     "BurrowCharge",   "CoilClamp",  "MeteorHell",   "MeteorSwarm",
    "DashRush",      "CloudBreath",    "TailWrap",   "Devour"};

// M12 adaptive director (generic bosses only): the boss mixes these at runtime, weighted toward
// whatever counters the player's current habit. See src/entities/boss_director.cpp.
enum class BossPattern : std::uint8_t
{
    HoverShoot,
    DashChain,
    Ambush,
    Pressure,
    Zone,
    Feint,

    StrafeRun, // Saucer "Hunter" signature
    BladeToss, // SpikedRing "Grinder" signature
    BladeCage, // SpikedRing "Grinder", phase 2+
    TetherSweep, // TwinDome "Pair" signature
    Pylons,      // Crystal "Prism" signature
    PlateShed,   // HexPlated "Fortress", phase 2+ (its armour is always on)

    Count
};

constexpr int bossPatternCount = static_cast<int>(BossPattern::Count);

constexpr std::array<std::string_view, bossPatternCount> bossPatternNames{
    "HoverShoot", "DashChain", "Ambush", "Pressure", "Zone", "Feint", "StrafeRun",
    "BladeToss",  "BladeCage", "TetherSweep", "Pylons", "PlateShed"};

enum class Tactic : std::uint8_t
{
    Kite,
    Circle,
    Camp,
    DashSpam,
    Turtle,

    Count
};

constexpr int tacticCount = static_cast<int>(Tactic::Count);

constexpr std::array<std::string_view, tacticCount> tacticNames{"Kite", "Circle", "Camp",
                                                                "DashSpam", "Turtle"};

// Rolling score (0..1, ~8s window) of what the player keeps doing against the nearest director
// boss. Shared by all bosses, since they all face the same player.
struct TacticTracker
{
    std::array<float, tacticCount> score{};
    float angularEma = 0;
    float prevAngle = 0;
    Vector2 prevPosition{};
    Vector2 playerVelocity{};
    bool prevDashing = false;
    bool primed = false;
};

class Boss // NOLINT(clang-analyzer-optin.performance.Padding): fields grouped by topic; reordering only saves bytes
{
  public:
    Vector2 position;
    Vector2 size;
    Color color;
    Color baseColor;
    int health;
    int maxHealth;
    BossState state;
    BossAttack attack;
    std::vector<BossAttack> moveset;
    float attackTimer;
    float stateTimer;
    Vector2 targetPosition;
    bool slamHit;
    bool beamShieldLatched;
    Vector2 wormholeBeamOrigin;
    Vector2 chargeVelocity;
    float barrageTimer;
    int spreadWindupShots;
    bool hitByDash;
    bool dashHitPlayer = false;
    bool isMega;
    bool isSwarm;
    bool isSurprise = false; // a surprise swarm: fights to the normal boss music, not the swarm layer
    float strafePhase;
    float hitFlashTimer;
    BossShape shape;
    int32_t typeIndex = -1;
    bool orbitContact;
    float orbitDamageAccum;
    bool beamContact;
    float beamDamageAccum;

    float recoveryTimer{};

    float meleeStompTimer{};

    bool isFinalBoss = false;

    bool isBeltbreaker = false;
    int32_t plateCount = 0;
    float plateAngleDeg = 0;
    float plateRadiusMult = 1.0F; // Ring Crush contracts and flings the plate ring
    float plateRotationSpeed = 0;
    bool beltbreakerShielded = false;
    float beltbreakerShieldTimer = 0;
    float shieldGenProgress = 0;
    bool beltbreakerReturnTriggered = false;

    int32_t instanceId = -1;

    float harassTimer = 0;

    bool isBeltbreakerPlate = false;
    int32_t plateOwnerId = -1;
    int32_t plateSlotIndex = 0;
    bool plateAttached = true;
    bool plateReturning = false;
    float plateRegenSteps = 0; // fractional regen steps owed (see fixedSteps)
    // Plate rush: 0 normal, 1 bursting out, 2 parked off-screen, 3 incoming (prompted),
    // 4 missed - live dash, 5 answered - flying back off-screen.
    int32_t plateRushPhase = 0;
    float plateRushDelay = 0;
    Vector2 plateRushPromptDirection{}; // plate's travel direction while incoming

    float plateExcursionTimer = 0;
    bool mirror = false; // out by the ship, bending the core's beam
    Vector2 mirrorAt{};

    bool isWreckwormHead = false;
    int32_t segmentCount = 0;

    float wreckwormSpeedMult = 1.0F;

    std::vector<Vector2> wreckwormTrail;
    float wreckwormStretch = 1.0F; // segment: its link length (fraction of the spacing); head: its recent speed
    bool wreckwormRepositioning = false;
    bool wreckwormDetached = false;
    bool wreckwormFreed = false; // head dead: this segment fights on alone (see freeWreckwormSegment)
    Vector2 wreckwormPrevPosition{};
    Vector2 wreckwormVelocity{};

    std::vector<float> moltThresholds;

    float coilClampGapDeg = 0;
    // Constrict QTE: strikes still to pose, the striking (or last) segment, -1 none, and how far
    // along its lunge is.
    int32_t constrictStrikesLeft = 0;
    int32_t constrictLungeSegment = -1;
    float constrictLungeFrac = 0;
    uint64_t constrictStruckMask = 0; // segments that already struck this Constrict
    float wreckwormPunishTimer = 0; // Punish Window after a clean Constrict or Rush
    int32_t rushPromptsLeft = 0;    // Rush QTE prompts still to pose

    bool isWreckwormSegment = false;
    int32_t segmentOwnerId = -1;
    int32_t segmentIndex = 0;

    bool isArmorSegment = false;
    float segmentVolleyTimer = 0;
    float gunPopTimer = 0; // gun retracting back into the segment after a volley

    bool isSlagmaw = false;

    bool isKraken = false;
    int32_t krakenEncounter = 0;
    bool retreating = false;
    float tentacleCheckTimer = 5.0F;

    static constexpr int32_t krakenLimbSlots = 4;
    std::array<int32_t, krakenLimbSlots> tentaclePhase{0, 0, 0, 0};
    std::array<float, krakenLimbSlots> tentacleStateTimer{0, 0, 0, 0};
    std::array<float, krakenLimbSlots> tentacleCooldownTimer{0, 0, 0, 0};
    std::array<Vector2, krakenLimbSlots> tentaclePortalPos{};
    std::array<float, krakenLimbSlots> tentacleSwipeStartAngle{0, 0, 0, 0};
    std::array<float, krakenLimbSlots> tentacleSwipeEndAngle{0, 0, 0, 0};
    std::array<bool, krakenLimbSlots> tentacleHitPlayerThisSwipe{};

    // ponytail: parry no longer deals instant damage; it staggers the tentacle out at its
    // body gate for a hittable window (see krakenStaggerDuration). This is Kraken's only
    // damage source now.
    std::array<bool, krakenLimbSlots> tentacleStaggered{};
    std::array<float, krakenLimbSlots> tentacleStaggerTimer{0, 0, 0, 0};
    std::array<Vector2, krakenLimbSlots> tentacleStaggerPos{};
    float krakenCoreExposedTimer = 0;
    bool krakenCoreExposureUsed = false;
    // Feeding Strike (the Kraken's Snatch): 1 tell (the feeding tentacles draw back), 2 shoot,
    // 3 recover, 4 plain hold. Once caught, gripRoot is where the tentacle holding the ship
    // comes from: the mouth, then each portal it is hauled through.
    int32_t snatchPhase = 0;
    float snatchTimer = 9.0F; // until the next Feeding Strike
    float snatchStateTimer = 0;
    Vector2 snatchPos{}; // the ship, once caught
    Vector2 feedAim{};
    bool gripping = false;
    bool gripFromMouth = false;
    Vector2 gripRoot{};
    Vector2 krakenMouth{}; // updated every frame; the arms and feeding tentacles root here
    // Arm attacks run as rope sims: ropes 0-3 for the slots (Arm Lash, Portal Lash), 4-5 for
    // the feeding tentacles. Spear Rake arms are straight and need no rope.
    static constexpr int32_t krakenRopeCount = 6;
    static constexpr int32_t krakenRopePoints = 14;
    std::array<std::array<Vector2, krakenRopePoints>, krakenRopeCount> ropePos{};
    std::array<std::array<Vector2, krakenRopePoints>, krakenRopeCount> ropeOld{};
    std::array<int32_t, krakenLimbSlots> tentacleKind{}; // 0 Arm Lash, 1 Portal Lash, 2 Spear Rake
    std::array<Vector2, krakenLimbSlots> tentacleAim{};
    std::array<float, krakenLimbSlots> tentacleLength{}; // 0: the full krakenTentacleReach
    std::array<int32_t, krakenLimbSlots> rakeCount{};
    int32_t sandboxKrakenKind = -1; // sandbox: the next attack, 3 = Feeding Strike
    int32_t grabPromptsLeft = 0; // Dragged Under / Juggled prompts still to pose
    Vector2 grabDragTarget{};    // where the grip hauls the ship between prompts

    std::array<int32_t, krakenLimbSlots> limbPod{-1, -1, -1, -1};
    std::array<int32_t, krakenLimbSlots> limbPhase{0, 0, 0, 0};
    std::array<float, krakenLimbSlots> limbTimer{0, 0, 0, 0};
    std::array<float, krakenLimbSlots> limbCooldown{0, 0, 0, 0};
    std::array<float, krakenLimbSlots> limbGrabTimer{0, 0, 0, 0};
    std::array<Vector2, krakenLimbSlots> limbGrabTarget{};
    std::array<Vector2, krakenLimbSlots> limbPortalPos{};
    std::array<float, krakenLimbSlots> limbGrabAnimTimer{};
    std::array<int32_t, krakenLimbSlots> limbGrabbedKind{-1, -1, -1, -1};
    std::array<int32_t, krakenLimbSlots> limbThrowPhase{0, 0, 0, 0};
    std::array<float, krakenLimbSlots> limbThrowTimer{0, 0, 0, 0};

    float krakenSummonTimer = 0;
    bool krakenSnakeSummoned = false;

    bool krakenSnakeVariant = false;

    float ghostFadeAlpha = 1.0F;

    bool debuffStatic = false;
    bool debuffFreeze = false;
    float burnDps = 0;
    float burnDamageAccum = 0;

    float shockwaveSlowTimer = 0;
    float shockwaveSlowMult = 1.0F;

    float deathAnimTimer = -1.0F;

    bool slagmawBreaksIntoDrifters = false;
    bool slagmawBreaksIntoHalves = false;
    int32_t slagmawBreakGeneration = 0;
    Vector2 slagmawFacing{.x = 0, .y = 1}; // the maw turns to track the player
    Vector2 devourDir{};                   // the inhale cone's axis, locked when it starts
    float slagmawPunishTimer = 0;          // Punish Window after a clean Swallowed
    float moleDrill = 0;        // drill ridge phase
    float moleUnder = 0;        // 0 surfaced .. 1 burrowed (untouchable, body hidden)
    bool moleHidden = false;    // Slagmaw: down in the magma, moving to its next blob
    float moleHideTimer = 0;    // until it picks the next blob
    float moleLeapTotal = 0;    // a pounce's flight time, for the leap arc
    Vector2 moleLeapFrom{};     // where the pounce launched
    float moleRumble = 0;       // > 0: under the new blob, about to surface
    Vector2 eruptAt{};          // Erupt: where the jaws come up
    bool slagmawBloomed = false; // collar locked open below the bloom HP
    float qteStunTimer = 0;                // any other boss: stunned after a clean Rush QTE
    bool sandboxForcedRush = false;        // sandbox: the forced rush starts its QTE before enrage
    Vector2 moveHeading{};                 // steered travel direction (see updateBossMovement)
    int32_t barragePattern = 0;            // generic Barrage: 0 aimed stream, 1 turning spiral, 2 gapped rings
    float barrageAngle = 0;
    int32_t swallowPromptsLeft = 0;
    float magmaTrailDist = 0;              // Magma Ram: distance since the last pool

    float parryStunTimer = 0;

    bool isBanished = false;
    // The finale's moves, once every tentacle is paralysed and it comes out in its body.
    struct BanishedMove
    {
        static constexpr int32_t hover = 0, lungeTell = 1, lunge = 2, gazeCharge = 3, gazeFire = 4, rammed = 5,
                                 recoil = 6, tearIn = 7, tearTell = 8, thrashTell = 9, thrash = 10, emerge = 11;
    };
    // What a tentacle does in the tentacle stage. cross is only a choice: it starts two sweeps.
    struct BanishedAttack
    {
        static constexpr int32_t pierce = 0, grab = 1, hurl = 2, bigGrab = 3, sweep = 4, slam = 5, chase = 6, cage = 7,
                                 cross = 8, count = 9;
    };
    static constexpr int32_t banishedTentacleCount = 12;
    std::array<bool, banishedTentacleCount> banishedStaggered{};
    std::array<int32_t, banishedTentacleCount> banishedPhase{};
    std::array<float, banishedTentacleCount> banishedTimer{};
    std::array<float, banishedTentacleCount> banishedCooldown{};
    std::array<bool, banishedTentacleCount> banishedIsFar{}; // attacking through a portal (else from the body)
    std::array<bool, banishedTentacleCount> banishedGrabbing{};
    std::array<Vector2, banishedTentacleCount> banishedAnchor{};
    std::array<Vector2, banishedTentacleCount> banishedTip{};
    std::array<float, banishedTentacleCount> banishedTentacleHitFlash{};
    std::array<int32_t, banishedTentacleCount> banishedAttackKind{}; // see BanishedAttack
    std::array<float, banishedTentacleCount> banishedAimAngle{}; // where it is aiming; frozen for the last moment of the stance
    std::array<float, banishedTentacleCount> banishedAimReach{}; // how far a pierce will thrust
    float banishedAttackGate = 0; // seconds until the next tentacle may start an attack
    int32_t banishedGazePhase = 0;   // tentacle stage: 0 eye shut, 1 open and charging, 2 firing
    float banishedGazeTimer = 6.0F;  // seconds until the eye next opens, or left in this phase
    std::array<int32_t, banishedTentacleCount> banishedHeldKind{}; // Hurl: the enemy kind it pulled through
    std::array<float, banishedTentacleCount> banishedSweepSide{};  // Sweep: +1 or -1, the way it swings
    int32_t banishedLastAttack = -1;    // never picked twice running
    int32_t banishedForcedAttack = -1;  // sandbox: the next pick
    int32_t banishedForcedMenu = -1;    // sandbox: the last one the menu forced
    float banishedStageClock = 0;       // seconds of tentacle stage; new attacks unlock with it, or with paralysed tentacles
    bool banishedSlamSticks = true;     // the next slam gets stuck, open to a shield dash; once per big grab
    static constexpr int32_t banishedChaseStabs = 6;
    std::array<Vector2, banishedChaseStabs> banishedChaseAt{};
    int32_t banishedChasePlaced = 0;
    Vector2 banishedCageCenter{};
    float banishedCageRadius = 0;
    float banishedCageGap = 0;          // the way out: the middle of the opening, radians
    float banishedCageRest = 0;         // seconds until another cage may come
    bool banishedCageHolds = false;     // the ship is inside it
    // How the ship has been flying, for picking the attack that answers it.
    Vector2 banishedShipPrev{};
    Vector2 banishedShipVelocity{};
    Vector2 banishedShipDrift{};        // velocity averaged over a few seconds: long when it runs straight
    float banishedShipPace = 0;         // speed averaged the same way

    // Big attack: a grab that can be blocked but not dodged, then the toss and the bat (Juggled).
    float banishedBigTimer = 14.0F;  // seconds of ordinary attacks until the next big grab
    float banishedBigStill = 0;      // how long the ship has held still under its aim
    Vector2 banishedBigShipPrev{};
    int32_t banishedTossPhase = 0;   // 0 none, 1 leaning back, 2 ship in flight, 3 bat winding up, 4 bat swinging,
                                     // 5 ship dashing at it, 6 tearing through it, 7 its strands falling back, 8 missed: ship knocked away
    float banishedTossTimer = 0;
    int32_t banishedTossLeft = 0;    // throws still to come
    float banishedTossAngle = 0;     // heading of the current throw
    Vector2 banishedTossAnchor{};    // portal of the tentacle holding the ship (or of the bat)
    Vector2 banishedTossNextAnchor{}; // portal of the one waiting to catch
    Vector2 banishedTossFrom{};      // where this throw (or the ship's shield dash) started
    float banishedBatLean = 0;       // how far back the bat was, 0..1, when the prompt was answered
    Vector2 banishedTossTo{};        // where it will be caught
    std::array<int32_t, 3> banishedBatSlots{}; // the three tentacles twisted into the bat

    // Finale (stage 1): every tentacle paralysed, the body dashes at the ship and fires Doom Gaze.
    int32_t banishedFinaleLeft = 0;     // moves still to come
    int32_t banishedFinaleMove = 0;     // see BanishedMove
    int32_t banishedFinaleDashes = 0;
    bool banishedFinaleEyeDash = false; // this dash comes eye open: the one to shield-dash into
    bool banishedFinaleHit = false;     // this dash has already hit, or was dodged by its QTE
    int32_t banishedFinaleLast = 0;     // the move before, which it will not repeat
    int32_t banishedFinaleChain = 0;    // lunges still to follow this one at once
    float banishedFinaleSpan = 1.0F;    // seconds this move lasts
    bool banishedRammed = false;        // its eye was rammed: when it recovers, the tentacles wake
    float banishedTear = 0;             // 0..1, how open its tear is (at banishedTossAnchor)
    Vector2 banishedPrev{};             // where it was last frame; its tentacles trail what it does
    Vector2 banishedLean{};             // how far the tentacle tips are swung off, on a spring
    Vector2 banishedLeanVelocity{};
    float banishedWhirl = 0;            // the tentacles' turn round the body (thrash), radians
    float banishedWhirlSpeed = 0;

    int32_t banishedStage = 0; // 0 tentacles, 1 finale, 3 beaten: the chase
    float banishedEyeTimer = 0;
    bool banishedEyeChargeBurstUsed = false;


    // Tentacle stage: it has no body. Its eye looks out through one of the realm's background
    // seal rings, taking that ring's size, and follows the ship from ring to ring. It only has
    // its body at the very start (out of the husk) and in the finale.
    static constexpr int32_t banishedSealCount = 5;
    int32_t banishedSeal = 0;      // the background ring its eye is in
    bool banishedInBody = true;    // out of the background, in its body
    float banishedHop = 0;         // > 0: seconds into moving to another ring
    float banishedAway = 0;        // seconds the ship has been away from its ring
    float banishedReveal = 1.0F;   // 0 gone .. 1 fully there (the eye in its ring, or the body)

    bool usesDirector = false;
    BossPattern pattern = BossPattern::HoverShoot;
    float patternTimer = 0;
    int32_t patternStep = 0;
    bool patternLead = false;
    bool awaitingAttack = false;
    bool chainConnected = false;
    float dazedTimer = 0;
    int32_t phase = 0;
    float trailHealth = -1; // HUD damage trail, lagging behind health
    float windupTotal = 0;  // length of the current wind-up, set as it starts (0 = not winding up)
    float phaseInvulnTimer = 0;
    float readTellTimer = 0;

    int32_t plateRushAttacksLeft = 0;
    float beltbreakerPunishTimer = 0; // Punish Window after a clean Plate Rush
    float plateRushLastAngle = 0;
    int32_t rampageDashesLeft = 0; // bare core: chained charge dashes still to come
    float rubbleRegrowTimer = 0;   // bare core: next rubble call

    // StrafeRun: the run line (start, direction, which side of the player) and the P2 decoy.
    Vector2 runStart{};
    Vector2 runDir{};
    Vector2 runSide{};
    Vector2 runEnd{};
    Vector2 runMirrorShift{}; // decoy line = run line + this
    float runTell = 0; // length of the wait before the run, for its warning lane
    float runTravel = 0;
    int32_t runsLeft = 0;
    bool decoyActive = false;
    Vector2 decoyCenter{};

    // Hull signatures (boss_signatures.cpp). Off in the tutorial and the demo.
    bool signature = false;
    uint32_t pairKey = 0;    // TwinDome Pair: shared by the two (0: no twin)
    bool pairSecond = false; // the twin that brings no reward and draws no cord of its own
    float downedTimer = 0;   // > 0: beaten, back up when it runs out unless its twin falls too
    bool raising = false;    // its twin is down: busy raising it, and open to extra damage
    bool tetherLead = false; // this one moves both through the TetherSweep
    float sweepAngle = 0;
    float sweepSpin = 1.0F;
    std::array<uint32_t, 3> pylonIds{}; // Enemy::id of the Prism's pylons
    bool prismShielded = false;
    // A beam passed on through mirrors, arms or portals (boss_beam_relay.cpp): Boss, relays, end.
    std::array<Vector2, 5> beamPath{};
    int32_t beamRelays = 0; // 0: a straight beam
    bool relayTried = false;
    std::array<Vector2, 5> prismPath{}; // Boss, pylons, end
    int32_t prismPoints = 0;
    float armourFacing = 0; // Fortress: heading of the armoured front, radians
    float armourFlash = 0;
    bool platesOut = false;
};

struct BossType
{
    std::string_view name;
    Color color;
    float healthMult;
    float sizeMult;
    BossShape shape;
};

constexpr std::array<BossType, 20> bossTypes{
    BossType{.name = "Warbringer",
             .color = Palette::BossIdle,
             .healthMult = 1.0F,
             .sizeMult = 1.0F,
             .shape = BossShape::SpikedRing},
    BossType{.name = "Ashen Sentinel",
             .color = Palette::StructDark,
             .healthMult = 1.1F,
             .sizeMult = 1.05F,
             .shape = BossShape::HexPlated},
    BossType{.name = "Void Herald",
             .color = Palette::Void,
             .healthMult = 0.9F,
             .sizeMult = 0.95F,
             .shape = BossShape::Crystal},
    BossType{.name = "Crimson Warden",
             .color = Palette::Accent,
             .healthMult = 1.05F,
             .sizeMult = 1.0F,
             .shape = BossShape::SpikedRing},
    BossType{.name = "Dim Reaver",
             .color = Palette::AccentDim,
             .healthMult = 1.15F,
             .sizeMult = 1.1F,
             .shape = BossShape::Crystal},
    BossType{.name = "Static Wraith",
             .color = Palette::Haze,
             .healthMult = 0.85F,
             .sizeMult = 0.9F,
             .shape = BossShape::Crystal},
    BossType{.name = "Barrier Colossus",
             .color = Palette::Shield,
             .healthMult = 1.3F,
             .sizeMult = 1.2F,
             .shape = BossShape::HexPlated},
    BossType{.name = "Ember Titan",
             .color = Palette::Charge,
             .healthMult = 1.1F,
             .sizeMult = 1.05F,
             .shape = BossShape::SpikedRing},
    BossType{.name = "Judgment Spire",
             .color = Palette::Crit,
             .healthMult = 0.95F,
             .sizeMult = 0.95F,
             .shape = BossShape::TwinDome},
    BossType{.name = "Hollow Idol",
             .color = Palette::BossHoming,
             .healthMult = 1.0F,
             .sizeMult = 1.0F,
             .shape = BossShape::Saucer},
    BossType{.name = "Shatter Prime",
             .color = Palette::BossSpread,
             .healthMult = 1.05F,
             .sizeMult = 1.0F,
             .shape = BossShape::SpikedRing},
    BossType{.name = "Beamforge",
             .color = Palette::BossBeam,
             .healthMult = 1.0F,
             .sizeMult = 1.0F,
             .shape = BossShape::HexPlated},
    BossType{.name = "Structural Wyrm",
             .color = Palette::StructMid,
             .healthMult = 1.2F,
             .sizeMult = 1.15F,
             .shape = BossShape::HexPlated},
    BossType{.name = "Lightbound Custodian",
             .color = Palette::StructLight,
             .healthMult = 0.9F,
             .sizeMult = 0.95F,
             .shape = BossShape::TwinDome},
    BossType{.name = "Nullpoint Marauder",
             .color = Palette::Void,
             .healthMult = 1.1F,
             .sizeMult = 1.0F,
             .shape = BossShape::Crystal},
    BossType{.name = "Cinder Duke",
             .color = Palette::Accent,
             .healthMult = 0.95F,
             .sizeMult = 1.0F,
             .shape = BossShape::SpikedRing},
    BossType{.name = "Rimehollow",
             .color = Palette::Shield,
             .healthMult = 1.0F,
             .sizeMult = 1.05F,
             .shape = BossShape::Crystal},
    BossType{.name = "Fracture Queen",
             .color = Palette::AccentDim,
             .healthMult = 1.2F,
             .sizeMult = 1.1F,
             .shape = BossShape::TwinDome},
    BossType{.name = "Stormcaller",
             .color = Palette::BossSpread,
             .healthMult = 0.9F,
             .sizeMult = 0.9F,
             .shape = BossShape::SpikedRing},
    BossType{.name = "The Last Signal",
             .color = Palette::Crit,
             .healthMult = 1.35F,
             .sizeMult = 1.25F,
             .shape = BossShape::TwinDome},
};

class BossProjectile
{
  public:
    float life = 0; // > 0: expires after this many seconds; 0: lives until out of range
    uint32_t relayTargetId = 0; // Ricochet Strafer relay: the strafer it flies to (0: not a relay)
    Vector2 accel{}; // added to velocity each second (boomerang blades)
    bool isBlade = false;
    bool isPlate = false; // a Fortress armour plate, thrown like a blade
    // Cage blades orbit a fixed center, tightening, then fling outward when orbitTime runs out.
    Vector2 orbitCenter{};
    float orbitRadius = 0;
    float orbitAngle = 0;
    float orbitSpin = 0;
    float orbitShrink = 0;
    float orbitTime = 0;
    float orbitFling = 0;
    Vector2 position{};
    Vector2 velocity{};
    float radius{};
    bool homing{};
    bool active{};
    bool fromPlayer{};

    int damage{};
    int health{};

    bool huntingNewTarget = false;

    bool isMeteor = false;
    bool isShard = false; // Beltbreaker Rubble Barrage stone
    bool isSpore = false; // Wreckworm Spore Spit spore

    bool isFluid = false;
    Color fluidColor = Palette::RustbloomAccent;

    int32_t ricochetRemaining = 0;
    uint32_t ricochetLastHit = 0; // Enemy::id bounced off last; never re-hit in a row

    int32_t visualEnemyKind = -1;
    bool energized = false; // Banished Hurl: visualEnemyKind is a throwable (see drawBanishedThrowable), charged with energy
    bool isEmber = false; // Slagmaw Seeker Ember
    bool isPetal = false; // Slagmaw Petal Volley crystal: flies out, stalls, then darts at the player
    float petalTimer = 0;
    bool passesEnemies = false; // turret pattern shot: flies through enemies instead of killing them
};

class BossDeathShockwave
{
  public:
    float timer;
    Vector2 position;
    bool hit;
};

class GasHazard
{
  public:
    Vector2 position{};
    float radius = 0;
    float seed = 0;
    float life = 0;
    bool active = true;
    bool isFire = false;
    bool anchored = false; // director Zone walls hold position instead of drifting at the player
    bool spores = false;   // Blight Gate spore cloud: slows the player instead of burning
    bool breath = false;   // Wreckworm breath puff: flies out of the mouth, slows, then lingers
    Vector2 target{};      // breath puffs only: the spot on the screen edge they settle at
};
