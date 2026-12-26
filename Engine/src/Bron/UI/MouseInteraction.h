#pragma once

#include "Bron/Core/Core.h"
#include "Bron/Input/MouseCodes.h"
#include "Bron/Scene/Components.h"

#include <glm/glm.hpp>

#include <bitset>
#include <optional>

namespace bron {
class MouseTarget {
public:
	virtual ~MouseTarget() = default;

	virtual void OnEnter(u32 id) {}
	virtual void OnLeave(u32 id) {}
	virtual void OnPress(u32 id, MouseCode button) {}
	// 'offset' is the distance since the press, not since the last call.
	virtual void OnDrag(u32 id, glm::vec2 offset) {}
	virtual void OnRelease(u32 id, bool clicked) {}
};

class MouseInteraction {
public:
	void Begin(glm::vec2 mouse);
	// Submit in draw order: of the items under the mouse, the last one wins.
	void SubmitRect(MouseTarget& owner, u32 id, const Box2D& rect, const glm::mat4& transform);
	void SubmitHit(MouseTarget& owner, u32 id);
	void End();

	// True if an item took it, so nothing else should.
	bool Press(MouseCode button);
	bool Release(MouseCode button);

	// For when the items no longer exist: no owner is told.
	void Cancel();

	[[nodiscard]] bool IsHovered(const MouseTarget& owner, u32 id) const;
	[[nodiscard]] bool IsPressed(const MouseTarget& owner, u32 id) const;

private:
	struct HitItem {
		MouseTarget* owner;
		u32 id;

		bool operator==(const HitItem&) const = default;
	};

	glm::vec2 mouse_{0.0f};

	// Found since Begin. Unlike hovered_, it follows the mouse during a drag as well.
	std::optional<HitItem> topmost_;
	std::optional<HitItem> hovered_;

	std::optional<HitItem> pressed_;
	MouseCode pressed_button_ = mouse::ButtonLeft;
	glm::vec2 press_position_{0.0f};
	glm::vec2 last_drag_position_{0.0f};

	// Outlives pressed_: whoever did not get a press should not get its release either.
	std::bitset<mouse::ButtonLast + 1> taken_buttons_;
};
} // namespace bron
