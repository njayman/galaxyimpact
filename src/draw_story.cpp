#include "draw_internal.hpp"
#include "story.hpp"
#include "tutorial.hpp"

#include <numbers>

// The scenes of src/story.cpp, all in flat shades: the pad and the climb out of the air, Earth, the
// tentacle that takes the ship, and Control's radio panel.

namespace DrawDetail
{
namespace
{
constexpr float pi = std::numbers::pi_v<float>;
constexpr Color ocean{.r = 58, .g = 92, .b = 122, .a = 255};
constexpr Color land{.r = 116, .g = 134, .b = 104, .a = 255};
constexpr Color landHigh{.r = 146, .g = 154, .b = 120, .a = 255};
constexpr Color cloud{.r = 196, .g = 204, .b = 208, .a = 255};

auto smooth(float t) -> float
{
    t = std::clamp(t, 0.0F, 1.0F);
    return t * t * (3.0F - 2.0F * t);
}

// Earth, `strength` of the way from the void to its full colours. The sun is up and to the left.
void drawEarth(Vector2 center, float radius, float strength)
{
    const auto tone = [&](Color c, float alpha) { return Fade(ColorLerp(Palette::Void, c, strength), alpha); };
    const int32_t sides = radius > 500.0F ? 240 : 96;
    const auto disc = [&](float r, Color color) { DrawCircleSector(center, r, 0, 360, sides, color); };
    disc(radius * 1.09F, tone(Palette::Shield, 0.08F));
    disc(radius * 1.045F, tone(Palette::Shield, 0.16F));
    disc(radius, tone(ocean, 1.0F));

    // Land: clusters of uneven lumps with higher ground on them, kept inside the rim.
    struct Mass
    {
        float x, y, size, seed;
    };
    static constexpr std::array<Mass, 7> masses{Mass{-0.42F, -0.42F, 0.3F, 3.0F}, Mass{-0.3F, -0.12F, 0.17F, 8.0F}, Mass{-0.12F, 0.42F, 0.27F, 14.0F},
                                                Mass{0.36F, -0.36F, 0.34F, 21.0F}, Mass{0.3F, 0.16F, 0.26F, 27.0F}, Mass{0.62F, 0.34F, 0.15F, 33.0F},
                                                Mass{0.02F, -0.72F, 0.16F, 40.0F}};
    for (const Mass& mass : masses)
    {
        const Vector2 at{.x = center.x + mass.x * radius, .y = center.y + mass.y * radius};
        const auto lump = [&](Vector2 where, float size, float seed, Color color)
        {
            constexpr int32_t corners = 26;
            const auto edge = [&](int32_t i)
            {
                const float a = static_cast<float>(i % corners) * 2.0F * pi / corners;
                const float reach = size * (0.74F + 0.16F * std::sin(a * 3.0F + seed) + 0.1F * std::sin(a * 5.0F + seed * 2.3F));
                return Vector2{.x = where.x + std::cos(a) * reach, .y = where.y + std::sin(a) * reach};
            };
            for (int32_t i = 0; i < corners; i++)
            {
                flatTriangle(where, edge(i), edge(i + 1), color);
            }
        };
        lump(at, mass.size * radius, mass.seed, tone(land, 1.0F));
        lump(Vector2{.x = at.x - mass.size * radius * 0.14F, .y = at.y - mass.size * radius * 0.1F}, mass.size * radius * 0.52F, mass.seed + 2.0F, tone(landHigh, 1.0F));
    }
    // Weather: long flat bands, drifting.
    const auto t = static_cast<float>(GetTime());
    for (int32_t i = 0; i < 9; i++)
    {
        const auto k = static_cast<float>(i);
        const float y = -0.78F + 0.19F * k;
        const float room = std::sqrt(1.0F - y * y) * 0.86F;
        const float half = room * (0.16F + 0.24F * hashNoise(k * 3.7F));
        const float x = (room - half) * std::sin(t * 0.012F + k * 2.1F);
        flatCapsule(Vector2{.x = center.x + (x - half) * radius, .y = center.y + y * radius}, Vector2{.x = center.x + (x + half) * radius, .y = center.y + y * radius},
                    radius * (0.014F + 0.016F * hashNoise(k * 5.1F)), tone(ColorLerp(ocean, cloud, 0.55F), 1.0F));
    }
    // Night: two flat steps of shade on the far side, each between the rim and a flatter curve.
    for (const auto& [inner, alpha] : {std::pair{0.3F, 0.32F}, std::pair{0.66F, 0.38F}})
    {
        constexpr int32_t steps = 60;
        const auto point = [&](int32_t i, float wide)
        {
            const float a = -pi / 2 + pi * static_cast<float>(i) / steps;
            return Vector2Add(center, Vector2Rotate(Vector2{.x = std::cos(a) * wide * radius, .y = std::sin(a) * radius}, 0.7F));
        };
        for (int32_t i = 0; i < steps; i++)
        {
            const Color shade = Fade(Palette::Void, alpha);
            flatTriangle(point(i, inner), point(i, 1.0F), point(i + 1, 1.0F), shade);
            flatTriangle(point(i, inner), point(i + 1, 1.0F), point(i + 1, inner), shade);
        }
    }
}

// Where Earth ends up behind the ship, in shares of the view from its middle: the launch leaves it
// there and the tutorial keeps it there.
constexpr Vector2 earthRest{.x = -0.3F, .y = 0.3F};
constexpr float earthRestRadius = 0.2F;
constexpr float earthRestStrength = 0.62F;

// The skyline of one row of hills.
void drawHills(float width, float base, float height, float seed, Color color)
{
    constexpr int32_t steps = 64;
    const auto top = [&](int32_t i)
    {
        const float x = static_cast<float>(i) / steps;
        const float rise = 0.5F + 0.27F * std::sin(x * 7.0F + seed) + 0.15F * std::sin(x * 17.0F + seed * 2.0F) + 0.05F * std::sin(x * 41.0F + seed * 3.0F);
        return Vector2{.x = (x - 0.5F) * width, .y = base - height * rise};
    };
    for (int32_t i = 0; i < steps; i++)
    {
        const Vector2 a = top(i);
        const Vector2 b = top(i + 1);
        flatTriangle(a, b, Vector2{.x = b.x, .y = base + 900.0F}, color);
        flatTriangle(a, Vector2{.x = b.x, .y = base + 900.0F}, Vector2{.x = a.x, .y = base + 900.0F}, color);
    }
}

// The pad: a tower of stacked plates with two arms that let go, and the block the ship stands on.
void drawPad(float ground, float t, float glow)
{
    const Color dark{.r = 34, .g = 32, .b = 48, .a = 255};
    const Color mid{.r = 52, .g = 48, .b = 68, .a = 255};
    const Color lit = ColorLerp(Color{.r = 86, .g = 76, .b = 92, .a = 255}, Palette::Crit, 0.55F * glow);
    const float tower = -190.0F;
    for (int32_t i = 0; i < 7; i++)
    {
        const float y = ground - 58.0F * static_cast<float>(i + 1);
        DrawRectangleRec(Rectangle{.x = tower - 34, .y = y, .width = 68, .height = 58}, i % 2 == 0 ? dark : mid);
        DrawRectangleRec(Rectangle{.x = tower + 24, .y = y, .width = 10, .height = 58}, lit);
    }
    DrawRectangleRec(Rectangle{.x = tower - 6, .y = ground - 58.0F * 7 - 70, .width = 12, .height = 70}, dark);
    DrawCircleV(Vector2{.x = tower, .y = ground - 58.0F * 7 - 74}, 7, std::fmod(t, 1.4F) < 0.7F ? Palette::Charge : mid);
    const float back = smooth((t - launchIgnition + 1.4F) / 1.3F);
    for (const float y : {ground - 120.0F, ground - 64.0F})
    {
        DrawRectangleRec(Rectangle{.x = tower + 34, .y = y, .width = Lerp(112.0F, 22.0F, back), .height = 12}, mid);
    }
    DrawRectangleRec(Rectangle{.x = -120, .y = ground - 14, .width = 240, .height = 30}, mid);
    DrawRectangleRec(Rectangle{.x = -120, .y = ground - 14, .width = 240, .height = 7}, lit);
    DrawRectangleRec(Rectangle{.x = -84, .y = ground + 16, .width = 168, .height = 70}, dark);
}

// Smoke that rolls out from under the ship and stays with the ground: solid puffs, the far ones
// darker, that shrink away.
void drawLaunchSmoke(float ground, float age)
{
    if (age <= 0)
    {
        return;
    }
    for (int32_t i = 0; i < 46; i++)
    {
        const auto k = static_cast<float>(i);
        const float born = 3.4F * hashNoise(k * 2.9F);
        const float life = age - born;
        if (life < 0)
        {
            continue;
        }
        const float side = i % 2 == 0 ? 1.0F : -1.0F;
        const float out = (1.0F - std::exp(-life * 0.9F)) * (180.0F + 620.0F * hashNoise(k * 4.3F));
        const float size = (22.0F + (1.0F - std::exp(-life * 0.7F)) * (50.0F + 60.0F * hashNoise(k * 6.1F))) * std::sqrt(std::max(0.0F, 1.0F - life / 6.0F));
        const Vector2 at{.x = side * out, .y = ground + 30.0F - size * 0.4F - 26.0F * life * hashNoise(k * 8.7F)};
        const Color shade = ColorLerp(Color{.r = 150, .g = 132, .b = 138, .a = 255}, Color{.r = 226, .g = 196, .b = 172, .a = 255}, std::floor(k / 46.0F * 4.0F) / 3.0F);
        DrawCircleV(at, size, shade);
    }
}

void drawLaunch(const Game& game)
{
    const float t = game.story.timer;
    const auto width = static_cast<float>(game.resources.screenWidth);
    const auto height = static_cast<float>(game.resources.screenHeight);
    const float climb = std::max(0.0F, t - launchLiftOff);
    const float p = climb / launchClimb;
    const float space = smooth((p - 0.3F) / 0.6F); // how much of the air is behind

    // The sky: dawn, going out from the top.
    const Color high = ColorLerp(Color{.r = 66, .g = 78, .b = 118, .a = 255}, Palette::Void, smooth(p * 1.5F));
    const Color low = ColorLerp(Color{.r = 226, .g = 170, .b = 138, .a = 255}, Palette::Void, space);
    DrawRectangleGradientEx(Rectangle{.x = -width / 2, .y = -height / 2, .width = width, .height = height}, high, low, low, high);

    if (space > 0)
    {
        // The stars are the ones the tutorial starts under, slowing to where it has them.
        const float left = std::max(0.0F, launchEnd - t);
        const Vector2 seen = Vector2Add(game.story.home, Vector2{.x = 0, .y = 34.0F * left * left});
        rlPushMatrix();
        rlTranslatef(-seen.x, -seen.y, 0);
        drawBackgroundStars(game, seen);
        rlPopMatrix();
        DrawRectangleGradientEx(Rectangle{.x = -width / 2, .y = -height / 2, .width = width, .height = height}, Fade(high, 1.0F - space),
                                Fade(low, 1.0F - space), Fade(low, 1.0F - space), Fade(high, 1.0F - space));
    }

    const float fall = height * (0.5F * p + 7.0F * p * p); // the ground, left behind
    const float ground = height * launchPadDrop + game.story.shipRadius * 2.1F * shipDrawScale * 0.9F;
    if (fall < height * 1.6F)
    {
        DrawCircleV(Vector2{.x = width * 0.27F, .y = height * 0.07F + fall * 0.08F}, 74, Color{.r = 244, .g = 210, .b = 170, .a = 255});
        drawHills(width * 1.1F, height * 0.23F + fall * 0.22F, 210, 1.0F, Color{.r = 170, .g = 128, .b = 128, .a = 255});
        drawHills(width * 1.1F, height * 0.29F + fall * 0.42F, 190, 4.4F, Color{.r = 122, .g = 94, .b = 112, .a = 255});
        drawHills(width * 1.1F, height * 0.35F + fall * 0.7F, 130, 7.9F, Color{.r = 80, .g = 66, .b = 92, .a = 255});
        DrawRectangleRec(Rectangle{.x = -width / 2, .y = ground + 52 + fall, .width = width, .height = height}, Color{.r = 46, .g = 40, .b = 60, .a = 255});
        drawPad(ground + fall, t, smooth((t - launchIgnition) / 1.0F));
    }

    // Earth, once there is height enough to see its edge: it falls away to where the tutorial has it.
    const float away = smooth((t - launchLiftOff - launchClimb * 0.52F) / (launchEnd - launchLiftOff - launchClimb * 0.52F));
    if (away > 0)
    {
        const float round = 1.0F - std::pow(1.0F - away, 3.0F);
        const float radius = height * Lerp(2.6F, earthRestRadius, round);
        const float rim = height * Lerp(0.56F, earthRest.y - earthRestRadius, smooth(away * 1.15F)) - height * 0.34F * std::sin(pi * away) * (1.0F - away);
        drawEarth(Vector2{.x = width * earthRest.x * away, .y = rim + radius}, radius, Lerp(1.0F, earthRestStrength, away));
    }

    // Clouds, passed through on the way.
    for (int32_t i = 0; i < 26; i++)
    {
        const auto k = static_cast<float>(i);
        const float depth = 0.6F + 0.9F * hashNoise(k * 2.3F);
        const float y = -height * (0.75F + 3.1F * hashNoise(k * 7.7F)) + fall * depth;
        const float x = (hashNoise(k * 5.9F) - 0.5F) * width * 1.1F;
        const float long_ = (90.0F + 190.0F * hashNoise(k * 3.1F)) * depth;
        if (y < -height * 0.65F || y > height * 0.65F)
        {
            continue;
        }
        const Color shade = Fade(ColorLerp(Color{.r = 236, .g = 196, .b = 172, .a = 255}, Color{.r = 150, .g = 146, .b = 172, .a = 255}, hashNoise(k)), 0.55F * (1.0F - space));
        flatCapsule(Vector2{.x = x - long_, .y = y}, Vector2{.x = x + long_, .y = y}, 17.0F * depth, shade);
        flatCapsule(Vector2{.x = x - long_ * 0.5F, .y = y - 20.0F * depth}, Vector2{.x = x + long_ * 0.35F, .y = y - 20.0F * depth}, 15.0F * depth, shade);
    }

    drawLaunchSmoke(ground + fall, t - launchIgnition);
    // The burn: three flat shades, longest in the climb.
    const float burn = smooth((t - launchIgnition) / 1.2F) * (1.0F - smooth((p - 0.75F) / 0.5F));
    if (burn > 0)
    {
        const Vector2 ship = game.run.player.position;
        const float r = game.run.player.radius * shipDrawScale;
        const float reach = r * (1.8F + 3.6F * smooth(p * 5.0F)) * burn * (1.0F + 0.07F * std::sin(t * 61.0F));
        const float tail = ship.y + r * 0.7F;
        const std::array<std::pair<float, Color>, 3> shades{std::pair{1.0F, Fade(Palette::Charge, 0.55F)}, std::pair{0.68F, Palette::Charge}, std::pair{0.38F, Palette::Crit}};
        for (const auto& [share, shade] : shades)
        {
            const float w = r * 0.42F * (0.5F + 0.5F * share);
            DrawEllipse(static_cast<int32_t>(ship.x), static_cast<int32_t>(tail), w, w * 0.6F, shade);
            flatTriangle(Vector2{.x = ship.x - w, .y = tail}, Vector2{.x = ship.x + w, .y = tail}, Vector2{.x = ship.x, .y = tail + reach * share}, shade);
        }
    }
    drawShip(game);
    DrawRectangleV(Vector2{.x = -width, .y = -height}, Vector2{.x = width * 2, .y = height * 2}, Fade(BLACK, 1.0F - smooth(t / 1.4F)));
}

void drawEndingScene(const Game& game)
{
    const float t = game.run.endingTimer;
    const auto width = static_cast<float>(game.resources.screenWidth);
    const auto height = static_cast<float>(game.resources.screenHeight);
    drawChaseBackdrop(game);

    // The coordinates: a course laid out plate by plate to a small blue mark, and a ring round it.
    const float plot = smooth((t - 15.0F) / 2.2F);
    const float used = smooth((t - endingGo) / 0.7F);
    if (plot > 0 && used < 1.0F)
    {
        const Vector2 mark{.x = width * 0.38F, .y = 0};
        constexpr int32_t plates = 24;
        for (int32_t i = 1; i < plates; i++)
        {
            const float f = static_cast<float>(i) / plates;
            const float in = smooth((plot * 1.3F - f) / 0.12F) * (1.0F - used);
            DrawPoly(Vector2{.x = Lerp(-0.18F * width + 70.0F, mark.x - 46.0F, f), .y = 0}, 4, 6.0F * in, 0, Fade(Palette::Shield, 0.8F));
        }
        const float shown = smooth((plot - 0.75F) / 0.25F) * (1.0F - used);
        DrawCircleV(mark, 11.0F * shown, ColorLerp(ocean, WHITE, 0.25F));
        plateRing(mark, 24.0F * shown, 29.0F * shown, 3, t * 60.0F, 36.0F, Palette::Shield);
        plateRing(mark, 36.0F * shown, 39.0F * shown, 2, t * -40.0F, 80.0F, Fade(Palette::Shield, 0.6F));
    }

    const float home = smooth((t - endingEarth) / 3.2F);
    if (home > 0)
    {
        drawEarth(Vector2{.x = 0, .y = height * Lerp(1.95F, 1.18F, home)}, height * 1.1F, 0.9F);
    }
    if (t < endingGo + 2.0F)
    {
        drawShip(game);
    }
    // out of the flash the chase ended in
    DrawRectangleV(Vector2{.x = -width, .y = -height}, Vector2{.x = width * 2, .y = height * 2}, Fade(Palette::Crit, 1.0F - smooth(t / 1.8F)));
}

struct HudSize
{
    int32_t width, height;
};

auto hudSize(const Game& game) -> HudSize
{
    return HudSize{.width = static_cast<int32_t>(static_cast<float>(game.resources.screenWidth) / hudScale(game)),
                   .height = static_cast<int32_t>(static_cast<float>(game.resources.screenHeight) / hudScale(game))};
}

void drawScenesLine(const Game& game, std::span<const StoryLine> lines, float timer, const char* hint)
{
    if (const StoryLine* line = storyLineAt(lines, timer); line != nullptr && line->text[0] != '\0')
    {
        drawComms(game, line->text, timer - line->at, line->signal, line->wait ? hint : "");
    }
}
} // namespace

// Control on the radio: a flat panel, and beside the words a broken ring that turns, with the voice
// moving inside it. The words come at the pace of speech. As the signal goes (1 .. 0) the ring
// comes apart and letters drop out.
void drawComms(const Game& game, const std::string& text, float age, float signal, const char* hint)
{
    const auto [width, height] = hudSize(game);
    const auto t = static_cast<float>(GetTime());
    constexpr int32_t size = 22;
    constexpr int32_t lineStep = 30;
    constexpr int32_t pad = 24;
    constexpr float under = 0.085F; // of the height: clear of the letterbox bars
    constexpr int32_t face = 92; // the ring's column
    constexpr int32_t header = 24;

    std::vector<std::string> lines{""};
    std::vector<std::string> spoken{""};
    const auto said = static_cast<size_t>(std::max(0.0F, age) * commsLettersPerSecond);
    const float tick = std::floor(t * 9.0F);
    for (size_t i = 0; i < text.size(); i++)
    {
        const char letter = text.at(i);
        if (letter == '\n')
        {
            lines.emplace_back();
            spoken.emplace_back();
            continue;
        }
        lines.back() += letter;
        if (i < said)
        {
            const bool lost = letter != ' ' && hashNoise(static_cast<float>(i) * 3.7F + tick) > signal + 0.12F;
            const char noise = i % 2 == 0 ? '.' : '-';
            spoken.back() += lost ? noise : letter;
        }
    }
    int32_t widest = 0;
    for (const auto& line : lines)
    {
        widest = std::max(widest, measureText(game, line.c_str(), size));
    }
    const bool hinted = hint[0] != '\0';
    const int32_t boxW = std::min(width - 32, face + widest + pad);
    const int32_t boxH = std::max(96, pad + header + static_cast<int32_t>(lines.size()) * lineStep + (hinted ? 22 : 0) + pad / 2);
    const int32_t x = (width - boxW) / 2;
    const int32_t y = height - boxH - static_cast<int32_t>(static_cast<float>(height) * under);
    const float in = easeOutCubic(age / 0.25F);
    DrawRectangle(x, y, boxW, boxH, Fade(Palette::StructDark, 0.92F * in));
    DrawRectangle(x, y, face - 16, boxH, Fade(Palette::StructMid, 0.35F * in));

    const Vector2 ring{.x = static_cast<float>(x) + (face - 16) / 2.0F, .y = static_cast<float>(y) + static_cast<float>(boxH) / 2.0F};
    const Color voice = ColorLerp(Palette::StructLight, Palette::Charge, signal);
    const float apart = 1.0F - signal;
    plateRing(ring, 25.0F, 29.0F, 4, t * 50.0F, 20.0F + 50.0F * apart, Fade(voice, in));
    plateRing(ring, 19.0F, 21.5F, 3, t * -80.0F, 40.0F + 60.0F * apart, Fade(voice, 0.55F * in));
    const bool talking = said < text.size();
    for (int32_t i = -2; i <= 2; i++)
    {
        const auto k = static_cast<float>(i);
        const float wave = talking ? 0.35F + 0.65F * std::abs(std::sin(t * (9.0F + k * 1.7F) + k * 2.0F)) : 0.18F;
        const float bar = (13.0F - 2.5F * std::abs(k)) * wave;
        DrawRectangleRec(Rectangle{.x = ring.x + k * 5.5F - 1.5F, .y = ring.y - bar, .width = 3.0F, .height = bar * 2.0F}, Fade(voice, in));
    }

    const int32_t left = x + face;
    drawText(game, signal > 0.4F ? "CONTROL" : "NO SIGNAL", left, y + pad / 2 + 2, 14, Fade(voice, 0.9F * in));
    for (size_t i = 0; i < spoken.size(); i++)
    {
        drawText(game, spoken.at(i).c_str(), left, y + pad / 2 + header + static_cast<int32_t>(i) * lineStep, size, Fade(ColorLerp(Palette::StructLight, WHITE, 0.45F), in));
    }
    if (hinted)
    {
        drawText(game, hint, left, y + boxH - 24, 14, Fade(Palette::StructLight, 0.6F * in));
    }
}

void drawStoryScene(const Game& game)
{
    // Over a bright sky the target's own alpha must stay whole, or everything see-through goes grey.
    rlSetBlendFactorsSeparate(RL_SRC_ALPHA, RL_ONE_MINUS_SRC_ALPHA, RL_ONE, RL_ONE_MINUS_SRC_ALPHA, RL_FUNC_ADD, RL_FUNC_ADD);
    BeginBlendMode(BLEND_CUSTOM_SEPARATE);
    game.state == GameState::STORY ? drawLaunch(game) : drawEndingScene(game);
    EndBlendMode();
}

void drawStoryHud(const Game& game)
{
    const auto [width, height] = hudSize(game);
    if (game.state == GameState::STORY)
    {
        drawScenesLine(game, launchLines, game.story.timer, "Enter or click to continue");
        const char* skip = touchInputActive(game) ? "" : "Esc to skip";
        drawText(game, skip, width - measureText(game, skip, 14) - 22, 20, 14, Fade(Palette::StructLight, 0.6F));
        return;
    }
    const float t = game.run.endingTimer;
    if (t < endingThanks)
    {
        drawScenesLine(game, endingLines, t, "Enter or click to continue");
        return;
    }
    const float in = smooth((t - endingThanks) / 1.6F);
    const auto centred = [&](const char* text, int32_t y, int32_t size, Color color) { drawText(game, text, (width - measureText(game, text, size)) / 2, y, size, color); };
    centred("Thank you for playing this game.", height / 3, 26, Fade(WHITE, in));
    centred("Never go to space alone.", height / 3 + 40, 26, Fade(WHITE, in));
    centred("click to continue", height / 3 + 92, 16, Fade(Palette::StructLight, in * (0.6F + 0.4F * std::sin(t * 3.0F))));
}

// Home, small and far behind the ship for as long as the tutorial lasts.
void drawTutorialEarth(const Game& game)
{
    const Vector2 ship = game.run.player.position;
    const Vector2 moved = Vector2Scale(Vector2Subtract(ship, game.tutorial.home), 0.05F);
    const auto height = static_cast<float>(game.resources.screenHeight);
    drawEarth(Vector2{.x = ship.x + static_cast<float>(game.resources.screenWidth) * earthRest.x - moved.x, .y = ship.y + height * earthRest.y - moved.y},
              height * earthRestRadius, earthRestStrength);
}

// The holes things come out of, and at the end the tentacle: under the ship.
void drawTutorialTears(const Game& game)
{
    const auto& tutorial = game.tutorial;
    for (const auto& tear : tutorial.tears)
    {
        if (tear.age < tear.life)
        {
            drawBanishedPortal(tear.at, std::min(smooth(tear.age / 0.6F), smooth((tear.life - tear.age) / 0.5F)), tear.radius);
        }
    }
    if (tutorial.step != TutorialStep::Taken || tutorial.timer < takenReach)
    {
        return;
    }
    const float t = tutorial.timer;
    const Vector2 portal = Vector2Add(tutorial.start, takenPortal);
    const Vector2 ship = game.run.player.position;
    if (t < takenGone)
    {
        // out of the hole, round the ship, and taut once it pulls
        const float out = smooth((t - takenReach) / (takenGrab - takenReach));
        const float slack = 1.0F - smooth((t - takenGrab) / 0.8F);
        const Vector2 tip = Vector2Lerp(portal, ship, out);
        drawBanishedArm(banishedReachArm(portal, tip, 150.0F * slack * std::sin(out * 2.6F), 6.0F + 10.0F * slack, 5.0F), 40.0F, 13.0F, banishedTendril);
        DrawCircleV(portal, 30.0F, BLACK); // its root is lost in the hole
    }
}

// Its grip, over the ship.
void drawTutorialGrip(const Game& game)
{
    const float t = game.tutorial.timer;
    if (game.tutorial.step != TutorialStep::Taken || t < takenGrab || t > takenGone)
    {
        return;
    }
    const float r = game.run.player.radius * shipDrawScale;
    const float close = smooth((t - takenGrab) / 0.3F);
    const Vector2 ship = game.run.player.position;
    plateRing(ship, r * Lerp(2.2F, 1.0F, close), r * Lerp(2.6F, 1.28F, close), 3, t * 200.0F, 34.0F, banishedTendril);
    plateRing(ship, r * Lerp(2.9F, 1.4F, close), r * Lerp(3.1F, 1.54F, close), 2, t * -140.0F, 80.0F, banishedBone);
}

// The ship is taken: no HUD, only Control, then the dark.
void drawTakenHud(const Game& game)
{
    const auto [width, height] = hudSize(game);
    const float t = game.tutorial.timer;
    const auto bar = static_cast<int32_t>(static_cast<float>(height) * 0.07F * easeOutCubic((t - takenTear) / 0.5F));
    DrawRectangle(0, 0, width, bar, BLACK);
    DrawRectangle(0, height - bar, width, bar, BLACK);
    DrawRectangle(0, 0, width, height, Fade(BLACK, smooth((t - takenGone) / (takenBlack - takenGone))));
    if (t < takenEnd - 0.6F)
    {
        drawScenesLine(game, takenLines, t, "");
    }
}
} // namespace DrawDetail
