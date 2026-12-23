#include "HitTest.h"

#include "Bron/Graphics/Renderer/CanvasLayout.h"
#include "Bron/Graphics/Renderer/TextLayout.h"
#include "Bron/Scene/AssetManager.h"

#include <algorithm>
#include <ranges>

namespace bron {
namespace {
bool Contains(const Box2D& box, const glm::vec2 point) {
	return point.x >= box.min.x && point.x < box.max.x && point.y >= box.min.y && point.y < box.max.y;
}

bool HitsText(const Text2DComponent& text, const Box2D& rect, const glm::vec2 point) {
	const Ref<assets::FontAsset> font = assets::AssetManager::Instance().Get<assets::FontAsset>(text.font);
	if (font == nullptr)
		return false;

	const TextLayout layout = TextLayout::Build(text.text, *font, text.font_size, rect);
	return std::ranges::any_of(layout.lines, [&](const Box2D& line) { return Contains(line, point); });
}

bool HitsElement(const Scene& scene, const LayoutElement& element, const glm::vec2 point) {
	const bool has_box = scene.reg.all_of<Box2DComponent>(element.entity);
	if (has_box && Contains(element.rect, point))
		return true;

	const Text2DComponent* text = scene.reg.try_get<Text2DComponent>(element.entity);
	return text != nullptr && HitsText(*text, element.rect, point);
}
} // namespace

entt::entity HitTest(Scene& scene, const glm::vec2 target_size, const glm::vec2 mouse) {
	const std::vector<LayoutElement> elements = CanvasLayout::LayoutScreenSpaceCanvases(scene, target_size);

	for (const LayoutElement& element: std::views::reverse(elements)) {
		// Scaled to nothing, so there is no inverse.
		if (glm::determinant(element.transform) == 0.0f)
			continue;

		const glm::vec2 point(glm::inverse(element.transform) * glm::vec4(mouse, 0.0f, 1.0f));
		if (HitsElement(scene, element, point))
			return element.entity;
	}
	return entt::null;
}
} // namespace bron
