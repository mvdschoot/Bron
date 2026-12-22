#pragma once

#include "Bron/Core/Core.h"
#include "Drawer/LineBatcher.h"
#include "Drawer/MeshDrawer.h"
#include "Drawer/QuadBatcher.h"

namespace bron {
/// Counts accumulate until Reset, across every viewport drawn in between.
class BR_API RendererStatistics {
public:
	static void Reset();

	static const MeshDrawer::Statistics& Meshes();
	static const QuadBatcher::Statistics& Quads();
	static const LineBatcher::Statistics& Lines();
};
} // namespace bron
