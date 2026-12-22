#include "GridDrawer.h"

#include "../Command.h"
#include "Bron/Graphics/BuiltinShaders.h"

#include "Bron/Graphics/Buffer.h"
#include "Bron/Graphics/Shader.h"
#include "Bron/Graphics/VertexArray.h"

#include <algorithm>
#include <cmath>

namespace bron {
namespace {
struct GridData {
	Ref<VertexArray> vao;
	Ref<VertexBuffer> vbo;
	Ref<IndexBuffer> ibo;

	Ref<Shader> shader;

	GridSettings settings;
};

GridData g_data;

constexpr float kClipSpaceQuad[8] = {
		-1.0f, -1.0f, 1.0f, -1.0f, 1.0f, 1.0f, -1.0f, 1.0f,
};
constexpr u32 kQuadIndices[6] = {0, 1, 2, 2, 3, 0};

// glm::perspective stores -(f+n)/(f-n) at [2][2] and -2fn/(f-n) at [3][2]; this inverts them.
float FarPlaneOf(const glm::mat4& projection) {
	const float denominator = projection[2][2] + 1.0f;
	if (std::abs(denominator) < 1e-6f) // Orthographic.
		return 1000.0f;

	return projection[3][2] / denominator;
}
} // namespace

void GridDrawer::Init() {
	BR_PROFILE_FUNCTION();

	g_data.shader = Shader::Create(builtin_shaders::Source(builtin_shaders::Id::kGrid));

	float vertices[8];
	std::copy(std::begin(kClipSpaceQuad), std::end(kClipSpaceQuad), std::begin(vertices));
	g_data.vbo = VertexBuffer::Create(vertices, sizeof(vertices));
	g_data.vbo->SetBufferLayout({{"a_ClipPosition", ShaderDataType::kFloat2}});

	u32 indices[6];
	std::copy(std::begin(kQuadIndices), std::end(kQuadIndices), std::begin(indices));
	g_data.ibo = IndexBuffer::Create(indices, 6);

	g_data.vao = VertexArray::Create();
	g_data.vao->Bind();
	g_data.vao->SetIndexBuffer(g_data.ibo);
	g_data.vao->AddVertexBuffer(g_data.vbo);
}

GridSettings& GridDrawer::Settings() { return g_data.settings; }

void GridDrawer::Draw(const CameraView& view) {
	BR_PROFILE_FUNCTION();
	BR_CORE_ASSERT(g_data.shader, "GridDrawer::Draw before Init");

	const GridSettings& settings = g_data.settings;

	const glm::mat4 projection = view.projection;
	const glm::mat4 view_projection = view.ViewProjection();
	const glm::vec3 camera_position = view.position;

	// The fade has to finish before the far plane, or it ends on a hard circle.
	const float height = glm::max(std::abs(camera_position.y), settings.cell_size);
	const float fade_end = glm::min(height * settings.view_distance, FarPlaneOf(projection) * 0.95f);
	const float fade_start = fade_end * 0.55f;

	g_data.shader->Bind();

	g_data.shader->SetUniformMat4("uViewProjection", view_projection);
	g_data.shader->SetUniformMat4("uInvViewProjection", glm::inverse(view_projection));
	g_data.shader->SetUniform3f("uCameraPosition", camera_position.x, camera_position.y, camera_position.z);

	g_data.shader->SetUniform1f("uCellSize", glm::max(settings.cell_size, 1e-3f));
	// The shader takes a logarithm to this base.
	g_data.shader->SetUniform1f("uPrimaryEvery", glm::max(settings.primary_every, 2.0f));
	g_data.shader->SetUniform1f("uFadeStart", fade_start);
	g_data.shader->SetUniform1f("uFadeEnd", fade_end);

	g_data.shader->SetUniform3f("uLineColor", settings.line_color.r, settings.line_color.g, settings.line_color.b);
	g_data.shader->SetUniform3f("uPrimaryLineColor", settings.primary_line_color.r, settings.primary_line_color.g,
								settings.primary_line_color.b);
	g_data.shader->SetUniform3f("uXAxisColor", settings.x_axis_color.r, settings.x_axis_color.g,
								settings.x_axis_color.b);
	g_data.shader->SetUniform3f("uZAxisColor", settings.z_axis_color.r, settings.z_axis_color.g,
								settings.z_axis_color.b);
	g_data.shader->SetUniform1i("uDrawAxes", settings.draw_axes ? 1 : 0);

	Command::EnableBlend();
	Command::DrawIndexed(g_data.vao, 6);
	Command::DisableBlend();
}
} // namespace bron
