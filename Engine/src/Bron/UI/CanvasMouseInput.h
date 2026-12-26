#pragma once

#include "Bron/Scene/Scene.h"
#include "Bron/UI/MouseInteraction.h"

#include <glm/glm.hpp>

#include <functional>

namespace bron {
// The ids are entities. 'mouse' has to be in target pixels, (0, 0) being the bottom-left.
void SubmitScreenSpaceCanvases(Scene& scene, glm::vec2 target_size, MouseTarget& owner, MouseInteraction& mouse,
							   const std::function<bool(const Scene&, entt::entity)>& filter);

[[nodiscard]] bool IsClickable(const Scene& scene, entt::entity entity);
} // namespace bron
