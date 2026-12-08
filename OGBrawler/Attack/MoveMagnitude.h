#pragma once
// SPDX-License-Identifier: BUSL-1.1

namespace dAttackDirection
{

// Movement magnitude below which there is no meaningful direction to classify.
inline constexpr float kMoveMagnitudeEpsilon = 0.00001f;

} // namespace dAttackDirection
