#include "TextLayout.h"

namespace bron {
namespace {
// Fraction of the line height below the baseline.
constexpr float kDescent = 0.25f;
} // namespace

TextLayout TextLayout::Build(const std::string_view text, const assets::FontAsset& font, const float font_size,
							 const Box2D& rect) {
	TextLayout layout;
	layout.glyphs.reserve(text.size());

	const float scale = font_size / font.font_size;
	glm::vec2 pen(rect.min.x, rect.max.y - font_size);

	const auto end_line = [&] {
		const float bottom = pen.y - kDescent * font_size;
		layout.lines.push_back(Box2D{.min = {rect.min.x, bottom}, .max = {pen.x, bottom + font_size}});
	};

	for (const char c: text) {
		if (c == '\n') {
			end_line();
			pen = {rect.min.x, pen.y - font_size};
			continue;
		}

		const auto it = font.characters.find(c);
		if (it == font.characters.end())
			continue;

		const assets::FontAsset::Character& glyph = it->second;
		const glm::vec2 size = glm::vec2(glyph.location.z, glyph.location.w) * scale;
		const glm::vec2 origin = pen + glm::vec2(glyph.bearing.x, -glyph.bearing.y) * scale;
		layout.glyphs.push_back(
				LayoutGlyph{.rect = {.min = origin, .max = origin + size}, .atlas_location = glyph.location});

		// FreeType advances are in 1/64 pixel.
		pen.x += static_cast<float>(glyph.advance >> 6) * scale;
	}
	end_line();

	return layout;
}
} // namespace bron
