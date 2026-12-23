#pragma once

#include "Bron/Scene/Scene.h"

#include <glm/glm.hpp>

namespace bron {
// Screen-space canvases only. 'mouse' is in target pixels, (0, 0) being the bottom-left.
[[nodiscard]] entt::entity HitTest(Scene& scene, glm::vec2 target_size, glm::vec2 mouse);
} // namespace bron
