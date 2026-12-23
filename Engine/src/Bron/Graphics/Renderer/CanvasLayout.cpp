#include "CanvasLayout.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>

namespace bron {
namespace {
// 'parent_rect' is in the space 'parent_transform' maps from: the parent's own, before its
// scale and rotation, which is the space this entity's anchors are measured in.
void LayoutNode(const Scene& scene, const entt::entity entity, const Box2D& parent_rect,
				const glm::mat4& parent_transform, std::vector<LayoutElement>& out) {
	if (!scene.reg.get<VisibilityComponent>(entity).visible)
		return;

	// Something that isn't 2D, hung under a canvas: there is no rect to lay its children out in.
	const RectTransformComponent* rect_transform = scene.reg.try_get<RectTransformComponent>(entity);
	if (rect_transform == nullptr)
		return;

	const Box2D rect = rect_transform->Rect(parent_rect);
	const glm::mat4 transform = parent_transform * rect_transform->Local(rect);
	out.push_back(LayoutElement{.entity = entity, .rect = rect, .transform = transform});

	for (const entt::entity child: scene.reg.get<HierarchyComponent>(entity).children)
		LayoutNode(scene, child, rect, transform, out);
}

void AppendCanvas(const Scene& scene, const entt::entity canvas, const glm::vec2 size, const glm::mat4& transform,
				  std::vector<LayoutElement>& out) {
	const Box2D root{.min = {0.0f, 0.0f}, .max = size};
	for (const entt::entity child: scene.reg.get<HierarchyComponent>(canvas).children)
		LayoutNode(scene, child, root, transform, out);
}
} // namespace

std::vector<LayoutElement> CanvasLayout::LayoutScreenSpaceCanvases(Scene& scene, const glm::vec2 target_size) {
	std::vector<entt::entity> canvases;
	for (const auto [entity, canvas]: scene.reg.view<const CanvasComponent>().each()) {
		if (canvas.mode == CanvasComponent::Mode::kScreenSpace && scene.IsVisible(entity))
			canvases.push_back(entity);
	}

	// Stable, so canvases sharing a sort_order keep one order from frame to frame.
	std::ranges::stable_sort(canvases, {},
							 [&](const entt::entity e) { return scene.reg.get<CanvasComponent>(e).sort_order; });

	std::vector<LayoutElement> elements;
	for (const entt::entity entity: canvases) {
		const glm::vec2 reference = scene.reg.get<CanvasComponent>(entity).reference_size;
		const float scale = reference.x > 0.0f && reference.y > 0.0f
									? std::min(target_size.x / reference.x, target_size.y / reference.y)
									: 1.0f;
		if (scale <= 0.0f)
			continue;

		const glm::mat4 scaling = glm::scale(glm::mat4(1.0f), glm::vec3(scale, scale, 1.0f));
		AppendCanvas(scene, entity, target_size / scale, scaling, elements);
	}
	return elements;
}

std::vector<LayoutElement> CanvasLayout::LayoutSingleCanvas(const Scene& scene, const entt::entity canvas,
															const glm::vec2 size, const glm::mat4& transform) {
	std::vector<LayoutElement> elements;
	AppendCanvas(scene, canvas, size, transform, elements);
	return elements;
}
} // namespace bron
