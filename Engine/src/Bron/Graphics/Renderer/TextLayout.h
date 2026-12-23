#pragma once

#include "Bron/Scene/Asset.h"
#include "Bron/Scene/Components.h"

#include <glm/glm.hpp>

#include <string_view>
#include <vector>

namespace bron {
struct LayoutGlyph {
	Box2D rect;
	glm::ivec4 atlas_location; // x, y, width, height
};

struct TextLayout {
	std::vector<LayoutGlyph> glyphs;
	std::vector<Box2D> lines;

	// Text that doesn't fit runs out of 'rect'.
	static TextLayout Build(std::string_view text, const assets::FontAsset& font, float font_size, const Box2D& rect);
};
} // namespace bron
