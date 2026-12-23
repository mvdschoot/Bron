#pragma once

#include "Bron/Scene/Scene.h"

#include <glm/glm.hpp>

#include <vector>

namespace bron {
struct LayoutElement {
	entt::entity entity;
	Box2D rect;
	glm::mat4 transform;
};

class CanvasLayout {
public:
	static std::vector<LayoutElement> LayoutScreenSpaceCanvases(Scene& scene, glm::vec2 target_size);

	static std::vector<LayoutElement> LayoutSingleCanvas(const Scene& scene, entt::entity canvas, glm::vec2 size,
														 const glm::mat4& transform);
};
} // namespace bron
