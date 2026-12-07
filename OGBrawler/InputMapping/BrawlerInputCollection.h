#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/BrawlerInputCollection-rationale.md · docs/BrawlerInputCollection-guards.md

#include "OGBrawler/BrawlerInputPackaging.h"
#include "OGBrawler/BrawlerMotionMatching.h"
#include "OGBrawler/DAttackMachineSimulationRuntimeTweakables.h"
#include "OGBrawler/InputMapping/AimPlane.h"
#include "OGBrawler/InputMapping/StickRouting.h"
#include "OGBrawler/InputSequence/GameMotions.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"
#include "OGSimulation/Mailbox.h"
#include "OGSimulation/Network/LocalInputCache.h"
#include "OGSimulation/OGAssert.h"
#include "OGSimulation/SimulationFrame.h"
#include "glm/vec2.hpp"
#include "glm/vec3.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <thread>
#include <type_traits>

namespace brawlerInputCollection
{

struct BrawlerInputSample
{
	bool hasInputComponent = false;
	glm::vec3 camForward = simFrame::kForward;
	glm::vec3 mouseAim   = glm::vec3(0.f, 0.f, 0.f);
	glm::vec2 moveKeys   = glm::vec2(0.f, 0.f);
	glm::vec2 leftStick  = glm::vec2(0.f, 0.f);
	glm::vec2 rightStick = glm::vec2(0.f, 0.f);
	bool leftAttack  = false;
	bool rightAttack = false;
	bool blockLook   = false;
	bool holdGuard   = false;
	bool lastMoveInputWasGamepad = false;
	std::optional<glm::vec3> lastAim;
	double sampledSeconds = 0.0;
};

inline dInput::stickRouting::RoutingSettings loadRoutingSettings()
{
	return dInput::stickRouting::RoutingSettings{
		dAttackMachineSimulation::g_movementScheme.load(),
		dAttackMachineSimulation::g_swapMoveAndAimSticks.load(),
		dAttackMachineSimulation::g_gamepadMoveStickFeedsAim.load(),
		dAttackMachineSimulation::g_moveStickDeadzone.load(),
		dAttackMachineSimulation::g_aimStickDeadzone.load(),
		dAttackMachineSimulation::g_backStopMaxMagnitude.load() };
}

inline dInput::stickRouting::StickSources stickSourcesOf(const BrawlerInputSample& sample)
{
	return dInput::stickRouting::StickSources{ sample.moveKeys, sample.leftStick, sample.rightStick };
}

inline dInput::stickRouting::LogicalSticks routeRawSticks(
	const BrawlerInputSample& sample, const dInput::stickRouting::RoutingSettings& settings)
{
	return dInput::stickRouting::routeSticks(stickSourcesOf(sample), settings.scheme, settings.legacySwap,
		settings.feedsAim, settings.moveDeadzone, settings.backStopMaxMagnitude);
}

inline dInput::stickRouting::DirectionSources directionSourcesOf(const BrawlerInputSample& sample)
{
	return dInput::stickRouting::DirectionSources{
		stickSourcesOf(sample),
		sample.camForward,
		sample.mouseAim,
		sample.blockLook,
		sample.lastMoveInputWasGamepad,
		sample.lastAim };
}

struct SampleReads
{
	const BrawlerInputSample& sample;
	const dInput::stickRouting::RoutingSettings settings;

