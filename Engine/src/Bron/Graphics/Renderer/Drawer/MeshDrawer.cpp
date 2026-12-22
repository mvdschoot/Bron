#include "MeshDrawer.h"

#include "../Command.h"
#include "../RenderingPrimitives.h"
#include "Bron/Graphics/Buffer.h"
#include "Bron/Graphics/CameraView.h"
#include "Bron/Graphics/ShaderRegistry.h"
#include "Bron/Graphics/Texture.h"

#include <algorithm>
#include <array>
#include <numeric>
#include <tuple>
#include <vector>

namespace bron {
namespace {
constexpr u32 kTextureSlots = 32;
// Both have to match the PointLightBlock in the Phong shader.
constexpr u32 kMaxPointLights = 32;
constexpr u32 kPointLightBinding = 0;

// std140 pads a vec3 to 16 bytes.
struct ShaderPointLight {
	glm::vec3 position;
	[[maybe_unused]] float padding0;
	glm::vec3 color;
	[[maybe_unused]] float padding1;
};

struct Data {
	// Hard-coded: every material is drawn with the Phong shader, whatever its shader_name says.
	Ref<Shader> shader;
	Ref<Shader> outline_shader;
	Ref<Texture> white_texture;
	Ref<UniformBuffer> point_light_ubo;

	CameraView view;
	bool in_pass = false;
	std::vector<MeshPrimitive> meshes;
	std::vector<PointLightPrimitive> lights;

