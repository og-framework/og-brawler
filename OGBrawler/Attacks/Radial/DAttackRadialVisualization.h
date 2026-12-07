#pragma once
// SPDX-License-Identifier: BUSL-1.1

#include <vector>
#include "glm/vec3.hpp"
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include "OGBrawler/Attacks/Radial/DAttackRadialSimulation.h"
#include "OGBrawler/Attack/DAttackSequenceId.h"
#include "OGBrawler/Attacks/Radial/DAttackCircle.h"
#include "OGSimulation/DMathUtil.h"
#include "OGBrawler/Attacks/Radial/DAttackVisualizationUtils.h"

#include "OGSimulation/CompilerControl.h"
OGSIM_OPTIMIZE_OFF


class DAttackRadialSequence;

namespace dAttackRadialVisualization
{

// Draw alpha for the WindUp/WindDown swing segment - hand-tuned by the user in PIE
// (bracket 150 -> 80 -> 65 -> 45); below the wedge's brightest band (80). The hue is
// dAttackVisualizationUtils::kAttackDirectionColorId, shared with the indicator wedge.
inline constexpr unsigned int kWindUpWindDownAlpha = 45u;
// Draw alpha for the Damaging swing segment - drawSegmentSolid's old default, kept so the red "your hit is live now" segment looks exactly as it does today.
inline constexpr unsigned int kDamagingAlpha = 150u;

class State
{
public:
	State()
	{}
};

//////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

template <typename RendererFunctorType, typename LoggingFunctorType>
class Input
{
public:
	Input(float deltaTime,
		const glm::vec3& aimDirection,
		RendererFunctorType rendererFunctorImpl,
		LoggingFunctorType loggingFunctor)
		: m_deltaTime(deltaTime)
		, aimDirection(aimDirection)
		, rendererFunctorImpl(rendererFunctorImpl)
		, loggingFunctor(loggingFunctor)
	{}

	const glm::vec3& getAimDirection() const { return aimDirection; }
	float getDeltaTime() const { return m_deltaTime; }
	RendererFunctorType getRendererFunctorImpl() const { return rendererFunctorImpl; }
	LoggingFunctorType getLoggingFunctor() const { return loggingFunctor; }

private:
	Input() = default;

