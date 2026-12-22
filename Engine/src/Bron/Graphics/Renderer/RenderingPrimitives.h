#pragma once
#include "Bron/Core/Core.h"
#include "Bron/Scene/Asset.h"

namespace bron {
struct MeshPrimitive {
	const assets::MeshAsset* mesh;
	MaterialBase* material;
	glm::mat4 transform;
	i32 entity_id;
};

struct QuadPrimitive {
	glm::mat4 transform;
	glm::vec4 color;
	Texture* texture;
	glm::vec4 uv_rect{0, 0, 1, 1}; /// {x, y, width, height}
	i32 entity_id;
};

struct LinePrimitive {
	glm::vec3 a;
	glm::vec3 b;
	glm::vec4 color;
	float thickness_px;
	i32 entity_id;
};

struct OutlinePrimitive {
	const assets::MeshAsset* mesh;
	glm::mat4 transform;
	glm::vec4 color;
	float width;
	i32 entity_id;
};

struct PointLightPrimitive {
	glm::vec3 position;
	glm::vec3 color;
};
} // namespace bron
