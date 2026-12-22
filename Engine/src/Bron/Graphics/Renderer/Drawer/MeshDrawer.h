#pragma once
#include "Bron/Core/Core.h"

#include <span>

namespace bron {
struct CameraView;
struct MeshPrimitive;
struct OutlinePrimitive;
struct PointLightPrimitive;

/// Meshes and point lights are collected between Begin and End and drawn in End, sorted by
/// shader, material and mesh. Submit order is not kept.
class BR_API MeshDrawer {
public:
	struct Statistics {
		u32 draw_calls = 0;
		u32 shaders = 0;
		u32 materials = 0;
		u32 meshes = 0;
		u32 uniform_calls = 0;
	};

	static void Init();

	static void Begin(const CameraView& view);
	static void Submit(const MeshPrimitive& mesh);
	static void Submit(const PointLightPrimitive& light);
	static void End();

	/// Reads the depth buffer left by the mesh pass, so call it after End.
	static void DrawOutlines(const CameraView& view, std::span<const OutlinePrimitive> outlines);

	static const Statistics& GetStatistics();
	static void ResetStatistics();
};
} // namespace bron
