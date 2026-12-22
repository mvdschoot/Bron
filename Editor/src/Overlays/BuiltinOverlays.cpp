#include "Overlays/BuiltinOverlays.h"

#include "Core/DefaultAssets.h"

#include "Bron/Graphics/Renderer/Command.h"
#include "Bron/Graphics/Renderer/Drawer/GridDrawer.h"
#include "Bron/Graphics/Renderer/RenderingPrimitives.h"
#include "Bron/Graphics/Renderer/Drawer/MeshDrawer.h"
#include "Bron/Scene/AssetManager.h"

#include <vector>

namespace bron::editor {
namespace {
// What is selected is not always what is drawn: a loaded model is a parent entity whose
// meshes hang off it as children, and only the children carry geometry. Outlining a
// selection means outlining every mesh underneath it.
void CollectMeshes(Scene& scene, const entt::entity entity, std::vector<entt::entity>& out) {
	if (entity == entt::null)
		return;

	if (scene.reg.all_of<MeshMaterialComponent>(entity))
		out.push_back(entity);

	if (const HierarchyComponent* hierarchy = scene.reg.try_get<HierarchyComponent>(entity)) {
		for (const entt::entity child: hierarchy->children)
			CollectMeshes(scene, child, out);
	}
}
} // namespace

void GridOverlay::DrawWorld(const OverlayContext& context) {
	if (context.editor.state != kEdit)
		return;

	GridDrawer::Draw(context.view);
}

void SelectionOutlineOverlay::DrawWorld(const OverlayContext& context) {
	// The selection is an entity of the edited scene, so it only means something there.
	if (context.playing || context.scene == nullptr)
		return;

	Scene& scene = *context.scene;
	std::vector<entt::entity> meshes;
	CollectMeshes(scene, context.editor.selection, meshes);

	std::vector<OutlinePrimitive> outlines;
	for (const entt::entity entity: meshes) {
		if (!scene.IsVisible(entity))
			continue;

		const auto& component = scene.reg.get<MeshMaterialComponent>(entity);
		const Ref<assets::MeshAsset> mesh = assets::AssetManager::Instance().Get<assets::MeshAsset>(component.mesh);
		if (mesh == nullptr)
			continue;

		outlines.push_back(OutlinePrimitive{
				mesh.get(), scene.WorldTransform(entity), {0.8f, 0.5f, 0.1f, 1.0f}, 0.05f, static_cast<i32>(entity)});
	}

	MeshDrawer::DrawOutlines(context.view, outlines);
}
} // namespace bron::editor
