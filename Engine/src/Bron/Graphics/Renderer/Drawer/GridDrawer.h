#pragma once

#include "Bron/Core/Core.h"
#include "Bron/Core/Logger.h"
#include "Bron/Core/Profiling.h"

#include "Bron/Graphics/CameraView.h"

#include "glm/glm.hpp"

namespace bron {
struct GridSettings {
	float cell_size = 1.0f;
	/// Every Nth line is a primary line, and each level of detail is this factor coarser.
	float primary_every = 10.0f;
	/// A multiple of the camera's height above the plane.
	float view_distance = 25.0f;

	glm::vec3 line_color{0.35f, 0.35f, 0.35f};
	glm::vec3 primary_line_color{0.6f, 0.6f, 0.6f};

	glm::vec3 x_axis_color{0.85f, 0.25f, 0.3f};
	glm::vec3 z_axis_color{0.25f, 0.45f, 0.85f};
	bool draw_axes = true;
};

/// The infinite grid on the XZ plane. A single screen-filling quad is drawn, and each
/// fragment intersects its view ray with y = 0, so there is no grid geometry.
/// Writes gl_FragDepth, so it depth-tests against the scene.
class BR_API GridDrawer {
public:
	static void Init();
	static void Draw(const CameraView& view);
	static GridSettings& Settings();
};
} // namespace bron