	glm::vec2 getMoveStick() const { return routeRawSticks(sample, settings).move; }
	glm::vec2 getAimStick() const { return routeRawSticks(sample, settings).aim; }
	glm::vec3 buildAimDirection() const { return dInput::stickRouting::aimDirection(directionSourcesOf(sample), settings); }
	glm::vec3 buildMoveDirectionWorld() const
	{
		return dInput::stickRouting::moveDirectionWorld(directionSourcesOf(sample), settings);
	}
};

inline bool feedsSimulation(const BrawlerInputSample* const sample)
{
	return sample != nullptr && sample->hasInputComponent;
}

inline simulatableBrawler::PlayerInput buildPlayerInput(
	const BrawlerInputSample* const sample, const uint32_t tick,
	const LocalInputCache<simulatableBrawler::PlayerInput>& localInputCache,
	const dInput::stickRouting::RoutingSettings& settings)
{
	if (!feedsSimulation(sample))
		return simulatableBrawler::getZeroPlayerInput();

	// ⛔G-01  docs/BrawlerInputCollection-guards.md
	const simulatableBrawler::ContinuousInputFields continuous =
		simulatableBrawler::readContinuousInputFields(SampleReads{ *sample, settings });

	const bool leftAttack  = sample->leftAttack;
	const bool rightAttack = sample->rightAttack;

	const bool holdGuard = dInput::stickRouting::guardFreezeRequested(
		sample->holdGuard, stickSourcesOf(*sample),
		settings.scheme, settings.legacySwap, settings.feedsAim, settings.moveDeadzone, settings.backStopMaxMagnitude);

	const uint32_t triggeredActionId = simulatableBrawler::resolveTriggeredActionId(
		simulatableBrawler::DelayLineMotionHistory(localInputCache),
		tick,
		continuous,
		leftAttack,
		rightAttack,
		settings.moveDeadzone,
		brawlerAttack::gameMotions());

	return simulatableBrawler::makeSimPlayerInput(
		continuous, leftAttack, rightAttack, triggeredActionId,
		simulatableBrawler::InputFlagFields{.holdGuard = holdGuard});
}

inline simulatableBrawler::PlayerInput buildLatestVisualizationInput(
	const BrawlerInputSample& live, const dInput::stickRouting::RoutingSettings& settings)
{
	if (!live.hasInputComponent)
		return simulatableBrawler::getZeroPlayerInput();

	// ⛔G-02  docs/BrawlerInputCollection-guards.md
	return simulatableBrawler::makeVisualizationPlayerInput(
		simulatableBrawler::readContinuousInputFields(SampleReads{ live, settings }));
}

template <class AimFrame>
glm::vec3 mouseAimOnGround(const glm::dvec3& rayOrigin, const glm::dvec3& rayDirection,
	const glm::dvec3& planePoint, const std::optional<glm::vec3>& groundUp)
{
	static_assert(std::is_convertible_v<decltype(&AimFrame::aimOffsetToSim), dInput::aimPlane::AimAxes>,
		"AimFrame::aimOffsetToSim must be a static function convertible to dInput::aimPlane::AimAxes (the "
		"&aimOffsetToSim argument of the projection's unitAim call, from the component's refreshGameThreadCaches).");
	const std::optional<glm::vec3> tiltedUp =
		groundUp.has_value() ? dInput::aimPlane::tiltedPlaneUp(*groundUp) : std::optional<glm::vec3>();
	const glm::dvec3 planeNormal =
		tiltedUp.has_value() ? AimFrame::planeNormalOf(*tiltedUp) : AimFrame::worldUpPlaneNormal();
	const std::optional<glm::vec3> aim = dInput::aimPlane::unitAim(rayOrigin,
		rayDirection, planePoint, planeNormal, &AimFrame::aimOffsetToSim);
	return aim.value_or(glm::vec3(0.f, 0.f, 0.f));
}

template <class AimFrame>
glm::vec3 mouseAimFromCursorRay(const bool cursorRayFound, const glm::dvec3& rayOrigin, const glm::dvec3& rayDirection,
	const glm::dvec3& planePoint, const std::optional<glm::vec3>& groundUp)
{
	if (!cursorRayFound)
		return glm::vec3(0.f, 0.f, 0.f);
	return mouseAimOnGround<AimFrame>(rayOrigin, rayDirection, planePoint, groundUp);
}

struct SimAimFrame
{
	static glm::dvec3 planeNormalOf(const glm::vec3& up) { return glm::dvec3(up); }
	static glm::dvec3 worldUpPlaneNormal() { return glm::dvec3(simFrame::kUp); }
	static glm::vec3 aimOffsetToSim(const glm::dvec3& offset) { return glm::vec3(offset); }
};

class BrawlerInputCollection
{
public:
	BrawlerInputCollection()
		: m_sampleMailbox(std::make_unique<TripleBuffer<BrawlerInputSample>>())
	{
	}

