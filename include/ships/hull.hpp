#pragma once

#include "raylib.h"
#include <functional>
#include <vector>

// Flat "panel" hull: one silhouette in the ship's tint, wing panels, parts of the body a shade
// darker, and a cockpit notch. Parts are told apart by shade alone: no seams, no outline. All points are in unit space: nose at -Y, scaled by the ship radius.
struct PanelHull
{
    std::vector<Vector2> silhouette;
    std::vector<std::vector<Vector2>> panels;
    std::vector<std::vector<Vector2>> shaded; // body parts drawn a shade darker
    std::vector<Vector2> notch;
    std::vector<Vector3> jets; // x, y, half-width of each exhaust flame's base
};

// Bends a hull as it is drawn: maps a vertex, given the centre of the triangle it belongs to, so a
// warp can either bend the whole hull (ignore the centre) or move each triangle on its own.
struct HullWarp
{
    std::function<Vector2(Vector2 vertex, Vector2 centre)> map;
    bool pieces = false; // the hull is in pieces: triangles only, no jets
};

// With a body colour (alpha > 0) the hull is drawn in it, the wing panels take the tint. With BLANK the tint colours it all.
void drawPanelHull(const PanelHull& hull, Vector2 p, float r, float angle, Color tint, Color body,
                   const HullWarp* warp = nullptr);

// Unit-space helpers for building symmetric hull data.
auto mirrorHalf(const std::vector<Vector2>& rightHalf) -> std::vector<Vector2>;
auto flipX(std::vector<Vector2> points) -> std::vector<Vector2>;
