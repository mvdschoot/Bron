#include "OpenGLRendererAPI.h"

namespace bron {
OpenGLRendererAPI::OpenGLRendererAPI() {}

void OpenGLRendererAPI::SetClearColor(const glm::vec4& color) {
	BR_PROFILE_FUNCTION();
	glClearColor(color.r, color.g, color.b, color.a);
}

void OpenGLRendererAPI::Clear() {
	BR_PROFILE_FUNCTION();
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
}

void OpenGLRendererAPI::OnResize(float x, float y, float width, float height) {
	BR_PROFILE_FUNCTION();
	glViewport(x, y, width, height);
}

// Blending and the depth test are independent states, each cached on its own so a
// redundant enable or disable skips the GL call. No function here changes the other one.
// Blending is switched for draw buffer 0 only, the colour attachment. The spec says integer
// attachments (the entity ids) are never blended, but some drivers (Intel) blend them anyway
// and the ids come out wrong, so blending never reaches the other draw buffers at all.
void OpenGLRendererAPI::EnableBlend() {
	if (!blend_enabled_) {
		blend_enabled_ = true;
		glEnablei(GL_BLEND, 0);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	}
}

void OpenGLRendererAPI::DisableBlend() {
	if (blend_enabled_) {
		blend_enabled_ = false;
		glDisablei(GL_BLEND, 0);
	}
}

void OpenGLRendererAPI::EnableDepthTest() {
	if (!depth_enabled_) {
		depth_enabled_ = true;
		glEnable(GL_DEPTH_TEST);
	}
}

void OpenGLRendererAPI::DisableDepthTest() {
	if (depth_enabled_) {
		depth_enabled_ = false;
		glDisable(GL_DEPTH_TEST);
	}
}

void OpenGLRendererAPI::SetStencil(const StencilFunction func, const u32 reference, const u32 write_mask) {
	if (!stencil_enabled_) {
		stencil_enabled_ = true;
		glEnable(GL_STENCIL_TEST);
	}

	// The compare mask stays wide open - only the write mask is worth varying, and it is
	// what separates a pass that marks the buffer from one that merely reads it.
	glStencilFunc(ToOpenGLStencilFunction(func), reference, 0xff);

	// Fragments that fail the depth test still mark the stencil. Without that, the part of
	// an object hidden behind other geometry leaves no mark, and a following pass keyed on
	// "not marked" fills it in solid instead of leaving it alone.
	glStencilOp(GL_KEEP, GL_REPLACE, GL_REPLACE);
	glStencilMask(write_mask);
}

void OpenGLRendererAPI::DisableStencil() {
	if (!stencil_enabled_)
		return;
	stencil_enabled_ = false;

	glDisable(GL_STENCIL_TEST);
	// glClear obeys the write mask, so leaving it closed would quietly stop the stencil
	// buffer from ever being cleared again.
	glStencilMask(0xff);
}

void OpenGLRendererAPI::SetColorWrite(const bool enabled) {
	const GLboolean write = enabled ? GL_TRUE : GL_FALSE;
	glColorMask(write, write, write, write);
}

void OpenGLRendererAPI::SetDepthWrite(const bool enabled) { glDepthMask(enabled ? GL_TRUE : GL_FALSE); }

void OpenGLRendererAPI::DrawIndexed(const Ref<VertexArray>& v_array, u32 count) {
	BR_PROFILE_FUNCTION();

	v_array->Bind();
	glDrawElements(GL_TRIANGLES, count, GL_UNSIGNED_INT, nullptr);
	glBindTexture(GL_TEXTURE_2D, 0);
}

void OpenGLRendererAPI::DrawIndexedLines(const Ref<VertexArray>& v_array, u32 count) {
	BR_PROFILE_FUNCTION();

	u32 c = count ? count : v_array->GetIndexBuffer()->GetCount();
	v_array->Bind();
	glDrawElements(GL_LINES, c, GL_UNSIGNED_INT, nullptr);
	glBindTexture(GL_TEXTURE_2D, 0);
}

void OpenGLRendererAPI::DrawIndexedStripLines(const Ref<VertexArray>& v_array, u32 count) {
	BR_PROFILE_FUNCTION();

	u32 c = count ? count : v_array->GetIndexBuffer()->GetCount();
	v_array->Bind();
	glDrawElements(GL_LINE_STRIP, c, GL_UNSIGNED_INT, nullptr);
	glBindTexture(GL_TEXTURE_2D, 0);
}

void OpenGLRendererAPI::Init() {
	BR_PROFILE_FUNCTION();
	// Fixed for the whole run; GL keeps it while the depth test is off. LEQUAL rather
	// than the default LESS lets a pass draw again at the same depth (the grid, outlines).
	glDepthFunc(GL_LEQUAL);
}
} // namespace bron