	void setBound(const bool bound) { m_live.hasInputComponent = bound; }

	void noteMoveKeys(const glm::vec2& moveKeys, const std::optional<bool> dpadHeld)
	{
		m_live.moveKeys = moveKeys;
		if (dInput::stickRouting::moveKeysPressed(m_live.moveKeys) && dpadHeld.has_value())
			m_live.lastMoveInputWasGamepad = dInput::stickRouting::lastInputWasGamepadAfterMoveKeys(
				m_live.lastMoveInputWasGamepad, m_live.moveKeys, *dpadHeld);
	}

	void noteLeftStick(const glm::vec2& leftStick, const dInput::stickRouting::RoutingSettings& settings)
	{
		m_live.leftStick = leftStick;
		m_live.lastMoveInputWasGamepad = dInput::stickRouting::lastInputWasGamepadAfterStick(
			m_live.lastMoveInputWasGamepad, m_live.leftStick, settings.moveDeadzone);
	}

	void noteRightStick(const glm::vec2& rightStick, const dInput::stickRouting::RoutingSettings& settings)
	{
		m_live.rightStick = rightStick;
		m_live.lastMoveInputWasGamepad = dInput::stickRouting::lastInputWasGamepadAfterStick(
			m_live.lastMoveInputWasGamepad, m_live.rightStick, settings.aimDeadzone);
	}

	void toggleBlockLook() { m_live.blockLook = !m_live.blockLook; }
	void setHoldGuard(const bool held) { m_live.holdGuard = held; }
	void setLeftAttack(const bool held) { m_live.leftAttack = held; }
	void setRightAttack(const bool held) { m_live.rightAttack = held; }

	void setCamForward(const glm::vec3& camForward) { m_live.camForward = camForward; }
	void setMouseAim(const glm::vec3& mouseAim) { m_live.mouseAim = mouseAim; }

	void noteCursor(const glm::vec2& cursor)
	{
		const dInput::stickRouting::CursorLatch latch = dInput::stickRouting::lastInputWasGamepadAfterCursor(
			m_live.lastMoveInputWasGamepad, m_cursorLatchAnchor, cursor);
		m_live.lastMoveInputWasGamepad = latch.lastInputWasGamepad;
		m_cursorLatchAnchor            = latch.anchor;
	}

	void stageSample(const double sampledSeconds, const dInput::stickRouting::RoutingSettings& settings)
	{
		m_stagedSample = m_live;
		m_stagedSample.sampledSeconds = sampledSeconds;
		if (m_stagedSample.hasInputComponent)
			m_live.lastAim = SampleReads{ m_stagedSample, settings }.buildAimDirection();
	}

	void publishSample()
	{
		const std::thread::id caller = std::this_thread::get_id();
		if (m_producer == std::thread::id())
			m_producer = caller;
		OG_CHECK(m_producer == caller,
			"BrawlerInputCollection::publishSample has one producer thread: the input-sample TripleBuffer is "
			"single-producer, and the staged sample is the producer's. Was the component's comment and checkf "
			"(og-input-latency P5-15); og-brawler-bevy task 17a.");
		m_sampleMailbox->write() = m_stagedSample;
		m_sampleMailbox->publish();
	}

	const BrawlerInputSample* acquireLatestSample() { return m_sampleMailbox->acquireLatest(); }

	const BrawlerInputSample& liveSample() const { return m_live; }

private:
	BrawlerInputSample m_live;
	std::optional<glm::vec2> m_cursorLatchAnchor;
	BrawlerInputSample m_stagedSample;
	std::thread::id m_producer;
	std::unique_ptr<TripleBuffer<BrawlerInputSample>> m_sampleMailbox;
};

} // namespace brawlerInputCollection
