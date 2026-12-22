#include "TextLayout.h"

#include "Bron/Scene/Asset.h"

#include <glm/gtc/matrix_transform.hpp>

namespace bron {
std::vector<QuadPrimitive> TextLayout::Layout(const std::string_view text, const assets::FontAsset& font,
											  const float font_size, const glm::vec4& color, const glm::mat4& transform,
											  const i32 entity_id) {
	std::vector<QuadPrimitive> quads;
	quads.reserve(text.size());

	const glm::vec2 atlas_size(font.texture->GetWidth(), font.texture->GetHeight());
	const float scale = font_size / font.font_size;
	glm::vec2 pen(0.0f);

	for (const char c: text) {
		if (c == '\n') {
			pen = {0.0f, pen.y - font_size};
			continue;
		}

		const auto it = font.characters.find(c);
		if (it == font.characters.end())
			continue;

		const assets::FontAsset::Character& glyph = it->second;
		const glm::vec2 size = glm::vec2(glyph.location.z, glyph.location.w) * scale;
		const glm::vec2 origin = pen + glm::vec2(glyph.bearing.x, -glyph.bearing.y) * scale;
		const glm::mat4 placement =
				glm::scale(glm::translate(transform, glm::vec3(origin, 0.0f)), glm::vec3(size, 1.0f));

		quads.push_back(QuadPrimitive{.transform = placement,
									  .color = color,
									  .texture = font.texture.get(),
									  .uv_rect = glm::vec4(glyph.location) / glm::vec4(atlas_size, atlas_size),
									  .entity_id = entity_id});

		// FreeType advances are in 1/64 pixel.
		pen.x += static_cast<float>(glyph.advance >> 6) * scale;
	}

	return quads;
}
} // namespace bron