	float m_deltaTime;
	const glm::vec3 aimDirection;
	RendererFunctorType rendererFunctorImpl;
	LoggingFunctorType loggingFunctor;
};

template <typename RendererFunctorType, typename LoggingFunctorType>
void visualize(const Input<RendererFunctorType, LoggingFunctorType>& input,
	const dAttackRadialSimulation::State& simulationState,
	const dAttackRadialSimulation::InitialConditions& simulationInitialConditions,
	const dAttackRadialSimulation::DerivedState& radialSimulationDerivedState,
	const dAttackRadialSimulation::StaticData& radialSimulationStaticData,
	State& state)
{
	const DAttackCircle& circle = radialSimulationStaticData.getAttackCircle();
	auto rendererFunctor = input.getRendererFunctorImpl();

	const glm::mat4 rootTransform = glm::translate(glm::mat4(1.f), simulationState.bodyState.position)
	                               * glm::mat4_cast(simulationState.bodyState.rotation);
	const glm::vec3 rootTranslation = glm::vec3(rootTransform[3]);
	glm::mat3 rootRotation = glm::mat3(rootTransform);

	const glm::vec4 defaultForward4(DAttackRadialSequence::defaultForward(), 0.f);
	const glm::vec3 currentDirection = glm::vec3(rootTransform * defaultForward4);
	input.getLoggingFunctor().logVec3("dAttackRadialVisualization currentDirection: ", currentDirection);


	if (isRealAttackSequence(simulationInitialConditions.activeAttackSequence))
	{
		const DAttackRadialSequence& sequence = radialSimulationStaticData.getAttackSequences()[simulationInitialConditions.activeAttackSequence];
		const DAttackSegment segment = dAttackRadialSimulation::getAttackSegment(simulationInitialConditions, radialSimulationStaticData, currentDirection);
		input.getLoggingFunctor().logInt("dAttackRadialVisualization active segment: ", segment.index);

		const unsigned int colorId = [&segment]()
			{
				if (segment.state == DAttackRadialSequenceState::Damaging)
					return 0u;
				else
					return dAttackVisualizationUtils::kAttackDirectionColorId;
			}();

		// The one drawSegmentSolid call below serves BOTH the Damaging and the
		// WindUp/WindDown segment, so the alpha is state-selected exactly like the
		// colour id above. Damaging keeps the old default 150 (unchanged on purpose).
		const unsigned int segmentAlpha =
			(segment.state == DAttackRadialSequenceState::Damaging)
				? kDamagingAlpha
				: kWindUpWindDownAlpha;

		if (segment.state != DAttackRadialSequenceState::Idle)
		{
			const glm::mat4 initialRotation = glm::rotate(glm::mat4(1.f), simulationInitialConditions.initialAimAngle, simulationInitialConditions.initialAimRotationAxis);
			const glm::vec4 initialDirection = initialRotation * defaultForward4;
			const glm::vec3 worldSequenceRotationAxis = glm::vec3(initialRotation * glm::vec4(sequence.getRotationAxis(), 0.f));
			input.getLoggingFunctor().logVec3("dAttackRadialVisualization attackSequence wNormal: ", worldSequenceRotationAxis);
			const glm::mat4 segmentMiddleRotation = glm::rotate(glm::mat4(1.f), segment.startAngle + (segment.endAngle - segment.startAngle) * 0.5f, worldSequenceRotationAxis);
			glm::vec3 segmentDirection = glm::vec3(segmentMiddleRotation * initialDirection);
			//dAttackVisualizationUtils::drawSegmentOutline(rendererFunctor, rootTranslation, segmentDirection, worldSequenceRotationAxis, segment.endAngle - segment.startAngle, circle.getOuterRadius(), circle.getInnerRadius(), colorId, 3.f);
			dAttackVisualizationUtils::drawSegmentSolid(rendererFunctor, rootTranslation, segmentDirection, worldSequenceRotationAxis, segment.endAngle - segment.startAngle, circle.getOuterRadius(), circle.getInnerRadius(), colorId, 0.03f, segmentAlpha);
		}
	}

	// Active-swing weapon visualization — replaces the previous thick blue line with the
	// shared drawWeapon helper (handle line + shaft rectangle + triangle tip + mid-line).
	// Only rendered while the radial sim is actively running an attack sequence; when Idle
	// no weapon is shown (no swing in progress).
	//
	// Weapon geometry:
	//   handleStart = rootTranslation (character center)
	//   handleEnd   = rootTranslation + currentDirection · innerRadius
	//                 (the handle spans the interior of the character's swing envelope)
	//   weaponEnd   = rootTranslation + currentDirection · outerRadius (blade tip)
	//   shaftPerp   = perpendicular to weapon axis, IN the swing plane (which is the
	//                 plane perpendicular to worldSequenceRotationAxis). Computed via
	//                 cross(currentDirection, rotationAxis) — makes the shaft look flat
	//                 along the swing direction regardless of seq (horizontal for L/R,
	//                 vertical for the forward-thrust seq).
	if (isRealAttackSequence(simulationInitialConditions.activeAttackSequence))
	{
		// Recompute the rotation axis at this scope (the earlier segment-draw block
		// declares it as a local; keep separate blocks separate — same computation, cheap).
		const DAttackRadialSequence& activeSeq = radialSimulationStaticData.getAttackSequences()[simulationInitialConditions.activeAttackSequence];
		const glm::mat4 initialAimRotation = glm::rotate(glm::mat4(1.f),
			simulationInitialConditions.initialAimAngle,
			simulationInitialConditions.initialAimRotationAxis);
		const glm::vec3 worldSequenceRotationAxis = glm::vec3(initialAimRotation * glm::vec4(activeSeq.getRotationAxis(), 0.f));

		const glm::vec3 handleStart = rootTranslation;
		const glm::vec3 handleEnd   = rootTranslation + currentDirection * circle.getInnerRadius();
		const glm::vec3 bladeTip    = rootTranslation + currentDirection * circle.getOuterRadius();
		const glm::vec3 shaftPerp   = glm::normalize(glm::cross(currentDirection, worldSequenceRotationAxis));

		dAttackVisualizationUtils::drawWeapon(rendererFunctor,
			handleStart, handleEnd, bladeTip, shaftPerp,
			0 /*Red*/, 0.04f /*handleThickness*/, 0.15f /*shaftWidth*/, 0.15f /*triangleSide*/);
	}

	// [hit-resolution T4] The world-space red-point body-hit loop was removed here:
	// body hits are routed manager-side (T3), not drawn as viz markers. Body
	// hits are shown target-side via the HitFlinch sphere (DAttackTargetVisualizationTwo).
	// Guard-hit indicator: 0.15 m blue (colorId 2) sphere at every position where the
	// weapon intersected another character's guard. Populated by brawlerHitDetection::detectRadialHits alongside guardBlockedThisTick.
	for (const auto& hit : radialSimulationDerivedState.getGuardHits())
		rendererFunctor.drawSphere(hit.position, 0.15f, 2, 0.333f);
}


template <typename RendererFunctorType, typename LoggingFunctorType>
void visualize2(const Input<RendererFunctorType, LoggingFunctorType>& input,
	const dAttackRadialSimulation::State& simulationState,
	const dAttackRadialSimulation::InitialConditions& simulationInitialConditions,
	const dAttackRadialSimulation::DerivedState& radialSimulationDerivedState,
	const dAttackRadialSimulation::StaticData& radialSimulationStaticData,
	State& state)
{
	const DAttackCircle& circle = radialSimulationStaticData.getAttackCircle();
	auto rendererFunctor = input.getRendererFunctorImpl();

	const glm::mat4 rootTransform = glm::translate(glm::mat4(1.f), simulationState.bodyState.position)
	                               * glm::mat4_cast(simulationState.bodyState.rotation);
	const glm::vec3 rootTranslation = glm::vec3(rootTransform[3]);
	glm::mat3 rootRotation = glm::mat3(rootTransform);

	const glm::vec4 defaultForward4(DAttackRadialSequence::defaultForward(), 0.f);
	const glm::vec3 currentDirection = glm::vec3(rootTransform * defaultForward4);
	input.getLoggingFunctor().logVec3("dAttackRadialVisualization currentDirection: ", currentDirection);

	//{
	//	const glm::vec3 moveDirection = glm::normalize(glm::vec3(input.getMoveDirectionWorld()));
	//	const glm::vec3 moveDirectionXY = glm::normalize(glm::vec3(moveDirection.x, moveDirection.y, 0.f));

	//	const glm::vec3 aimDirection = glm::normalize(input.getAimDirection());
	//	const glm::vec3 aimDirectionXY = glm::normalize(glm::vec3(input.getAimDirection().x, input.getAimDirection().y, 0.f));
	//	const glm::vec4 aimDirectionXY4 = glm::vec4(aimDirectionXY, 0.f);

	//	const float angle = glm::acos(glm::dot(aimDirection, moveDirectionXY));
	//	const float signedAngle = glm::sign(glm::cross(aimDirectionXY, moveDirectionXY).z) * angle;

	//	const float attackDirectionAngleIncrement = glm::pi<float>() / 6.f;
	//	const float sideAngle = (glm::pi<float>() / 2.f) - (attackDirectionAngleIncrement);

	//	const glm::vec3 attackAxis = [angle, &moveDirectionXY, &aimDirectionXY]() {
	//		if(angle < 0.01f)
	//			return glm::vec3(0.f, 0.f, 1.f);
	//		else
	//			return glm::normalize(glm::cross(moveDirectionXY, aimDirectionXY));
	//	}();
	//	const glm::vec3 attackSegmentRoot = glm::vec3(rootTransform[3]) + glm::vec3(0.f, 0.f, 5.f);

	//	//Visualize angle intervals where the different attack directions will occur
	//	//dAttackVisualizationUtils::drawSegmentOutline(rendererFunctor, attackSegmentRoot, aimDirectionXY, attackAxis, attackDirectionAngleIncrement * 2, radialSimulationStaticData.getAttackCircle().getInnerRadius() * 0.5f, 0.f, 0, 1.f);
	//	//glm::mat4 leftMiddlePointAttackRotation = glm::rotate(glm::mat4(1.f), sideAngle, attackAxis);
	//	//glm::vec3 leftMiddlePointDirection = glm::vec3(leftMiddlePointAttackRotation * aimDirectionXY4);
	//	//glm::mat4 rightMiddlePointAttackRotation = glm::rotate(glm::mat4(1.f), sideAngle, -attackAxis);
	//	//glm::vec3 rightMiddlePointDirection = glm::vec3(rightMiddlePointAttackRotation * aimDirectionXY4);
	//	//dAttackVisualizationUtils::drawSegmentOutline(rendererFunctor, attackSegmentRoot, leftMiddlePointDirection, attackAxis, sideAngle, radialSimulationStaticData.getAttackCircle().getInnerRadius() * 0.5f, 1.f, 0, 1.f);
	//	//dAttackVisualizationUtils::drawSegmentOutline(rendererFunctor, attackSegmentRoot, rightMiddlePointDirection, -attackAxis, sideAngle, radialSimulationStaticData.getAttackCircle().getInnerRadius() * 0.5f, 1.f, 0, 1.f);

	//	if (glm::length(input.getMoveDirection()) < 0.00001f || (signedAngle < attackDirectionAngleIncrement && signedAngle > -attackDirectionAngleIncrement))
	//	{
	//		const float forwardIndicatorAngle = glm::pi<float>() / 8.f;
	//		//dAttackVisualizationUtils::drawSegmentSolid(rendererFunctor, attackSegmentRoot, aimDirectionXY, attackAxis, attackDirectionAngleIncrement*2, radialSimulationStaticData.getAttackCircle().getInnerRadius() * 0.5f, 1.0f, 0, 1.f);
	//		dAttackVisualizationUtils::drawSegmentSolid(rendererFunctor, attackSegmentRoot, aimDirectionXY, attackAxis, attackDirectionAngleIncrement*0.5f, radialSimulationStaticData.getAttackCircle().getOuterRadius(), radialSimulationStaticData.getAttackCircle().getInnerRadius(), 0, 1.f);
	//	}
	//	else
	//	{
	//		const float sideIndicatorAngle = glm::pi<float>() / 8.f;
	//		glm::mat4 sideIndicatorRotation = glm::rotate(glm::mat4(1.f), sideIndicatorAngle*0.5f, -attackAxis);
	//		glm::vec3 sideIndicatorDirection = glm::vec3(sideIndicatorRotation * aimDirectionXY4);
	//		//dAttackVisualizationUtils::drawSegmentSolid(rendererFunctor, attackSegmentRoot, rightMiddlePointDirection, attackAxis, sideAngle, radialSimulationStaticData.getAttackCircle().getInnerRadius() * 0.5f, 1.f, 0, 1.f);
	//		dAttackVisualizationUtils::drawSegmentSolid(rendererFunctor, attackSegmentRoot, sideIndicatorDirection, attackAxis, sideIndicatorAngle, radialSimulationStaticData.getAttackCircle().getOuterRadius(), radialSimulationStaticData.getAttackCircle().getInnerRadius(), 0, 1.f);
	//	}
	//}
	

	if (isRealAttackSequence(simulationInitialConditions.activeAttackSequence))
	{
		const DAttackRadialSequence& sequence = radialSimulationStaticData.getAttackSequences()[simulationInitialConditions.activeAttackSequence];
		const DAttackSegment segment = dAttackRadialSimulation::getAttackSegment(simulationInitialConditions, radialSimulationStaticData, currentDirection);
		input.getLoggingFunctor().logInt("dAttackRadialVisualization active segment: ", segment.index);

		const unsigned int colorId = [&segment]()
			{
				if (segment.state == DAttackRadialSequenceState::Damaging)
					return 0u;
				else
					return dAttackVisualizationUtils::kAttackDirectionColorId;
			}();

		// The one drawSegmentSolid call below serves BOTH the Damaging and the
		// WindUp/WindDown segment, so the alpha is state-selected exactly like the
		// colour id above. Damaging keeps the old default 150 (unchanged on purpose).
		const unsigned int segmentAlpha =
			(segment.state == DAttackRadialSequenceState::Damaging)
				? kDamagingAlpha
				: kWindUpWindDownAlpha;

			if (segment.state != DAttackRadialSequenceState::Idle)
			{
				const glm::mat4 initialRotation = glm::rotate(glm::mat4(1.f), simulationInitialConditions.initialAimAngle, simulationInitialConditions.initialAimRotationAxis);
				const glm::vec4 initialDirection = initialRotation * defaultForward4;
				const glm::vec3 worldSequenceRotationAxis = glm::vec3(initialRotation * glm::vec4(sequence.getRotationAxis(), 0.f));
				input.getLoggingFunctor().logVec3("dAttackRadialVisualization attackSequence wNormal: ", worldSequenceRotationAxis);
				const glm::mat4 segmentMiddleRotation = glm::rotate(glm::mat4(1.f), segment.startAngle + (segment.endAngle - segment.startAngle) * 0.5f, worldSequenceRotationAxis);
				glm::vec3 segmentDirection = glm::vec3(segmentMiddleRotation * initialDirection);
				//dAttackVisualizationUtils::drawSegmentOutline(rendererFunctor, rootTranslation, segmentDirection, worldSequenceRotationAxis, segment.endAngle - segment.startAngle, circle.getOuterRadius(), circle.getInnerRadius(), colorId, 3.f);
				dAttackVisualizationUtils::drawSegmentSolid(rendererFunctor, rootTranslation, segmentDirection, worldSequenceRotationAxis, segment.endAngle - segment.startAngle, circle.getOuterRadius(), circle.getInnerRadius(), colorId, 0.03f, segmentAlpha);
			}
	}

	// Active-swing weapon visualization — replaces the previous thick blue line with the
	// shared drawWeapon helper (handle line + shaft rectangle + triangle tip + mid-line).
	// Only rendered while the radial sim is actively running an attack sequence; when Idle
	// no weapon is shown (no swing in progress).
	//
	// Weapon geometry:
	//   handleStart = rootTranslation (character center)
	//   handleEnd   = rootTranslation + currentDirection · innerRadius
	//                 (the handle spans the interior of the character's swing envelope)
	//   weaponEnd   = rootTranslation + currentDirection · outerRadius (blade tip)
	//   shaftPerp   = perpendicular to weapon axis, IN the swing plane (which is the
	//                 plane perpendicular to worldSequenceRotationAxis). Computed via
	//                 cross(currentDirection, rotationAxis) — makes the shaft look flat
	//                 along the swing direction regardless of seq (horizontal for L/R,
	//                 vertical for the forward-thrust seq).
	if (isRealAttackSequence(simulationInitialConditions.activeAttackSequence))
	{
		// Recompute the rotation axis at this scope (the earlier segment-draw block
		// declares it as a local; keep separate blocks separate — same computation, cheap).
		const DAttackRadialSequence& activeSeq = radialSimulationStaticData.getAttackSequences()[simulationInitialConditions.activeAttackSequence];
		const glm::mat4 initialAimRotation = glm::rotate(glm::mat4(1.f),
			simulationInitialConditions.initialAimAngle,
			simulationInitialConditions.initialAimRotationAxis);
		const glm::vec3 worldSequenceRotationAxis = glm::vec3(initialAimRotation * glm::vec4(activeSeq.getRotationAxis(), 0.f));

		const glm::vec3 handleStart = rootTranslation;
		const glm::vec3 handleEnd   = rootTranslation + currentDirection * circle.getInnerRadius();
		const glm::vec3 bladeTip    = rootTranslation + currentDirection * circle.getOuterRadius();
		const glm::vec3 shaftPerp   = glm::normalize(glm::cross(currentDirection, worldSequenceRotationAxis));

		dAttackVisualizationUtils::drawWeapon(rendererFunctor,
			handleStart, handleEnd, bladeTip, shaftPerp,
			0 /*Red*/, 0.04f /*handleThickness*/, 0.15f /*shaftWidth*/, 0.15f /*triangleSide*/);
	}

	// [hit-resolution T4] The world-space red-point body-hit loop was removed here:
	// body hits are routed manager-side (T3), not drawn as viz markers. Body
	// hits are shown target-side via the HitFlinch sphere (DAttackTargetVisualizationTwo).
	// Guard-hit indicator: 0.15 m blue (colorId 2) sphere at every position where the
	// weapon intersected another character's guard.
	for (const auto& hit : radialSimulationDerivedState.getGuardHits())
		rendererFunctor.drawSphere(hit.position, 0.15f, 2, 0.333f);
}

}

OGSIM_OPTIMIZE_ON



 