#include "CanvasMouseInput.h"

#include "Bron/Graphics/Renderer/CanvasLayout.h"
#include "Bron/Graphics/Renderer/TextLayout.h"
#include "Bron/Scene/AssetManager.h"
#include "Bron/Scripting/LuaManager.h"

#include <vector>

namespace bron {
namespace {
bool DrawsOnlyText(const Scene& scene, const entt::entity entity) {
	return scene.reg.all_of<Text2DComponent>(entity) && !scene.reg.all_of<Box2DComponent>(entity);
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
		if (DrawsOnlyText(scene, element.entity)) {
			const Text2DComponent& text = scene.reg.get<Text2DComponent>(element.entity);
			for (const Box2D& line: TextLineRects(text, element.rect))
				mouse.SubmitRect(owner, id, line, element.transform);
		} else {
			mouse.SubmitRect(owner, id, element.rect, element.transform);
		}
	}
}

bool IsClickable(const Scene& scene, const entt::entity entity) {
	const Box2DComponent* box = scene.reg.try_get<Box2DComponent>(entity);
	return (box != nullptr && box->blocks_mouse) || scene.lua_manager->HasOnPress(entity);
}
} // namespace bron
