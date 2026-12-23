#pragma once

#include "raylib.h"
#include <array>

namespace Palette
{
constexpr Color Void{.r = 10, .g = 12, .b = 18, .a = 255};
constexpr Color StructDark{.r = 28, .g = 34, .b = 46, .a = 255};
constexpr Color StructMid{.r = 56, .g = 66, .b = 84, .a = 255};
constexpr Color StructLight{.r = 118, .g = 132, .b = 154, .a = 255};
constexpr Color Haze{.r = 150, .g = 165, .b = 185, .a = 255};

constexpr Color Accent{.r = 196, .g = 58, .b = 58, .a = 255};
// Player ships: a tinted body and one trim colour each, muted to sit together. The darker parts are
// the body leaned toward ShipShade, a dusk violet, so shadows stay coloured rather than grey.
constexpr Color RangerBody{.r = 236, .g = 220, .b = 202, .a = 255}; // ivory
constexpr Color RangerTrim{.r = 208, .g = 100, .b = 74, .a = 255};  // terracotta
constexpr Color InterceptorBody{.r = 146, .g = 168, .b = 200, .a = 255}; // dusk blue
constexpr Color InterceptorTrim{.r = 238, .g = 200, .b = 134, .a = 255}; // pale gold
constexpr Color BastionBody{.r = 176, .g = 200, .b = 182, .a = 255}; // sage
constexpr Color BastionTrim{.r = 60, .g = 126, .b = 124, .a = 255};  // deep pine
constexpr Color ShipShade{.r = 62, .g = 50, .b = 92, .a = 255};
constexpr Color ShipGlass{.r = 34, .g = 32, .b = 62, .a = 255};
constexpr Color AccentDim{.r = 140, .g = 40, .b = 40, .a = 255};

constexpr Color Shield{.r = 150, .g = 180, .b = 200, .a = 255};
constexpr Color Charge{.r = 224, .g = 178, .b = 110, .a = 255};
constexpr Color Crit{.r = 255, .g = 226, .b = 170, .a = 255};

constexpr Color BossIdle{.r = 70, .g = 90, .b = 120, .a = 255};
constexpr Color BossHoming{.r = 150, .g = 95, .b = 55, .a = 255};
constexpr Color BossSpread{.r = 140, .g = 70, .b = 95, .a = 255};
constexpr Color BossBeam{.r = 90, .g = 150, .b = 165, .a = 255};

constexpr Color ElementStatic{.r = 225, .g = 240, .b = 255, .a = 255};
constexpr Color ElementFreeze{.r = 90, .g = 210, .b = 230, .a = 255};
constexpr Color ElementBurn{.r = 230, .g = 120, .b = 40, .a = 255};

constexpr Color Heal{.r = 110, .g = 200, .b = 120, .a = 255};

// Weapon identities: each ship's fire has a darker base tone and a lighter evolved tone.
// Never red: red is danger (docs/design/biomes.md).
constexpr Color RangerGold{.r = 246, .g = 218, .b = 156, .a = 255};
constexpr Color Pink{.r = 238, .g = 172, .b = 192, .a = 255}; // evolved Ranger
constexpr Color Amber{.r = 204, .g = 158, .b = 48, .a = 255};       // Interceptor
constexpr Color YellowLight{.r = 255, .g = 236, .b = 140, .a = 255}; // evolved Interceptor
constexpr Color Teal{.r = 40, .g = 140, .b = 132, .a = 255};        // Bastion
constexpr Color TealLight{.r = 168, .g = 232, .b = 222, .a = 255};  // evolved Bastion
constexpr Color ShieldDeep{.r = 104, .g = 134, .b = 160, .a = 255}; // the other weapons
constexpr Color ShieldLight{.r = 208, .g = 221, .b = 230, .a = 255};

// Enemy bodies. Warm where the backdrop is cold, and always lighter than it.
constexpr Color BruteSteel{.r = 104, .g = 116, .b = 146, .a = 255};
constexpr Color BeltStone{.r = 150, .g = 132, .b = 116, .a = 255};
constexpr Color BeltStoneDim{.r = 118, .g = 106, .b = 98, .a = 255};
constexpr Color BloomRust{.r = 172, .g = 108, .b = 70, .a = 255};
constexpr Color ForgeCrust{.r = 122, .g = 84, .b = 74, .a = 255};

constexpr Color ShatteredBeltAccent{.r = 217, .g = 165, .b = 91, .a = 255}; // amber dust

constexpr Color RustbloomVoid{.r = 7, .g = 14, .b = 16, .a = 255}; // cold, so the warm rust and green in front stand out
constexpr Color RustbloomHaze{.r = 150, .g = 120, .b = 80, .a = 255};
constexpr Color RustbloomAccent{.r = 140, .g = 165, .b = 70, .a = 255};

constexpr Color SolarForgeVoid{.r = 16, .g = 4, .b = 4, .a = 255};
// Solar Forge cave rock (docs/design/biomes.md): flat steps, all darker than anything the player fights,
// and all clearly lighter than SolarForgeVoid, so rock never reads as an open cave.
constexpr Color Basalt{.r = 48, .g = 24, .b = 19, .a = 255};
constexpr Color BasaltCore{.r = 58, .g = 30, .b = 23, .a = 255};
constexpr Color SolarForgeAsh{.r = 122, .g = 100, .b = 88, .a = 255}; // drifting specks: not red, red is danger
constexpr Color MoltenDim{.r = 104, .g = 58, .b = 24, .a = 255};
constexpr Color SolarForgeHaze{.r = 190, .g = 35, .b = 25, .a = 255};
constexpr Color SolarForgeAccent{.r = 225, .g = 15, .b = 15, .a = 255};

constexpr Color PunctumVoid{.r = 6, .g = 6, .b = 10, .a = 255};
constexpr Color PunctumHaze{.r = 200, .g = 150, .b = 230, .a = 255};
constexpr Color PunctumAccent{.r = 230, .g = 200, .b = 60, .a = 255};

constexpr std::array<Color, 3> AmbientDustColors{StructMid, Haze, AccentDim};
constexpr std::array<Color, 2> PunctumDustColors{PunctumHaze, PunctumAccent};
constexpr std::array<Color, 3> ShatteredBeltDustColors{ShatteredBeltAccent, StructMid, StructLight};
constexpr std::array<Color, 3> RustbloomDustColors{RustbloomAccent, RustbloomHaze, StructMid};
}
