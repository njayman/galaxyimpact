#include "draw.hpp"
#include "game.hpp"
#include "guitheme.hpp"
#include "platform.hpp"
#include "raylib.h"
#include "sandbox.hpp"
#include "settings.hpp"
#include "update.hpp"
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>

// Value of "--name value" on the command line, or nullptr.
auto argValue(int argc, char** argv, const char* name) -> const char*
{
    for (int i = 1; i + 1 < argc; i++)
    {
        if (std::strcmp(argv[i], name) == 0)
        {
            return argv[i + 1];
        }
    }
    return nullptr;
}

auto main(int argc, char** argv) -> int
{
    const bool sandbox = std::any_of(
        argv + 1, argv + argc, [](const char* arg)
        { return std::strcmp(arg, "-sandbox") == 0 || std::strcmp(arg, "--sandbox") == 0; });

    // raylib reseeds from the clock inside InitWindow, so the seed is applied after it (below).
    const char* seedArg = argValue(argc, argv, "--seed");
    const auto seed = static_cast<uint32_t>(seedArg != nullptr ? std::strtoul(seedArg, nullptr, 10) : 0);

    constexpr int minWindowWidth = 320;
    constexpr int minWindowHeight = 240;
    constexpr int targetFPS = 60;

#if defined(__EMSCRIPTEN__)
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT | FLAG_MSAA_4X_HINT);
    InitWindow(GameConstants::defaultWindowWidth, GameConstants::defaultWindowHeight,
               "Galaxy Impact");
#else
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT | FLAG_MSAA_4X_HINT |
                   FLAG_FULLSCREEN_MODE);
    InitWindow(0, 0, "Galaxy Impact");
#endif
    SetExitKey(KEY_NULL);
    SetWindowMinSize(minWindowWidth, minWindowHeight);
    SetTargetFPS(targetFPS);

    InitAudioDevice();

    SetMasterVolume(0.85F);

    platformInitSaveData();

#if defined(__EMSCRIPTEN__)

    while (!platformSaveDataReady() && !WindowShouldClose())
    {
        BeginDrawing();
        ClearBackground(BLACK);
        EndDrawing();
    }
#endif

    if (seedArg != nullptr)
    {
        SetRandomSeed(seed); // before InitGame so the world layout reproduces for --autoplay
    }
    Game game = InitGame();
    syncScreenSize(game);
    setupGuiTheme(game);

    SetTargetFPS(fpsOptions.at(static_cast<size_t>(game.resources.settings.fpsIndex)));
    applyBGMState(game);

    const bool autoplay = std::any_of(argv + 1, argv + argc, [](const char* arg)
                                      { return std::strcmp(arg, "--autoplay") == 0; });
    if (sandbox || autoplay)
    {
        enterSandbox(game);
        game.autoplay = autoplay;
    }
    // ponytail: test hook, starts a sandbox at a wave so biomes can be checked without key timing
    if (sandbox)
    {
        if (const char* wave = argValue(argc, argv, "--wave"))
        {
            game.run.waveNumber = std::max(1, static_cast<int32_t>(std::strtol(wave, nullptr, 10)));
        }
        if (std::any_of(argv + 1, argv + argc, [](const char* arg)
                        { return std::strcmp(arg, "--biome-boss") == 0; }))
        {
            sandboxSpawnBiomeBoss(game);
        }
        if (std::any_of(argv + 1, argv + argc, [](const char* arg)
                        { return std::strcmp(arg, "--zone") == 0; }))
        {
            sandboxSpawnZoneMiniboss(game);
        }
        if (std::any_of(argv + 1, argv + argc, [](const char* arg)
                        { return std::strcmp(arg, "--black-hole") == 0; }))
        {
            sandboxDeadlyBlackHole(game);
        }
        if (std::any_of(argv + 1, argv + argc, [](const char* arg)
                        { return std::strcmp(arg, "--kill-head") == 0; }))
        {
            sandboxKillWreckwormHead(game);
        }
    }
    if (autoplay)
    {
        game.autoplaySeed = seed;
        if (const char* secs = argValue(argc, argv, "--autoplay-seconds"))
        {
            game.autoplaySeconds = std::strtof(secs, nullptr);
        }
    }

    bool shouldExit = false;
    while (!WindowShouldClose() && !shouldExit)
    {
        if (IsWindowResized())
        {
            syncScreenSize(game);
        }

        constexpr float maxDeltaTime = 1.0F / 20.0F;
        const float deltaTime = std::min(GetFrameTime(), maxDeltaTime);

        shouldExit = UpdateGame(game, deltaTime);

        drawGame(game);
    }

    platformExitToLanding();

    UnloadMusicStream(game.resources.bgm.base);
    UnloadMusicStream(game.resources.bgm.intensity);
    UnloadMusicStream(game.resources.bgm.miniboss);
    UnloadAudioStream(game.resources.bgm.boss.stream);
    UnloadMusicStream(game.resources.bgm.swarmBoss);
    UnloadSound(game.resources.sounds.shoot);
    UnloadSound(game.resources.sounds.hit);
    UnloadSound(game.resources.sounds.explosion);
    UnloadSound(game.resources.sounds.menuMove);
    UnloadSound(game.resources.sounds.menuConfirm);
    UnloadSound(game.resources.sounds.victory);
    UnloadSound(game.resources.sounds.defeat);
    UnloadSound(game.resources.sounds.critical);
    UnloadSound(game.resources.sounds.bossWindUp);
    UnloadSound(game.resources.sounds.beamFire);
    UnloadSound(game.resources.sounds.homingLaunch);
    UnloadSound(game.resources.sounds.spreadBurst);
    UnloadSound(game.resources.sounds.slamBoom);
    UnloadSound(game.resources.sounds.nerveCharge);
    UnloadSound(game.resources.sounds.nerveRelease);
    UnloadSound(game.resources.sounds.nerveFizzle);
    UnloadSound(game.resources.sounds.enemyDeath);
    UnloadSound(game.resources.sounds.pickup);
    UnloadSound(game.resources.sounds.heal);
    UnloadSound(game.resources.sounds.powerUp);
    UnloadSound(game.resources.sounds.debuff);
    game.resources.pixelTarget.reset();
    game.resources.worldTarget.reset();
    UnloadFont(game.resources.font);
    CloseAudioDevice();
    CloseWindow();

    return 0;
}
