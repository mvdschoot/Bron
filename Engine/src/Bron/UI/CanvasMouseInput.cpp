#include "CanvasMouseInput.h"

#include "Bron/Graphics/Renderer/CanvasLayout.h"
#include "Bron/Graphics/Renderer/TextLayout.h"
#include "Bron/Scene/AssetManager.h"
#include "Bron/Scripting/LuaManager.h"

#include <vector>

namespace bron {
namespace {
bool IsWholeRectHit(const Scene& scene, const entt::entity entity) {
	return scene.reg.all_of<Box2DComponent>(entity) || !scene.reg.any_of<Text2DComponent, Line2DComponent>(entity);
}

std::vector<Box2D> TextLineRects(const Text2DComponent& text, const Box2D& element_rect) {
	const Ref<assets::FontAsset> font = assets::AssetManager::Instance().Get<assets::FontAsset>(text.font);
	if (font == nullptr)
		return {};

	return TextLayout::Build(text.text, *font, text.font_size, element_rect).lines;
}
} // namespace

void SubmitScreenSpaceCanvases(Scene& scene, const glm::vec2 target_size, MouseTarget& owner, MouseInteraction& mouse,
							   const std::function<bool(const Scene&, entt::entity)>& filter) {
	for (const LayoutElement& element: CanvasLayout::LayoutScreenSpaceCanvases(scene, target_size)) {
		if (!filter(scene, element.entity))
			continue;

		const u32 id = static_cast<u32>(element.entity);
		if (IsWholeRectHit(scene, element.entity)) {
			mouse.SubmitRect(owner, id, element.rect, element.transform);
			continue;
		}

		if (const Line2DComponent* line = scene.reg.try_get<Line2DComponent>(element.entity)) {
			constexpr Box2D kUnitSquare{.min = {0.0f, 0.0f}, .max = {1.0f, 1.0f}};
			mouse.SubmitRect(owner, id, kUnitSquare, element.transform * line->UnitSquareToLine(element.rect));
		}

		if (const Text2DComponent* text = scene.reg.try_get<Text2DComponent>(element.entity)) {
			for (const Box2D& text_line: TextLineRects(*text, element.rect))
				mouse.SubmitRect(owner, id, text_line, element.transform);
		}
	}
}

bool IsClickable(const Scene& scene, const entt::entity entity) {
	const Box2DComponent* box = scene.reg.try_get<Box2DComponent>(entity);
	return (box != nullptr && box->blocks_mouse) || scene.lua_manager->HasOnPress(entity);
}
} // namespace bron
