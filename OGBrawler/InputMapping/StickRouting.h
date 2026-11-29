#pragma once
// SPDX-License-Identifier: BUSL-1.1

#include "OGBrawler/DAttackMachineSimulationRuntimeTweakables.h"
#include "OGBrawler/InputSequence/GameMotions.h"
#include "OGBrawler/InputSequence/InputSequence.h"
#include "OGSimulation/DMathUtil.h"
#include "OGSimulation/SimulationFrame.h"
#include "glm/vec2.hpp"
#include "glm/vec3.hpp"
#include "glm/vec4.hpp"
#include "glm/mat4x4.hpp"
#include "glm/geometric.hpp"
#include "glm/gtc/matrix_transform.hpp"

#include <cmath>
#include <optional>

namespace dInput
{
namespace stickRouting
{

struct StickSources
{
	glm::vec2 moveKeys;
	glm::vec2 leftStick;
	glm::vec2 rightStick;
};

struct LogicalSticks
{
	glm::vec2 move;
	glm::vec2 aim;
};

inline glm::vec2 clampUnit(const glm::vec2& v)
{
	const float len = glm::length(v);
	return len > 1.f ? v / len : v;
}

inline bool inBackStopZone(const glm::vec2& move, float moveDeadzone, float backStopMaxMagnitude)
{
	const float length = glm::length(move);
	if (!(moveDeadzone < length && length < backStopMaxMagnitude))
		return false;
	constexpr glm::vec2 stickForward(0.f, -1.f);
	return inputSequence::stickMatchesStep(simFrame::fromForwardRight(move, 0.f),
		simFrame::fromForwardRight(stickForward, 0.f), kBackShortcutStep, moveDeadzone);
}

inline bool rightStickNeutral(const glm::vec2& rightStick, float moveDeadzone)
{
	return glm::dot(rightStick, rightStick) <= moveDeadzone * moveDeadzone;
}

inline LogicalSticks routeSticks(
	const StickSources& sources,
	dAttackMachineSimulation::MovementScheme scheme,
	bool legacySwap,
	bool feedsAim,
	float moveDeadzone,
	float backStopMaxMagnitude)
{
	if (scheme == dAttackMachineSimulation::MovementScheme::AimRelativeSwapped)
	{
		if (!(rightStickNeutral(sources.rightStick, moveDeadzone) && feedsAim))
		{
			const glm::vec2 move = clampUnit(sources.moveKeys + sources.rightStick);
			if (inBackStopZone(move, moveDeadzone, backStopMaxMagnitude))
				return { glm::vec2(0.f, 0.f), sources.leftStick };
			return { move, sources.leftStick };
		}
		return { clampUnit(sources.moveKeys + sources.leftStick), sources.rightStick };
	}

	const glm::vec2 keysAndLeft = clampUnit(sources.moveKeys + sources.leftStick);
	if (legacySwap)
		return { sources.rightStick, keysAndLeft };
	return { keysAndLeft, sources.rightStick };
}

inline bool guardFreezeRequested(
	bool holdGuard,
	const StickSources& sources,
	dAttackMachineSimulation::MovementScheme scheme,
	bool legacySwap,
	bool feedsAim,
	float moveDeadzone,
	float backStopMaxMagnitude)
{
	if (!holdGuard)
		return false;
	const bool ownMoveIgnoresFallback = false;
	const glm::vec2 ownMove =
		routeSticks(sources, scheme, legacySwap, ownMoveIgnoresFallback, moveDeadzone, backStopMaxMagnitude).move;
	const glm::vec2 actualMove =
		routeSticks(sources, scheme, legacySwap, feedsAim, moveDeadzone, backStopMaxMagnitude).move;
	return glm::length(ownMove) < moveDeadzone || glm::length(actualMove) < moveDeadzone;
}

inline constexpr float kMinCameraLookAimHorizontalLength = 1e-3f;

inline std::optional<glm::vec3> cameraLookAim(
	dAttackMachineSimulation::MovementScheme scheme,
	bool blockLookHeld,
	const glm::vec3& cameraForward)
{
	if (!blockLookHeld || scheme != dAttackMachineSimulation::MovementScheme::AimRelative)
		return std::nullopt;
	const glm::vec3 horizontal = simFrame::flatten(cameraForward);
	const float horizontalLength = glm::length(horizontal);
	if (!(horizontalLength > kMinCameraLookAimHorizontalLength))
		return std::nullopt;
	return horizontal / horizontalLength;
}

inline glm::vec3 cameraRelativeDirection(const glm::vec3& camForward, const glm::vec3& inputDirection)
{
	glm::vec3 camForwardNormalized = simFrame::flatten(camForward);
	camForwardNormalized = glm::normalize(camForwardNormalized);

	glm::mat4 camRotationMatrix;
	dMathUtil::getRotationMatrix(
		simFrame::fromForwardRight(glm::vec2(0.f, -1.f), 0.f), camForwardNormalized, simFrame::kUp, camRotationMatrix);

	glm::vec3 normalizedDirection = glm::normalize(inputDirection);
	glm::vec4 direction4(normalizedDirection, 0.f);
	return glm::vec3(camRotationMatrix * direction4);
}

struct RoutingSettings
{
	dAttackMachineSimulation::MovementScheme scheme;
	bool legacySwap;
	bool feedsAim;
	float moveDeadzone;
	float aimDeadzone;
	float backStopMaxMagnitude;
};

struct DirectionSources
{
	StickSources sticks;
	glm::vec3 camForward;
	glm::vec3 mouseAim;
	bool blockLook;
	bool lastInputWasGamepad;
	std::optional<glm::vec3> lastAim;
};

inline constexpr float kMinMoveReferenceLength = 1e-4f;
inline constexpr float kMinMouseAimLength = 0.2f;

inline bool holdsLastAim(
	const StickSources& sources,
	dAttackMachineSimulation::MovementScheme scheme,
	bool feedsAim,
	bool lastInputWasGamepad,
	float moveDeadzone,
	float aimDeadzone,
	float backStopMaxMagnitude)
{
	if (scheme != dAttackMachineSimulation::MovementScheme::AimRelativeSwapped || !feedsAim || !lastInputWasGamepad)
		return false;
	const bool legacySwapIgnoredBySwappedScheme = false;
	const LogicalSticks routed =
		routeSticks(sources, scheme, legacySwapIgnoredBySwappedScheme, feedsAim, moveDeadzone, backStopMaxMagnitude);
	if (glm::length(routed.aim) > aimDeadzone)
		return false;
	return !rightStickNeutral(sources.rightStick, moveDeadzone) || !(glm::length(routed.move) > moveDeadzone);
}

inline bool aimRelativeIdleHoldsLastAim(
	const StickSources& sources,
	dAttackMachineSimulation::MovementScheme scheme,
	bool legacySwap,
	bool feedsAim,
	bool lastInputWasGamepad,
	float moveDeadzone,
	float aimDeadzone,
	float backStopMaxMagnitude)
{
	if (scheme != dAttackMachineSimulation::MovementScheme::AimRelative || !feedsAim || !lastInputWasGamepad)
		return false;
	const LogicalSticks routed = routeSticks(sources, scheme, legacySwap, feedsAim, moveDeadzone, backStopMaxMagnitude);
	return !(glm::length(routed.aim) > aimDeadzone) && !(glm::length(routed.move) > moveDeadzone);
}

inline glm::vec3 moveDirectionWorld(const DirectionSources& sources, const RoutingSettings& settings);

inline glm::vec3 aimDirection(const DirectionSources& sources, const RoutingSettings& settings)
{
	if (const std::optional<glm::vec3> lookAim = cameraLookAim(settings.scheme, sources.blockLook, sources.camForward))
		return *lookAim;

	const LogicalSticks routed = routeSticks(sources.sticks, settings.scheme, settings.legacySwap, settings.feedsAim,
		settings.moveDeadzone, settings.backStopMaxMagnitude);
	const glm::vec3 aimStick3 = simFrame::fromForwardRight(routed.aim, 0.f);
	if (glm::length(aimStick3) > settings.aimDeadzone)
	{
		glm::vec3 aimReference = sources.camForward;
		if (settings.scheme == dAttackMachineSimulation::MovementScheme::MoveRelativeAim)
		{
			const glm::vec3 moveDir = moveDirectionWorld(sources, settings);
			if (glm::length(moveDir) > kMinMoveReferenceLength)
				aimReference = moveDir;
		}
		return cameraRelativeDirection(aimReference, aimStick3);
	}

	const bool holdAim = holdsLastAim(sources.sticks, settings.scheme, settings.feedsAim, sources.lastInputWasGamepad,
		settings.moveDeadzone, settings.aimDeadzone, settings.backStopMaxMagnitude)
		|| aimRelativeIdleHoldsLastAim(sources.sticks, settings.scheme, settings.legacySwap, settings.feedsAim,
			sources.lastInputWasGamepad, settings.moveDeadzone, settings.aimDeadzone, settings.backStopMaxMagnitude);
	if (holdAim && sources.lastAim.has_value())
		return *sources.lastAim;

	const glm::vec3 moveStick3 = simFrame::fromForwardRight(routed.move, 0.f);
	if (!holdAim && settings.feedsAim && sources.lastInputWasGamepad && glm::length(moveStick3) > settings.moveDeadzone)
		return cameraRelativeDirection(sources.camForward, moveStick3);

	if (glm::length(sources.mouseAim) > kMinMouseAimLength)
		return glm::normalize(sources.mouseAim);
	return glm::normalize(simFrame::flatten(sources.camForward));
}

inline glm::vec3 moveDirectionWorld(const DirectionSources& sources, const RoutingSettings& settings)
{
	const LogicalSticks routed = routeSticks(sources.sticks, settings.scheme, settings.legacySwap, settings.feedsAim,
		settings.moveDeadzone, settings.backStopMaxMagnitude);
	if (glm::length(routed.move) < settings.moveDeadzone)
		return glm::vec3(0.f, 0.f, 0.f);

	const glm::vec3 moveStick3 = simFrame::fromForwardRight(routed.move, 0.f);
	if (dAttackMachineSimulation::isAimRelativeFamily(settings.scheme))
	{
		const bool aimStickActive = glm::length(routed.aim) > settings.aimDeadzone;
		const bool gamepadAimFallback = settings.feedsAim && !aimStickActive && sources.lastInputWasGamepad;
		if (!gamepadAimFallback)
			return cameraRelativeDirection(aimDirection(sources, settings), moveStick3);
	}
	return cameraRelativeDirection(sources.camForward, moveStick3);
}

inline constexpr float kMoveKeysZeroTolerance = 1e-4f;
inline constexpr float kCursorLatchMinPixels = 8.f;

inline bool moveKeysPressed(const glm::vec2& moveKeys)
{
	return std::abs(moveKeys.x) > kMoveKeysZeroTolerance || std::abs(moveKeys.y) > kMoveKeysZeroTolerance;
}

inline bool lastInputWasGamepadAfterStick(bool lastInputWasGamepad, const glm::vec2& stick, float stickDeadzone)
{
	return lastInputWasGamepad || glm::length(stick) > stickDeadzone;
}

inline bool lastInputWasGamepadAfterMoveKeys(bool lastInputWasGamepad, const glm::vec2& moveKeys, bool dpadHeld)
{
	return moveKeysPressed(moveKeys) ? dpadHeld : lastInputWasGamepad;
}

struct CursorLatch
{
	bool lastInputWasGamepad;
	std::optional<glm::vec2> anchor;
};

inline CursorLatch lastInputWasGamepadAfterCursor(
	bool lastInputWasGamepad, const std::optional<glm::vec2>& anchor, const glm::vec2& cursor)
{
	if (!anchor.has_value() || !lastInputWasGamepad)
		return { lastInputWasGamepad, cursor };
	if (glm::length(cursor - *anchor) < kCursorLatchMinPixels)
		return { true, anchor };
	return { false, cursor };
}

} // namespace stickRouting
} // namespace dInput
