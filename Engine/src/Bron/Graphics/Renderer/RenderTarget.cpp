#include "RenderTarget.h"

#include "Command.h"

#include <algorithm>

namespace bron {
RenderTarget::RenderTarget(const glm::uvec2 size) {
	// A 0x0 framebuffer has incomplete attachments; start at 1x1 and let Resize grow it.
	spec_.width = std::max(size.x, 1u);
	spec_.height = std::max(size.y, 1u);
	spec_.attachments = {FramebufferTextureFormat::kRgba8, FramebufferTextureFormat::kRedInteger,
						 FramebufferTextureFormat::kDepth24Stencil8};

	framebuffer_ = Framebuffer::Create(spec_);
	framebuffer_->Unbind();
}

void RenderTarget::Resize(const glm::uvec2 size) {
	if (size.x == 0 || size.y == 0 || (size.x == spec_.width && size.y == spec_.height))
		return;

	spec_.width = size.x;
	spec_.height = size.y;
	framebuffer_->Invalidate();
}

glm::uvec2 RenderTarget::Size() const { return {spec_.width, spec_.height}; }

void RenderTarget::Bind() { framebuffer_->Bind(); }

void RenderTarget::Unbind() { framebuffer_->Unbind(); }

void RenderTarget::Clear() {
	Command::Clear();
	// Has to come after the clear above: glClear covers every enabled draw buffer, so
	// clearing the id attachment first would just be overwritten. -1 is the "nothing here"
	// value, since entity 0 is a perfectly valid entity.
	framebuffer_->ClearAttachmentInt(kEntityIdAttachment, -1);
}

u64 RenderTarget::ColorTexture() const { return framebuffer_->GetColorAttachId(kColorAttachment); }

i32 RenderTarget::ReadEntityId(const i32 x, const i32 y) const {
	// A read outside the attachment is undefined.
	if (x < 0 || y < 0 || x >= static_cast<i32>(spec_.width) || y >= static_cast<i32>(spec_.height))
		return -1;

	return framebuffer_->ReadPixelInt(kEntityIdAttachment, x, y);
}
} // namespace bron
