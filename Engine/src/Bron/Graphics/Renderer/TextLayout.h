#pragma once

#include "Bron/Core/Core.h"
#include "RenderingPrimitives.h"

#include <glm/glm.hpp>

#include <string_view>
#include <vector>

namespace bron {
namespace assets {
struct FontAsset;
}

class TextLayout {
public:
	/// The first baseline starts at the origin of the space 'transform' maps from and runs
	/// along +x; each '\n' moves down one line. 'font_size' is in that same space.
	static std::vector<QuadPrimitive> Layout(std::string_view text, const assets::FontAsset& font, float font_size,
											 const glm::vec4& color, const glm::mat4& transform, i32 entity_id);
};
} // namespace bron
