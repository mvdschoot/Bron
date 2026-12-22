#pragma once

#include "Bron/Core/Core.h"

namespace bron {
enum class DepthMode : u8 {
	/// Drawn over everything.
	kOff,
	/// Hidden by what was drawn before it, without hiding what comes after.
	kTestOnly,
};
} // namespace bron
