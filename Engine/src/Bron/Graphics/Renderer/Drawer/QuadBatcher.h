#pragma once

#include "Bron/Core/Core.h"
#include "Bron/Graphics/CameraView.h"

#include <glm/glm.hpp>

namespace bron {
struct QuadPrimitive;

enum class DepthMode : u8 {
	/// Drawn over everything, as screen-space 2D is.
	kOff,
	/// Hidden by what was drawn before it, without hiding what comes after: world canvases
	/// drawn after the opaque meshes.
	kTestOnly,
};

class BR_API QuadBatcher {
public:
	struct Statistics {
		u32 draw_calls = 0;
		u32 quads = 0;
	};

	static void Init();

	/// World space, seen through 'view'.
	static void Begin(const CameraView& view, DepthMode depth);
	/// Pixels over the whole target, (0, 0) being its bottom-left corner. No depth test.
	static void Begin(glm::vec2 target_size);
	static void Submit(const QuadPrimitive& quad);
	static void End();

	/// Counts since the last ResetStatistics, over every Begin/End pair.
	static const Statistics& GetStatistics();
	static void ResetStatistics();

private:
	static void Flush();
};
} // namespace bron
