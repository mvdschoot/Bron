#include "RendererStatistics.h"

namespace bron {
void RendererStatistics::Reset() {
	MeshDrawer::ResetStatistics();
	QuadBatcher::ResetStatistics();
	LineBatcher::ResetStatistics();
}

const MeshDrawer::Statistics& RendererStatistics::Meshes() { return MeshDrawer::GetStatistics(); }

const QuadBatcher::Statistics& RendererStatistics::Quads() { return QuadBatcher::GetStatistics(); }

const LineBatcher::Statistics& RendererStatistics::Lines() { return LineBatcher::GetStatistics(); }
} // namespace bron