	MeshDrawer::Statistics statistics;
} render_data;

auto SortKey(const MeshPrimitive& mesh) { return std::tuple(mesh.material, mesh.mesh); }

void UploadPointLights() {
	std::array<ShaderPointLight, kMaxPointLights> lights{};
	for (usize i = 0; i < render_data.lights.size(); ++i) {
		lights[i].position = render_data.lights[i].position;
		lights[i].color = render_data.lights[i].color;
	}

	render_data.point_light_ubo->SetData(reinterpret_cast<const u8*>(lights.data()), sizeof(lights));
	render_data.point_light_ubo->Bind(kPointLightBinding);
}

void BindShader() {
	const Ref<Shader>& shader = render_data.shader;
	const CameraView& view = render_data.view;

	shader->Bind();
	shader->SetUniformMat4("u_Projection", view.projection);
	shader->SetUniformMat4("u_View", view.view);
	shader->SetUniform3f("u_ViewPos", view.position.x, view.position.y, view.position.z);
	shader->SetUniform1i("u_NumPointLights", static_cast<i32>(render_data.lights.size()));

	render_data.statistics.shaders++;
	render_data.statistics.uniform_calls += 4;
}

void BindMaterial(MaterialBase* material) {
	render_data.white_texture->Bind(0);
	material->Bind(render_data.shader, 1);

	render_data.statistics.materials++;
	render_data.statistics.uniform_calls += material->NumberUniformCalls();
}

void DrawMesh(const MeshPrimitive& mesh) {
	const Ref<Shader>& shader = render_data.shader;
	shader->SetUniformMat4("u_Model", mesh.transform);

	i32 entity_id = mesh.entity_id;
	shader->SetUniform1iv("u_EntityId", &entity_id, 1);

	const Ref<VertexArray>& vao = mesh.mesh->vao;
	Command::DrawIndexed(vao, vao->GetIndexBuffer()->GetCount());

	render_data.statistics.uniform_calls += 2;
	render_data.statistics.draw_calls++;
	render_data.statistics.meshes++;
}
} // namespace

void MeshDrawer::Init() {
	render_data.shader = ShaderRegistry::GetShader(BR_PHONG_SHADER);
	render_data.outline_shader = ShaderRegistry::GetShader(BR_OUTLINE_SHADER);

	render_data.white_texture = Texture2D::Create(1, 1);
	u32 white_pixel = 0xffffffff;
	render_data.white_texture->SetData(&white_pixel, sizeof(u32));

	std::array<i32, kTextureSlots> samplers{};
	std::iota(samplers.begin(), samplers.end(), 0);
	render_data.shader->Bind();
	render_data.shader->SetUniform1iv("u_Textures", samplers.data(), kTextureSlots);

	render_data.point_light_ubo = UniformBuffer::Create(sizeof(ShaderPointLight) * kMaxPointLights, kPointLightBinding);
}

void MeshDrawer::Begin(const CameraView& view) {
	BR_CORE_ASSERT(!render_data.in_pass, "MeshDrawer::Begin called twice without End");
	render_data.in_pass = true;

	render_data.view = view;
	render_data.meshes.clear();
	render_data.lights.clear();

	Command::EnableDepth();
	Command::DisableBlend();
}

void MeshDrawer::Submit(const MeshPrimitive& mesh) {
	BR_CORE_ASSERT(render_data.in_pass, "MeshDrawer::Submit called outside Begin/End");
	BR_CORE_ASSERT(mesh.mesh != nullptr && mesh.material != nullptr, "A MeshPrimitive needs a mesh and a material");

	render_data.meshes.push_back(mesh);
}

void MeshDrawer::Submit(const PointLightPrimitive& light) {
	BR_CORE_ASSERT(render_data.in_pass, "MeshDrawer::Submit called outside Begin/End");

	if (render_data.lights.size() == kMaxPointLights) {
		BR_CORE_WARN("More than {} point lights submitted; the rest are ignored.", kMaxPointLights);
		return;
	}
	render_data.lights.push_back(light);
}

void MeshDrawer::End() {
	BR_PROFILE_FUNCTION();
	BR_CORE_ASSERT(render_data.in_pass, "MeshDrawer::End called without Begin");
	render_data.in_pass = false;

	UploadPointLights();

	auto& meshes = render_data.meshes;
	if (meshes.empty())
		return;

	std::sort(meshes.begin(), meshes.end(),
			  [](const MeshPrimitive& a, const MeshPrimitive& b) { return SortKey(a) < SortKey(b); });

	BindShader();
	const MaterialBase* bound_material = nullptr;

	for (auto run = meshes.begin(); run != meshes.end();) {
		const auto run_end = std::find_if(run, meshes.end(),
										  [&](const MeshPrimitive& mesh) { return SortKey(mesh) != SortKey(*run); });

		if (run->material != bound_material) {
			BindMaterial(run->material);
			bound_material = run->material;
		}

		for (auto it = run; it != run_end; ++it)
			DrawMesh(*it);

		run = run_end;
	}

	meshes.clear();
}

void MeshDrawer::DrawOutlines(const CameraView& view, const std::span<const OutlinePrimitive> outlines) {
	BR_PROFILE_FUNCTION();

	if (outlines.empty())
		return;

	const Ref<Shader>& shader = render_data.outline_shader;
	shader->Bind();
	shader->SetUniformMat4("u_Projection", view.projection);
	shader->SetUniformMat4("u_View", view.view);
	render_data.statistics.shaders++;
	render_data.statistics.uniform_calls += 2;

	auto draw = [&](const OutlinePrimitive& outline) {
		const Ref<VertexArray>& vao = outline.mesh->vao;
		Command::DrawIndexed(vao, vao->GetIndexBuffer()->GetCount());
		render_data.statistics.draw_calls++;
		render_data.statistics.meshes++;
	};

	// The mask: the meshes at their own size, into the stencil only. The stencil is written
	// even where the depth test fails (see SetStencil), so the mask doesn't need to match the
	// mesh pass's depth exactly.
	Command::SetColorWrite(false);
	Command::SetDepthWrite(false);
	Command::SetStencil(API::StencilFunction::kAlways, 1, 0xff);

	shader->SetUniform1f("u_OutlineWidth", 0.0f);
	render_data.statistics.uniform_calls++;
	for (const OutlinePrimitive& outline: outlines) {
		shader->SetUniformMat4("u_Model", outline.transform);
		render_data.statistics.uniform_calls++;
		draw(outline);
	}

	// The ring: the meshes grown along their normals, only where the mask isn't.
	Command::SetColorWrite(true);
	Command::SetStencil(API::StencilFunction::kNotEqual, 1, 0x00);
	Command::DisableDepth();

	for (const OutlinePrimitive& outline: outlines) {
		shader->SetUniformMat4("u_Model", outline.transform);
		shader->SetUniform1f("u_OutlineWidth", outline.width);
		shader->SetUniform3f("u_OutlineColor", outline.color.r, outline.color.g, outline.color.b);
		i32 entity_id = outline.entity_id;
		shader->SetUniform1iv("u_EntityId", &entity_id, 1);
		render_data.statistics.uniform_calls += 4;
		draw(outline);
	}

	Command::DisableStencil();
	Command::EnableDepth();
	Command::SetDepthWrite(true);
}

const MeshDrawer::Statistics& MeshDrawer::GetStatistics() { return render_data.statistics; }

void MeshDrawer::ResetStatistics() { render_data.statistics = {}; }
} // namespace bron
