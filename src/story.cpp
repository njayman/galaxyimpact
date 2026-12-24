#include "story.hpp"

#include "raymath.h"
#include "tutorial.hpp"
#include "update.hpp"
#include "update_constants.hpp"

#include <algorithm>

namespace
{
auto smooth(float t) -> float
{
    t = std::clamp(t, 0.0F, 1.0F);
    return t * t * (3.0F - 2.0F * t);
}

auto advancePressed() -> bool
{
    return IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

// Runs a scene's clock. A click hurries on to the next line, but never over something that moves.
void tickScene(Game& game, std::span<const StoryLine> lines, float& timer, float deltaTime)
{
    const StoryLine* before = storyLineAt(lines, timer);
    timer += deltaTime;
    if (before != nullptr && before->wait && advancePressed())
    {
        const auto next = std::ranges::find_if(lines, [&](const StoryLine& line) { return line.at > before->at; });
        timer = next != lines.end() ? std::max(timer, next->at) : timer;
    }
    const StoryLine* now = storyLineAt(lines, timer);
    if (now != before && now != nullptr && now->text[0] != '\0')
    {
        playSFX(game, game.resources.sounds.menuMove); // the radio opens
    }
}

void crossed(Game& game, float timer, float deltaTime, float at, Sound sound)
{
    if (timer >= at && timer - deltaTime < at)
    {
        playSFX(game, sound);
    }
}
} // namespace

auto storyLineAt(std::span<const StoryLine> lines, float timer) -> const StoryLine*
{
    const StoryLine* current = nullptr;
    for (const auto& line : lines)
    {
        current = timer >= line.at ? &line : current;
    }
    return current;
}

void beginLaunch(Game& game)
{
    resetRun(game);
    game.story = StoryState{.home = game.run.player.position, .shipRadius = game.run.player.radius};
    game.run.qteAimDir = Vector2{.x = 0, .y = -1};
    game.run.qteAimHeld = true;
    game.state = GameState::STORY;
}

void updateLaunch(Game& game, float deltaTime)
{
    auto& t = game.story.timer;
    tickScene(game, launchLines, t, deltaTime);
    crossed(game, t, deltaTime, launchIgnition, game.resources.sounds.bossWindUp);
    crossed(game, t, deltaTime, launchLiftOff, game.resources.sounds.nerveRelease);

    // The scene is laid out round the middle of the view: the ship stands low, then climbs to it.
    const float up = smooth((t - launchLiftOff) / launchClimb);
    const float shiver = t > launchIgnition && up < 1.0F ? 1.6F * (1.0F - up) * std::sin(t * 90.0F) : 0.0F;
    auto& player = game.run.player;
    player.position = Vector2{.x = shiver, .y = static_cast<float>(game.resources.screenHeight) * launchPadDrop * (1.0F - up)};
    player.radius = game.story.shipRadius * Lerp(2.1F, 1.0F, smooth((t - launchLiftOff - 2.0F) / 9.0F));

    if (t < launchEnd && !IsKeyPressed(KEY_ESCAPE) && !pausePressed(game))
    {
        return;
    }
    player.position = game.story.home;
    player.radius = game.story.shipRadius;
    game.run.qteAimHeld = false;
    game.run.qteAimRelease = UpdateConstants::qteAimReleaseTime;
    startTutorial(game);
    game.state = GameState::GAMEPLAY;
}

void beginEnding(Game& game)
{
    auto& run = game.run;
    run.endingTimer = 0;
    run.chase = BanishedChase{.space = 1.0F}; // the backdrop streams by the chase's numbers
    run.deathParticles.clear();
    run.qteAimDir = Vector2{.x = 1, .y = 0};
    run.qteAimHeld = true;
    run.player.position = Vector2{};
    game.state = GameState::ENDING;
}

void updateEnding(Game& game, float deltaTime)
{
    auto& run = game.run;
    auto& t = run.endingTimer;
    auto& player = run.player;
    tickScene(game, endingLines, t, deltaTime);
    crossed(game, t, deltaTime, 15.0F, game.resources.sounds.powerUp);
    crossed(game, t, deltaTime, endingGo, game.resources.sounds.nerveRelease);
    crossed(game, t, deltaTime, 23.4F, game.resources.sounds.victory);

    // Adrift, then it draws back on the course it was given and is gone.
    const auto width = static_cast<float>(game.resources.screenWidth);
    const float brace = smooth((t - endingTurn) / (endingGo - endingTurn));
    const float go = std::max(0.0F, t - endingGo);
    const float adrift = 1.0F - brace;
    player.position = Vector2{.x = -0.18F * width - 60.0F * brace + 3200.0F * go * go,
                              .y = 9.0F * adrift * std::sin(t * 0.9F)};
    run.qteAimDir = Vector2Rotate(Vector2{.x = 1, .y = 0}, 0.35F * adrift * std::sin(t * 0.45F));
    player.dashing = go > 0;
    player.shieldActive = false;
    player.nerveCharging = false;
    player.immunityTimer = 0;
    run.chase.speed = 0.012F + smooth(go / 0.8F) * (1.0F - smooth((t - endingEarth) / 2.2F)) * 2.6F;
    run.chase.scroll += run.chase.speed * chaseCruise * deltaTime;

    if ((t >= endingThanks + 1.0F && advancePressed()) || t >= endingDuration)
    {
        run.chase = BanishedChase{};
        run.qteAimHeld = false;
        player.dashing = false;
        game.state = GameState::TITLE;
        game.menuIndex = 0;
    }
}
