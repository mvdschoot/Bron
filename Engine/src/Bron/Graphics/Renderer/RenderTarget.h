#pragma once

#include "Bron/Core/Core.h"
#include "Bron/Graphics/Framebuffer.h"

#include <glm/glm.hpp>

namespace bron {
/// What a frame is drawn into: a framebuffer with the attachments the renderer expects.
/// The layout is fixed here, so callers can't get it wrong:
///   attachment 0 - colour (RGBA8)
///   attachment 1 - entity id (R32I), -1 where nothing was drawn
///   depth24 + stencil8
///
/// Not copyable or movable: the framebuffer holds a reference to spec_, so the target
/// has to stay where it was constructed. Keep it by value in its owner, or in a Scope.
class BR_API RenderTarget {
public:
	explicit RenderTarget(glm::uvec2 size);

	RenderTarget(const RenderTarget&) = delete;
	RenderTarget& operator=(const RenderTarget&) = delete;
	RenderTarget(RenderTarget&&) = delete;
	RenderTarget& operator=(RenderTarget&&) = delete;

	/// Ignores a 0x0 size (a minimised panel): its attachments would be incomplete, so the
	/// target keeps its last good size until a real one comes back.
	void Resize(glm::uvec2 size);
	glm::uvec2 Size() const;

	void Bind();
	void Unbind();

	/// Clears colour, depth and stencil, then the id attachment to -1. Call while bound.
	void Clear();

	/// The colour attachment, for ImGui::Image.
	u64 ColorTexture() const;

	/// The entity drawn at the pixel, or -1 for nothing or a pixel outside the target.
	/// Coordinates have their origin in the bottom-left corner, as OpenGL's do.
	i32 ReadEntityId(i32 x, i32 y) const;

private:
	static constexpr u32 kColorAttachment = 0;
	static constexpr u32 kEntityIdAttachment = 1;

	FramebufferSpecification spec_;
	Ref<Framebuffer> framebuffer_;
};
} // namespace bron
