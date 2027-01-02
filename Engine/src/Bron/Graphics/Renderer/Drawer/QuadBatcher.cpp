#include "QuadBatcher.h"

#include "../Command.h"
#include "../RenderingPrimitives.h"
#include "Bron/Graphics/Buffer.h"
#include "Bron/Graphics/BuiltinShaders.h"
#include "Bron/Graphics/Camera2D.h"
#include "Bron/Graphics/Shader.h"
#include "Bron/Graphics/Texture.h"
#include "Bron/Graphics/VertexArray.h"

#include <array>
#include <numeric>
#include <vector>

namespace bron {
namespace {
constexpr u32 kMaxQuads = 20000;
constexpr u32 kMaxVertices = kMaxQuads * 4;
constexpr u32 kMaxIndices = kMaxQuads * 6;
// Has to match the size of uTextures in the 2D shaders.
constexpr u32 kMaxTextureSlots = 32;

struct QuadVertex {
	// Three components, so a world-space canvas can be tilted out of the screen's plane.
	glm::vec3 position;
	glm::vec4 color;
	glm::vec2 tex_coord;
	u32 tex_index;
	i32 entity_id;
};

struct Data {
	Ref<Shader> shader;
	Ref<VertexArray> vertex_array;
	Ref<VertexBuffer> vertex_buffer;
	std::vector<QuadVertex> vertices;

	Ref<Texture> white_texture;
	// Slot 0 is always the white texture, so untextured quads can share a batch.
	std::array<Texture*, kMaxTextureSlots> texture_slots{};
	u32 texture_count = 1;

	CameraView view;
	bool in_batch = false;

	QuadBatcher::Statistics statistics;
} render_data;

// Finds the slot 'texture' is bound to in this batch, or gives it a new one. Returns -1
// when every slot is taken by other textures: the batch has to be flushed first.
i32 FindOrAddTextureSlot(Texture* texture) {
	for (u32 i = 1; i < render_data.texture_count; ++i) {
		Texture* slot = render_data.texture_slots[i];
		if (slot == texture || *slot == *texture)
			return static_cast<i32>(i);
	}

	if (render_data.texture_count == kMaxTextureSlots)
		return -1;

	render_data.texture_slots[render_data.texture_count] = texture;
	return static_cast<i32>(render_data.texture_count++);
}
} // namespace

void QuadBatcher::Init() {
	BR_PROFILE_FUNCTION();

	render_data.vertex_buffer = VertexBuffer::Create(kMaxVertices * sizeof(QuadVertex));
	render_data.vertex_buffer->SetBufferLayout({{"a_Position", ShaderDataType::kFloat3},
												{"a_Color", ShaderDataType::kFloat4},
												{"a_TexCoord", ShaderDataType::kFloat2},
												{"a_TexIndex", ShaderDataType::kUInt},
												{"a_EntityId", ShaderDataType::kInt}});
	render_data.vertices.reserve(kMaxVertices);

	// One index buffer for the largest batch: a smaller batch just draws fewer of them.
	std::vector<u32> indices(kMaxIndices);
	for (u32 quad = 0; quad < kMaxQuads; ++quad) {
		const u32 v = quad * 4;
		const u32 i = quad * 6;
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

	render_data.white_texture = Texture2D::Create(1, 1);
	u32 white_pixel = 0xffffffff;
	render_data.white_texture->SetData(&white_pixel, sizeof(u32));
	render_data.texture_slots[0] = render_data.white_texture.get();

	// Sampler i reads texture unit i: {0, 1, ..., 31}.
	std::array<i32, kMaxTextureSlots> samplers{};
	std::iota(samplers.begin(), samplers.end(), 0);
	render_data.shader = Shader::Create(builtin_shaders::Source(builtin_shaders::Id::kRenderer2D));
	render_data.shader->Bind();
	render_data.shader->SetUniform1iv("uTextures", samplers.data(), kMaxTextureSlots);
}

void QuadBatcher::Begin(const CameraView& view, const DepthMode depth) {
	BR_CORE_ASSERT(!render_data.in_batch, "QuadBatcher::Begin called twice without End");
	render_data.in_batch = true;

	render_data.view = view;
	render_data.vertices.clear();
	render_data.texture_count = 1;

	// Quads are see-through outside their shape (a glyph is white with the letter in its
	// alpha), so they always blend; and blended quads must not write depth, or a quad would
	// cut a hole into whatever is drawn behind it after it.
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
			BR_CORE_ASSERT(false, "Quads are blended, so they may not write depth");
			break;
	}
}

void QuadBatcher::Begin(const glm::vec2 target_size) { Begin(Camera2D().View(target_size), DepthMode::kOff); }

void QuadBatcher::Submit(const QuadPrimitive& quad) {
	BR_CORE_ASSERT(render_data.in_batch, "QuadBatcher::Submit called outside Begin/End");

	if (render_data.vertices.size() == kMaxVertices)
		Flush();

	i32 slot = 0;
	if (quad.texture != nullptr) {
		slot = FindOrAddTextureSlot(quad.texture);
		if (slot < 0) {
			// Out of slots: start a new batch, where this texture gets slot 1.
			Flush();
			slot = FindOrAddTextureSlot(quad.texture);
		}
	}

	const u32 tex_index = static_cast<u32>(slot);
	const glm::vec2 uv_min(quad.uv_rect.x, quad.uv_rect.y);
	const glm::vec2 uv_max = uv_min + glm::vec2(quad.uv_rect.z, quad.uv_rect.w);
	auto corner = [&](const float x, const float y) { return glm::vec3(quad.transform * glm::vec4(x, y, 0.0f, 1.0f)); };

	auto& vertices = render_data.vertices;
	vertices.push_back({corner(0.0f, 0.0f), quad.color, uv_min, tex_index, quad.entity_id});
	vertices.push_back({corner(1.0f, 0.0f), quad.color, {uv_max.x, uv_min.y}, tex_index, quad.entity_id});
	vertices.push_back({corner(1.0f, 1.0f), quad.color, uv_max, tex_index, quad.entity_id});
	vertices.push_back({corner(0.0f, 1.0f), quad.color, {uv_min.x, uv_max.y}, tex_index, quad.entity_id});
}

void QuadBatcher::End() {
	BR_CORE_ASSERT(render_data.in_batch, "QuadBatcher::End called without Begin");
	Flush();
	render_data.in_batch = false;

	// Back to the resting state: depth test and writes on, blending off.
	Command::DisableBlend();
	Command::EnableDepth();
	Command::SetDepthWrite(true);
}

const QuadBatcher::Statistics& QuadBatcher::GetStatistics() { return render_data.statistics; }

void QuadBatcher::ResetStatistics() { render_data.statistics = {}; }

void QuadBatcher::Flush() {
	BR_PROFILE_FUNCTION();

	if (!render_data.vertices.empty()) {
		const u32 quad_count = static_cast<u32>(render_data.vertices.size() / 4);

		render_data.shader->Bind();
		render_data.shader->SetUniformMat4("uVPmatrix", render_data.view.ViewProjection());
		for (u32 i = 0; i < render_data.texture_count; ++i)
			render_data.texture_slots[i]->Bind(i);

		render_data.vertex_buffer->SetBufferData(render_data.vertices.data(),
												 render_data.vertices.size() * sizeof(QuadVertex));
		render_data.vertex_array->Bind();
		Command::DrawIndexed(render_data.vertex_array, quad_count * 6);

		render_data.statistics.draw_calls++;
		render_data.statistics.quads += quad_count;
	}

	render_data.vertices.clear();
	render_data.texture_count = 1;
}
} // namespace bron
