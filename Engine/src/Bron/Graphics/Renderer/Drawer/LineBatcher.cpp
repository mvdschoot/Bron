#include "LineBatcher.h"

#include "../Command.h"
#include "../RenderingPrimitives.h"
#include "Bron/Graphics/Buffer.h"
#include "Bron/Graphics/BuiltinShaders.h"
#include "Bron/Graphics/Camera2D.h"
#include "Bron/Graphics/Shader.h"
#include "Bron/Graphics/VertexArray.h"

#include <vector>

namespace bron {
namespace {
constexpr u32 kMaxLines = 10000;
constexpr u32 kMaxVertices = kMaxLines * 4;
constexpr u32 kMaxIndices = kMaxLines * 6;

struct LineVertex {
	glm::vec3 point_a;
	glm::vec3 point_b;
	glm::vec4 color;
	glm::vec2 corner;
	float thickness;
	i32 entity_id;
};

struct Data {
	Ref<Shader> shader;
	Ref<VertexArray> vertex_array;
	Ref<VertexBuffer> vertex_buffer;
	std::vector<LineVertex> vertices;

	CameraView view;
	glm::vec2 target_size{1.0f};
	bool in_batch = false;

	LineBatcher::Statistics statistics;
} render_data;
} // namespace

void LineBatcher::Init() {
	BR_PROFILE_FUNCTION();

	render_data.vertex_buffer = VertexBuffer::Create(kMaxVertices * sizeof(LineVertex));
	render_data.vertex_buffer->SetBufferLayout({{"a_PointA", ShaderDataType::kFloat3},
												{"a_PointB", ShaderDataType::kFloat3},
												{"a_Color", ShaderDataType::kFloat4},
												{"a_Corner", ShaderDataType::kFloat2},
												{"a_Thickness", ShaderDataType::kFloat},
												{"a_EntityId", ShaderDataType::kInt}});
	render_data.vertices.reserve(kMaxVertices);

	std::vector<u32> indices(kMaxIndices);
	for (u32 line = 0; line < kMaxLines; ++line) {
		const u32 v = line * 4;
		const u32 i = line * 6;
		indices[i + 0] = v + 0;
		indices[i + 1] = v + 1;
		indices[i + 2] = v + 2;
		indices[i + 3] = v + 2;
		indices[i + 4] = v + 3;
		indices[i + 5] = v + 0;
	}

	render_data.vertex_array = VertexArray::Create();
	render_data.vertex_array->AddVertexBuffer(render_data.vertex_buffer);
	render_data.vertex_array->SetIndexBuffer(IndexBuffer::Create(indices.data(), kMaxIndices));

	render_data.shader = Shader::Create(builtin_shaders::Source(builtin_shaders::Id::kLine));
}

void LineBatcher::Begin(const CameraView& view, const glm::vec2 target_size, const DepthMode depth) {
	BR_CORE_ASSERT(!render_data.in_batch, "LineBatcher::Begin called twice without End");
	render_data.in_batch = true;

	render_data.view = view;
	render_data.target_size = glm::max(target_size, glm::vec2(1.0f));
	render_data.vertices.clear();

	Command::EnableBlend();
	switch (depth) {
		case DepthMode::kOff:
			Command::DisableDepth();
			break;
		case DepthMode::kTestOnly:
			Command::EnableDepth();
			Command::SetDepthWrite(false);
			break;
		case DepthMode::kTestAndWrite:
			Command::EnableDepth();
			Command::SetDepthWrite(true);
			break;
	}
}

void LineBatcher::Begin(const glm::vec2 target_size) {
	Begin(Camera2D().View(target_size), target_size, DepthMode::kOff);
}

void LineBatcher::Submit(const LinePrimitive& line) {
	BR_CORE_ASSERT(render_data.in_batch, "LineBatcher::Submit called outside Begin/End");

	if (render_data.vertices.size() == kMaxVertices)
		Flush();

	auto& vertices = render_data.vertices;
	vertices.push_back({line.a, line.b, line.color, {0.0f, -1.0f}, line.thickness_px, line.entity_id});
	vertices.push_back({line.a, line.b, line.color, {1.0f, -1.0f}, line.thickness_px, line.entity_id});
	vertices.push_back({line.a, line.b, line.color, {1.0f, 1.0f}, line.thickness_px, line.entity_id});
	vertices.push_back({line.a, line.b, line.color, {0.0f, 1.0f}, line.thickness_px, line.entity_id});
}

void LineBatcher::End() {
	BR_CORE_ASSERT(render_data.in_batch, "LineBatcher::End called without Begin");
	Flush();
	render_data.in_batch = false;

	Command::DisableBlend();
	Command::EnableDepth();
	Command::SetDepthWrite(true);
}

const LineBatcher::Statistics& LineBatcher::GetStatistics() { return render_data.statistics; }

void LineBatcher::ResetStatistics() { render_data.statistics = {}; }

void LineBatcher::Flush() {
	BR_PROFILE_FUNCTION();

	if (!render_data.vertices.empty()) {
		const u32 line_count = static_cast<u32>(render_data.vertices.size() / 4);

		render_data.shader->Bind();
		render_data.shader->SetUniformMat4("uViewProjection", render_data.view.ViewProjection());
		render_data.shader->SetUniform2f("uViewportSize", render_data.target_size.x, render_data.target_size.y);

		render_data.vertex_buffer->SetBufferData(render_data.vertices.data(),
												 render_data.vertices.size() * sizeof(LineVertex));
		render_data.vertex_array->Bind();
		Command::DrawIndexed(render_data.vertex_array, line_count * 6);

		render_data.statistics.draw_calls++;
		render_data.statistics.lines += line_count;
	}

	render_data.vertices.clear();
}
} // namespace bron
