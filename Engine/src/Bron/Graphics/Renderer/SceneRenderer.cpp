#include "SceneRenderer.h"

#include "CanvasLayout.h"
#include "Command.h"
#include "RenderingPrimitives.h"
#include "Drawer/MeshDrawer.h"
#include "Drawer/QuadBatcher.h"
#include "Drawer/LineBatcher.h"
#include "Bron/Graphics/Phong/PhongMaterial.h"
#include "Bron/Scene/AssetManager.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <vector>

namespace bron {
namespace {
// Not an asset, so nothing can point at it: it only makes a missing material visible.
Ref<MaterialBase> missing_material;

MaterialBase* ResolveMaterial(const assets::AssetHandle& handle) {
	const Ref<assets::MaterialAsset> material = assets::AssetManager::Instance().Get<assets::MaterialAsset>(handle);
	return material ? material->material.get() : missing_material.get();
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

	DrawWorld(scene, view);
	DrawScreen(scene, target_size);
}

void SceneRenderer::DrawWorld(Scene& scene, const CameraView& view) {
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

	QuadBatcher::Begin(view, DepthMode::kOff);
	for (const auto [entity, canvas]: scene.reg.view<const CanvasComponent>().each()) {
		if (canvas.mode != CanvasComponent::Mode::kWorldSpace || !scene.IsVisible(entity))
			continue;

		const glm::mat4 pixels_to_world =
				glm::scale(scene.WorldTransform(entity), glm::vec3(1.0f / canvas.pixels_per_unit));
		for (const QuadPrimitive& quad: CanvasLayout::Layout(scene, entity, canvas.reference_size, pixels_to_world))
			QuadBatcher::Submit(quad);
	}
	QuadBatcher::End();
}

void SceneRenderer::DrawScreen(Scene& scene, const glm::vec2 target_size) {
	std::vector<entt::entity> canvases;
	for (const auto [entity, canvas]: scene.reg.view<const CanvasComponent>().each()) {
		if (canvas.mode == CanvasComponent::Mode::kScreenSpace && scene.IsVisible(entity))
			canvases.push_back(entity);
	}

	// Stable, so canvases sharing a sort_order keep one order from frame to frame.
	std::ranges::stable_sort(canvases, {},
							 [&](const entt::entity e) { return scene.reg.get<CanvasComponent>(e).sort_order; });

	QuadBatcher::Begin(target_size);
	for (const entt::entity entity: canvases) {
		const CanvasComponent& canvas = scene.reg.get<CanvasComponent>(entity);

		// The tighter axis sets the scale, so the whole reference size always fits. The other axis
		// gets the leftover room as extra canvas, so anchors reach the real edges of the screen.
		const glm::vec2 reference = canvas.reference_size;
		const float scale = reference.x > 0.0f && reference.y > 0.0f
									? std::min(target_size.x / reference.x, target_size.y / reference.y)
									: 1.0f;
		if (scale <= 0.0f)
			continue;

		const glm::mat4 scaling = glm::scale(glm::mat4(1.0f), glm::vec3(scale, scale, 1.0f));
		for (const QuadPrimitive& quad: CanvasLayout::Layout(scene, entity, target_size / scale, scaling))
			QuadBatcher::Submit(quad);
	}
	QuadBatcher::End();
}
} // namespace bron
