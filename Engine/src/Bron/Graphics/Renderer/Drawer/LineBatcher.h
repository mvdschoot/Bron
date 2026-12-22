#pragma once

#include "Bron/Core/Core.h"
#include "Bron/Graphics/CameraView.h"
#include "DepthMode.h"

#include <glm/glm.hpp>

namespace bron {
struct LinePrimitive;

/// Lines with a thickness in pixels, drawn in submit order.
class BR_API LineBatcher {
public:
	struct Statistics {
		u32 draw_calls = 0;
		u32 lines = 0;
	};

	static void Init();

	/// 'target_size' is needed to turn the thickness into pixels.
	static void Begin(const CameraView& view, glm::vec2 target_size, DepthMode depth);
	/// In pixels, (0, 0) being the bottom-left corner.
	static void Begin(glm::vec2 target_size);
	static void Submit(const LinePrimitive& line);
	static void End();

	static const Statistics& GetStatistics();
	static void ResetStatistics();

private:
	static void Flush();
};
} // namespace bron
