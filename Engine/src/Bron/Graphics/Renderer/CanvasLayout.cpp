#include "CanvasLayout.h"

#include "TextLayout.h"
#include "Bron/Scene/AssetManager.h"

#include <glm/gtc/matrix_transform.hpp>

namespace bron {
namespace {
// 'parent_rect' is in the space 'parent_transform' maps from: the parent's own, before its
// scale and rotation, which is the space this entity's anchors are measured in.
void LayoutNode(const Scene& scene, const entt::entity entity, const Box2D& parent_rect,
				const glm::mat4& parent_transform, std::vector<QuadPrimitive>& out) {
	if (!scene.reg.get<VisibilityComponent>(entity).visible)
		return;

	// Something that isn't 2D, hung under a canvas: there is no rect to lay its children out in.
	const RectTransformComponent* rect_transform = scene.reg.try_get<RectTransformComponent>(entity);
	if (rect_transform == nullptr)
		return;

	const Box2D rect = rect_transform->Rect(parent_rect);
	const glm::mat4 transform = parent_transform * rect_transform->Local(rect);
	const i32 entity_id = static_cast<i32>(entity);

	if (const Box2DComponent* box = scene.reg.try_get<Box2DComponent>(entity)) {
		const glm::mat4 placement =
				glm::scale(glm::translate(transform, glm::vec3(rect.min, 0.0f)), glm::vec3(rect.max - rect.min, 1.0f));
		out.push_back(QuadPrimitive{.transform = placement,
									.color = box->color,
									.texture = nullptr,
									.uv_rect = {0.0f, 0.0f, 1.0f, 1.0f},
									.entity_id = entity_id});
	}

	if (const Text2DComponent* text = scene.reg.try_get<Text2DComponent>(entity)) {
		// Null for a deleted font, or a memory-only one from a previous session.
		const Ref<assets::FontAsset> font = assets::AssetManager::Instance().Get<assets::FontAsset>(text->font);
		if (font != nullptr) {
			// The first baseline sits one line below the top-left corner.
			const glm::vec3 start(rect.min.x, rect.max.y - text->font_size, 0.0f);
			const std::vector<QuadPrimitive> glyphs = TextLayout::Layout(
					text->text, *font, text->font_size, text->color, glm::translate(transform, start), entity_id);
			out.insert(out.end(), glyphs.begin(), glyphs.end());
		}
	}

	for (const entt::entity child: scene.reg.get<HierarchyComponent>(entity).children)
		LayoutNode(scene, child, rect, transform, out);
}
} // namespace

std::vector<QuadPrimitive> CanvasLayout::Layout(const Scene& scene, const entt::entity canvas, const glm::vec2 size,
												const glm::mat4& transform) {
	const Box2D root{.min = {0.0f, 0.0f}, .max = size};

	std::vector<QuadPrimitive> quads;
	for (const entt::entity child: scene.reg.get<HierarchyComponent>(canvas).children)
		LayoutNode(scene, child, root, transform, quads);
	return quads;
}
} // namespace bron
