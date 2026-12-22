#pragma once

#include "RenderingPrimitives.h"
#include "Bron/Scene/Scene.h"

#include <glm/glm.hpp>

#include <vector>

namespace bron {
/// Turns one canvas into quads: every Box2DComponent and Text2DComponent under it, laid out
/// by the RectTransformComponents above it.
///
/// Quads come out in draw order: depth first, so a parent comes before its children and a
/// later sibling after an earlier one.
class CanvasLayout {
public:
	/// 'size' is the canvas's rect in canvas pixels; 'transform' maps those pixels to wherever
	/// the canvas is drawn.
	static std::vector<QuadPrimitive> Layout(const Scene& scene, entt::entity canvas, glm::vec2 size,
											 const glm::mat4& transform);
};
} // namespace bron
