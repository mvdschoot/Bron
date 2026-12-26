#include "MouseInteraction.h"

#include <utility>

namespace bron {
void MouseInteraction::Begin(const glm::vec2 mouse) {
	mouse_ = mouse;
	topmost_.reset();
}

void MouseInteraction::SubmitRect(MouseTarget& owner, const u32 id, const Box2D& rect, const glm::mat4& transform) {
	// Scaled to nothing, so there is no inverse.
	if (glm::determinant(transform) == 0.0f)
		return;

	const glm::vec2 point(glm::inverse(transform) * glm::vec4(mouse_, 0.0f, 1.0f));
	if (point.x >= rect.min.x && point.x < rect.max.x && point.y >= rect.min.y && point.y < rect.max.y)
		SubmitHit(owner, id);
}

void MouseInteraction::SubmitHit(MouseTarget& owner, const u32 id) { topmost_ = HitItem{.owner = &owner, .id = id}; }

void MouseInteraction::End() {
	if (pressed_) {
		if (mouse_ != last_drag_position_) {
			last_drag_position_ = mouse_;
			pressed_->owner->OnDrag(pressed_->id, mouse_ - press_position_);
		}
		return;
	}

	if (topmost_ == hovered_)
		return;

	const std::optional<HitItem> left = std::exchange(hovered_, topmost_);
	if (left)
		left->owner->OnLeave(left->id);
	if (hovered_)
		hovered_->owner->OnEnter(hovered_->id);
}

bool MouseInteraction::Press(const MouseCode button) {
	taken_buttons_[button] = pressed_ || hovered_;
	if (!taken_buttons_[button])
		return false;
	if (pressed_)
		return true;

	pressed_ = hovered_;
	pressed_button_ = button;
	press_position_ = mouse_;
	last_drag_position_ = mouse_;

	pressed_->owner->OnPress(pressed_->id, button);
	return true;
}

bool MouseInteraction::Release(const MouseCode button) {
	if (!taken_buttons_[button])
		return false;

	taken_buttons_[button] = false;
	if (!pressed_ || pressed_button_ != button)
		return true;

	const HitItem released = *pressed_;
	pressed_.reset();
	released.owner->OnRelease(released.id, topmost_ == released);
	return true;
}

void MouseInteraction::Cancel() {
	topmost_.reset();
	hovered_.reset();
	pressed_.reset();
}

bool MouseInteraction::IsHovered(const MouseTarget& owner, const u32 id) const {
	return hovered_ && hovered_->owner == &owner && hovered_->id == id;
}

bool MouseInteraction::IsPressed(const MouseTarget& owner, const u32 id) const {
	return pressed_ && pressed_->owner == &owner && pressed_->id == id;
}
} // namespace bron
