#include "SceneRenderer.h"

#include "CanvasLayout.h"
#include "Command.h"
#include "RenderingPrimitives.h"
#include "TextLayout.h"
#include "Drawer/MeshDrawer.h"
#include "Drawer/QuadBatcher.h"
#include "Drawer/LineBatcher.h"
#include "Bron/Graphics/Phong/PhongMaterial.h"
#include "Bron/Scene/AssetManager.h"

#include <glm/gtc/matrix_transform.hpp>

#include <vector>

namespace bron {
namespace {
// Not an asset, so nothing can point at it: it only makes a missing material visible.
Ref<MaterialBase> missing_material;

MaterialBase* ResolveMaterial(const assets::AssetHandle& handle) {
	const Ref<assets::MaterialAsset> material = assets::AssetManager::Instance().Get<assets::MaterialAsset>(handle);
	return material ? material->material.get() : missing_material.get();
}

glm::mat4 Placement(const glm::mat4& transform, const Box2D& rect) {
	return glm::scale(glm::translate(transform, glm::vec3(rect.min, 0.0f)), glm::vec3(rect.max - rect.min, 1.0f));
}

std::vector<QuadPrimitive> ToQuads(const Scene& scene, const std::vector<LayoutElement>& elements) {
	std::vector<QuadPrimitive> quads;
	for (const auto& [entity, rect, transform]: elements) {
		const i32 entity_id = static_cast<i32>(entity);

		if (const Box2DComponent* box = scene.reg.try_get<Box2DComponent>(entity)) {
			quads.push_back(QuadPrimitive{.transform = Placement(transform, rect),
										  .color = box->color,
										  .texture = nullptr,
										  .uv_rect = {0.0f, 0.0f, 1.0f, 1.0f},
										  .entity_id = entity_id});
		}

		// Not through LineBatcher: that would take the line out of the canvas's draw order.
		if (const Line2DComponent* line = scene.reg.try_get<Line2DComponent>(entity)) {
			quads.push_back(QuadPrimitive{.transform = transform * line->UnitSquareToLine(rect),
										  .color = line->color,
										  .texture = nullptr,
										  .uv_rect = {0.0f, 0.0f, 1.0f, 1.0f},
										  .entity_id = entity_id});
		}

		if (const Text2DComponent* text = scene.reg.try_get<Text2DComponent>(entity)) {
			// Null for a deleted font, or a memory-only one from a previous session.
			const Ref<assets::FontAsset> font = assets::AssetManager::Instance().Get<assets::FontAsset>(text->font);
			if (font == nullptr)
				continue;

			const glm::vec2 atlas_size(font->texture->GetWidth(), font->texture->GetHeight());
			for (const LayoutGlyph& glyph: TextLayout::Build(text->text, *font, text->font_size, rect).glyphs) {
				quads.push_back(
						QuadPrimitive{.transform = Placement(transform, glyph.rect),
									  .color = text->color,
									  .texture = font->texture.get(),
									  .uv_rect = glm::vec4(glyph.atlas_location) / glm::vec4(atlas_size, atlas_size),
									  .entity_id = entity_id});
			}
		}
	}
	return quads;
}
} // namespace

void SceneRenderer::Init() {
	MeshDrawer::Init();
	QuadBatcher::Init();
	LineBatcher::Init();

	const Ref<PhongMaterial> missing = CreateRef<PhongMaterial>();
	missing->Set(PhongMaterialVariables::kDiffuse, glm::vec3(1.0f, 0.0f, 1.0f));
	missing->Set(PhongMaterialVariables::kSpecular, glm::vec3(0.0f));
	missing->Set(PhongMaterialVariables::kShininess, 1.0f);
	missing->Set(PhongMaterialVariables::kShininessStrength, 0.0f);
	missing->Set(PhongMaterialVariables::kAmbientFactor, 0.5f);
	missing_material = missing;
}

void SceneRenderer::Draw(Scene& scene, const CameraView& view, const glm::vec2 target_size) {
	BR_PROFILE_FUNCTION();

	DrawWorld(scene, view, target_size);
	DrawScreen(scene, target_size);
}

void SceneRenderer::DrawWorld(Scene& scene, const CameraView& view, const glm::vec2 target_size) {
	MeshDrawer::Begin(view);

	for (auto [entity, light]: scene.reg.view<PointLightComponent>().each())
		MeshDrawer::Submit(PointLightPrimitive{glm::vec3(scene.WorldTransform(entity)[3]), light.color});

	for (auto [entity, component]: scene.reg.view<MeshMaterialComponent>().each()) {
		if (!scene.IsVisible(entity))
			continue;

		// Null for a deleted model file, or a memory-only asset from a previous session.
		const Ref<assets::MeshAsset> mesh = assets::AssetManager::Instance().Get<assets::MeshAsset>(component.mesh);
		if (mesh == nullptr)
			continue;

		MeshDrawer::Submit(MeshPrimitive{mesh.get(), ResolveMaterial(component.material), scene.WorldTransform(entity),
										 static_cast<i32>(entity)});
	}

	MeshDrawer::End();

	LineBatcher::Begin(view, target_size, DepthMode::kTestAndWrite);
	for (auto [entity, line]: scene.reg.view<Line3DComponent>().each()) {
		if (!scene.IsVisible(entity))
			continue;

		const glm::mat4 transform = scene.WorldTransform(entity);
		LineBatcher::Submit(LinePrimitive{.a = glm::vec3(transform * glm::vec4(line.start, 1.0f)),
										  .b = glm::vec3(transform * glm::vec4(line.end, 1.0f)),
										  .color = line.color,
										  .thickness_px = line.thickness_px,
										  .entity_id = static_cast<i32>(entity)});
	}
	LineBatcher::End();

	QuadBatcher::Begin(view, DepthMode::kOff);
	for (const auto [entity, canvas]: scene.reg.view<const CanvasComponent>().each()) {
		if (canvas.mode != CanvasComponent::Mode::kWorldSpace || !scene.IsVisible(entity))
			continue;

		const glm::mat4 pixels_to_world =
				glm::scale(scene.WorldTransform(entity), glm::vec3(1.0f / canvas.pixels_per_unit));
		const std::vector<LayoutElement> elements =
				CanvasLayout::LayoutSingleCanvas(scene, entity, canvas.reference_size, pixels_to_world);
		for (const QuadPrimitive& quad: ToQuads(scene, elements))
			QuadBatcher::Submit(quad);
	}
	QuadBatcher::End();
}

void SceneRenderer::DrawScreen(Scene& scene, const glm::vec2 target_size) {
	QuadBatcher::Begin(target_size);
	for (const QuadPrimitive& quad: ToQuads(scene, CanvasLayout::LayoutScreenSpaceCanvases(scene, target_size)))
		QuadBatcher::Submit(quad);
	QuadBatcher::End();
}
} // namespace bron
