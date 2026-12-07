#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/BrawlerHitDetectionSystem-rationale.md · docs/BrawlerHitDetectionSystem-guards.md
// Design: og-netcode-v2-field-defects impl/design_hit_detection_system.md (task 9, option C)

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

#include "OGSimulation/SimulatableList.h"
#include "OGSimulation/StorageView.h"
#include "OGSimulation/SystemsExecutor.h"
#include "OGSimulation/SimulationTimeContext.h"
#include "OGSimulation/SystemRoleAffinity.h"
#include "OGSimulation/SpatialQueryResult.h"
#include "OGSimulation/OGAssert.h"
#include "OGSimulation/SimulationFrame.h"
#include "OGSimulation/SurfaceFrame.h"
#include "OGBrawler/SimulatableBrawler.h"
#include "OGBrawler/Attacks/Radial/DAttackRadialSimulation.h"
#include "OGBrawler/Attacks/Projectile/BrawlerProjectileHitDetection.h"
#include "OGBrawler/Guard/GuardSeam.h"
#include "OGBrawler/Attacks/Radial/DAttackRadialSequence.h"
#include "OGBrawler/Attack/DAttackSequenceId.h"
#include "OGBrawler/CollisionCategoryConstants.h"
#include "OGBrawler/SimCharacterId.h"
#include "glm/vec2.hpp"
#include "glm/vec3.hpp"
#include "glm/mat4x4.hpp"
#include "glm/common.hpp"
#include "glm/geometric.hpp"
#include "glm/gtc/matrix_transform.hpp"
#include "OGSimulation/SimTrig.h"

#include "OGSimulation/CompilerControl.h"
OGSIM_OPTIMIZE_OFF

namespace brawlerHitDetection
{

struct TargetCapsule
{
	float radius;
	float halfHeight;
};

inline constexpr int kCapsuleBandSamples = 17;
static_assert(kCapsuleBandSamples % 2 == 1 && kCapsuleBandSamples >= 3,
	"brawlerHitDetection::kCapsuleBandSamples must be odd and at least 3: the middle sample is the capsule centre "
	"(every hit of the pre-task-20 point test stays a hit) and the first and last are the segment's endpoints. "
	"Replaces a guard entry for the sample-count rule (og-ground-aligned-attacks task 20).");

constexpr float capsuleBandSampleFraction(int k)
{
	return static_cast<float>(2 * k) / static_cast<float>(kCapsuleBandSamples - 1) - 1.f;
}
static_assert(capsuleBandSampleFraction(kCapsuleBandSamples / 2) == 0.f
		&& capsuleBandSampleFraction(0) == -1.f
		&& capsuleBandSampleFraction(kCapsuleBandSamples - 1) == 1.f,
	"brawlerHitDetection::capsuleBandSampleFraction must put the middle sample exactly on the capsule centre and the "
	"first and last exactly on the segment's endpoints. Replaces a guard entry for the centre-sample rule "
	"(og-ground-aligned-attacks task 20).");

// ∴D-07  docs/BrawlerHitDetectionSystem-rationale.md
inline bool capsuleOverlapsAttackBand(const glm::vec3& pivot, const glm::vec3& axis, const DAttackCircle& circle,
	const glm::vec3& centre, const TargetCapsule& capsule)
{
	const float h = capsule.halfHeight - capsule.radius;
	OG_CHECK(h >= 0.f,
		"brawlerHitDetection::capsuleOverlapsAttackBand - the capsule's halfHeight is smaller than its radius. "
		"halfHeight is the TOTAL half height including the caps (the CapsuleGeometry convention).");
	const float innerRadius = circle.getInnerRadius();
	const float outerRadius = circle.getOuterRadius();
	const float halfThickness = circle.getHalfThickness();
	const float radiusSquared = capsule.radius * capsule.radius;
	for (int k = 0; k < kCapsuleBandSamples; ++k)
	{
		const float s = h * capsuleBandSampleFraction(k);
		const glm::vec3 q = simFrame::withHeight(centre, simFrame::height(centre) + s);
		const glm::vec3 d = q - pivot;
		// ⛔G-02  docs/BrawlerHitDetectionSystem-guards.md
		const float z = glm::dot(d, axis);
		const float rho = glm::length(d - z * axis);
		const float dRho = glm::max(glm::max(innerRadius - rho, rho - outerRadius), 0.f);
		// ⛔G-03  docs/BrawlerHitDetectionSystem-guards.md
		const float dZ = glm::max(glm::abs(z) - halfThickness, 0.f);
		if (dRho * dRho + dZ * dZ < radiusSquared)
			return true;
	}
	return false;
}

// ∴D-01  docs/BrawlerHitDetectionSystem-rationale.md
template <typename PhysicsReaderType, typename SpatialQueryAdapterType, typename TargetIdResolverType>
void detectRadialHits(float deltaSeconds,
	const dAttackRadialSimulation::StaticData& staticData,
	const TargetCapsule& targetCapsule,
	const dAttackRadialSimulation::InitialConditions& initialConditions,
	const dAttackRadialSimulation::State& state,
	const dAttackRadialSimulation::RuntimeBindings& bindings,
	dAttackRadialSimulation::DerivedState& derivedState,
	const PhysicsReaderType& physics,
	SpatialQueryAdapterType& queryAdapter,
	const TargetIdResolverType& resolveTargetId)
{
	using namespace dAttackRadialSimulation;

	// ⛔G-13  docs/BrawlerHitDetectionSystem-guards.md
	derivedState.editHitsThisTick().clear();
	derivedState.editGuardBlockedThisTick() = false;
	derivedState.editGuardHits().clear();

	// ⛔G-01  docs/BrawlerHitDetectionSystem-guards.md
	if (state.currenSequenceId == InvalidAttackSequenceId
		|| initialConditions.activeAttackSequence == InvalidAttackSequenceId
		|| state.currenSequenceId != initialConditions.activeAttackSequence
		|| state.currenSequenceId >= staticData.getAttackSequences().size())
		return;
	OG_CHECK(state.attackTimer > 0.f,
		"brawlerHitDetection::detectRadialHits - the radial's State and InitialConditions name the "
		"same valid sequence but attackTimer is not positive. The previous tick's swing branch "
		"leaves attackTimer >= deltaSeconds for this preIntegrate to read; see G-01.");

	const auto isRecorded = [&state](SimCharacterId id) {
		return std::find(state.hitTargets.begin(), state.hitTargets.end(), id) != state.hitTargets.end();
	};
	const std::size_t recordedTargets = static_cast<std::size_t>(std::count_if(
		state.hitTargets.begin(), state.hitTargets.end(),
		[](SimCharacterId id) { return id != SimCharacterId::None; }));
	// ⛔G-15  docs/BrawlerHitDetectionSystem-guards.md
	if (recordedTargets >= kMaxHitTargetsPerSwing)
		return;

	const auto& activeAttackSequence = staticData.getAttackSequences()[initialConditions.activeAttackSequence];

	const glm::mat4x4 rootTransform = physics.getBodyTransform(bindings.ownBodyId);
	const glm::vec3 rootTranslation = glm::vec3(rootTransform[3]);

	const glm::vec4 defaultForward4(DAttackRadialSequence::defaultForward(), 0.f);
	const glm::vec3 currentDirection = glm::vec3(rootTransform * defaultForward4);

	const glm::mat4 initialRotation = simTrig::rotate(glm::mat4(1.f), initialConditions.initialAimAngle, initialConditions.initialAimRotationAxis);
	const glm::vec3 worldSequenceRotationAxis = glm::vec3(initialRotation * glm::vec4(activeAttackSequence.getRotationAxis(), 0.f));

	const auto currentAttackSegment = getAttackSegment(initialConditions, staticData, currentDirection);
	if (currentAttackSegment.state != DAttackRadialSequenceState::Damaging)
		return;

	for (const auto& volumeId : bindings.queryVolumeIds)
		queryAdapter.setVolumeParentTransform(volumeId, rootTransform);

	SpatialQueryReport queryReport = queryAdapter.overlap(bindings.queryVolumeIds);

	if (queryReport.empty())
		return;

	struct RootHitData
	{
		BodyId rootBodyId;
		SimCharacterId targetId = SimCharacterId::None;
		unsigned int guardHitIndex = 1337;
		unsigned int bodyHitIndex = 1337;
	};
	std::vector<RootHitData> actorHits;

	for (size_t i = 0; i < queryReport.size(); ++i)
	{
		const auto& hit = queryReport[i];

		const SimCharacterId targetId = resolveTargetId(hit.rootBodyId);
		// ⛔G-16  docs/BrawlerHitDetectionSystem-guards.md
		if (targetId == SimCharacterId::None || isRecorded(targetId))
			continue;

		const glm::vec3 hitDirection = hit.objectPosition - rootTranslation;

		// ⛔G-19  docs/BrawlerHitDetectionSystem-guards.md
		const float signedDistanceAlongRotationAxis = glm::dot(hitDirection, worldSequenceRotationAxis);
		const glm::vec3 hitDirectionOnRotationPlane = hitDirection - signedDistanceAlongRotationAxis * worldSequenceRotationAxis;

		if (!capsuleOverlapsAttackBand(rootTranslation, worldSequenceRotationAxis, staticData.getAttackCircle(),
				hit.objectPosition, targetCapsule))
			continue;

		// ⛔G-20  docs/BrawlerHitDetectionSystem-guards.md
		if (glm::dot(hitDirectionOnRotationPlane, hitDirectionOnRotationPlane) <= 0.f)
			continue;

		const glm::vec3 normalizedHitDirection = glm::normalize(hitDirectionOnRotationPlane);
		const auto hitAttackSegment = getAttackSegment(initialConditions, staticData, normalizedHitDirection);

		if (currentAttackSegment.index != hitAttackSegment.index)
			continue;

		{
			auto findIt = std::find_if(actorHits.begin(), actorHits.end(), [&hit](const RootHitData& hitData) {
				return hitData.rootBodyId == hit.rootBodyId;
				});
			if (findIt == actorHits.end())
			{
				// ∴D-02  docs/BrawlerHitDetectionSystem-rationale.md
				actorHits.push_back({ hit.rootBodyId, targetId, 1337, 1337 });
				findIt = actorHits.end() - 1;
			}

			if (hit.objectCategories.contains(collisionCategory::guard))
				findIt->guardHitIndex = static_cast<unsigned int>(i);
			else if (hit.objectCategories.contains(collisionCategory::body))
				findIt->bodyHitIndex = static_cast<unsigned int>(i);
		}
	}

	// ⛔G-04  docs/BrawlerHitDetectionSystem-guards.md
	const float swingTimer = state.attackTimer - deltaSeconds;
	// ⛔G-05  docs/BrawlerHitDetectionSystem-guards.md
	const float authoredAngularVelocity =
		activeAttackSequence.getAngularVelocity(swingTimer);
	auto swingTangentAt = [&](const glm::vec3& objectPosition) -> glm::vec3
	{
		const glm::vec3 direction = objectPosition - rootTranslation;
		const glm::vec3 onPlane = direction
			- glm::dot(direction, worldSequenceRotationAxis) * worldSequenceRotationAxis;
		// ⛔G-06  docs/BrawlerHitDetectionSystem-guards.md
		if (glm::dot(onPlane, onPlane) <= 0.f)
			return glm::vec3(0.f);
		const glm::vec3 tangent = glm::cross(worldSequenceRotationAxis, glm::normalize(onPlane));
		return authoredAngularVelocity < 0.f ? -tangent : tangent;
	};

	// ⛔G-17  docs/BrawlerHitDetectionSystem-guards.md
	auto registerAttackHit = [&derivedState](const DAttackHit& registered)
	{
		derivedState.editHitsThisTick().push_back(registered);
	};

	for (const auto& actorHit : actorHits)
	{
		if (recordedTargets + derivedState.getHitsThisTick().size() >= kMaxHitTargetsPerSwing)
			break;

		if (actorHit.bodyHitIndex == 1337)
			continue;

		if(actorHit.guardHitIndex == 1337)
		{
			const auto& hit = queryReport[actorHit.bodyHitIndex];
			registerAttackHit({ hit.objectPosition, hit.rootBodyId,
				swingTangentAt(hit.objectPosition), actorHit.targetId });
		}
		else
		{
			const auto& hit = queryReport[actorHit.guardHitIndex];
			const brawlerGuard::GuardPose guardPose = brawlerGuard::poseOf(hit.bodyId, physics);

			// ∴D-03  docs/BrawlerHitDetectionSystem-rationale.md
			auto weaponHitIndicatorPositionIn = [&](const glm::vec3& weaponDirection, const glm::vec3& attacker, const glm::vec3& opponent) -> glm::vec3 {
				const glm::vec2 weaponDirXY = glm::normalize(simFrame::planar(weaponDirection));
				const glm::vec2 attackerXY = simFrame::planar(attacker);
				const glm::vec2 opponentXY = simFrame::planar(opponent);
				const glm::vec2 v = attackerXY - opponentXY;
				const float innerR = staticData.getAttackCircle().getInnerRadius();
				const float outerR = staticData.getAttackCircle().getOuterRadius();
				const float b = glm::dot(v, weaponDirXY);
				const float c = glm::dot(v, v) - innerR * innerR;
				const float discriminant = b * b - c;
				float t;
				if (discriminant >= 0.f)
					t = -b - std::sqrt(discriminant);
				else
					t = glm::dot(opponentXY - attackerXY, weaponDirXY);
				t = glm::clamp(t, 0.f, outerR);
				return simFrame::compose(glm::vec2(attackerXY.x + t * weaponDirXY.x, attackerXY.y + t * weaponDirXY.y),
					simFrame::height(opponent));
			};
			auto weaponHitIndicatorPosition = [&]() -> glm::vec3 {
				constexpr glm::vec3 up = simFrame::kUp;
				const glm::vec3 swingUp = glm::mat3(initialRotation) * up;
				const glm::vec3 local = weaponHitIndicatorPositionIn(
					surfaceFrame::tiltFromSurface(swingUp, currentDirection),
					surfaceFrame::tiltFromSurface(swingUp, rootTranslation),
					surfaceFrame::tiltFromSurface(swingUp, hit.objectPosition));
				return surfaceFrame::tiltToSurface(swingUp, local);
			};

			// ∴D-04  docs/BrawlerHitDetectionSystem-rationale.md
			if (brawlerGuard::respond(guardPose, brawlerGuard::Swing{ rootTranslation, hit.objectPosition,
					swingLaneOf(initialConditions.activeAttackSequence) }) == brawlerGuard::GuardOutcome::Blocked)
			{
				derivedState.editGuardBlockedThisTick() = true;
				derivedState.editGuardHits().push_back({ weaponHitIndicatorPosition(), hit.rootBodyId });
				// ⛔G-08  docs/BrawlerHitDetectionSystem-guards.md
				break;
			}

			registerAttackHit({ hit.objectPosition, hit.rootBodyId,
				swingTangentAt(hit.objectPosition), actorHit.targetId });
		}
	}
}

// One character's melee detection for the previous tick, read off the state its integrate left.
template <typename PhysicsReaderType, typename SpatialQueryAdapterType, typename TargetIdResolverType>
void detectRadialHits(float deltaSeconds,
	SimulatableBrawler& attacker,
	const simulatableBrawler::StaticData& staticData,
	const PhysicsReaderType& physics,
	SpatialQueryAdapterType& queryAdapter,
	const TargetIdResolverType& resolveTargetId)
{
	auto& allState = attacker.editAllState();
	const auto& state = allState.getState();
	detectRadialHits(deltaSeconds,
		staticData.m_attackSimulationStaticData,
		TargetCapsule{ staticData.m_movementStaticData.capsuleRadius, staticData.m_movementStaticData.capsuleHalfHeight },
		state.get<dAttackRadialSimulation::InitialConditions>(),
		state.get<dAttackRadialSimulation::State>(),
		attacker.getPhysicsComposite().get<dAttackRadialSimulation::PhysicsDeclaration>().bindings,
		allState.editDerivedState().edit<dAttackRadialSimulation::DerivedState>(),
		physics, queryAdapter, resolveTargetId);
}

// ∴D-05  docs/BrawlerHitDetectionSystem-rationale.md
template <typename PhysicsReaderType, typename SpatialQueryAdapterType>
class System
{
public:
	using RequiredSimulatables = SimulatableList<SimulatableBrawler>;

	// ⛔G-09  docs/BrawlerHitDetectionSystem-guards.md
	static constexpr SystemRoleAffinity kRoleAffinity = SystemRoleAffinity::AllRoles;

	// ⛔G-10  docs/BrawlerHitDetectionSystem-guards.md
	System(const PhysicsReaderType& physics, SpatialQueryAdapterType& queryAdapter)
		: m_physics(&physics)
		, m_queryAdapter(&queryAdapter)
	{}

	const PhysicsReaderType& physicsAdapter() const { return *m_physics; }
	SpatialQueryAdapterType& queryAdapter() const { return *m_queryAdapter; }

	void preIntegrate(const SimulationTimeStep& step,
	                  StorageView<SimulatableBrawler> view,
	                  const simulatableBrawler::StaticData& staticData)
	{
		std::vector<std::pair<unsigned int, SimulatableBrawler*>> ordered;
		view.forEachSimulatable<SimulatableBrawler>(
			[&ordered](unsigned int id, SimulatableBrawler& brawler)
			{
				ordered.emplace_back(id, &brawler);
			});
		// ⛔G-11  docs/BrawlerHitDetectionSystem-guards.md
		std::sort(ordered.begin(), ordered.end(),
			[](const auto& a, const auto& b) { return a.first < b.first; });

		// ⛔G-12  docs/BrawlerHitDetectionSystem-guards.md
		const auto resolveTargetId = [this](BodyId rootBodyId) {
			const auto found = m_targetIdByRootBodyId.find(rootBodyId.value);
			return found == m_targetIdByRootBodyId.end() ? SimCharacterId::None : found->second;
		};
		for (const auto& [id, attacker] : ordered)
			detectRadialHits(step.getDeltaSeconds(), *attacker, staticData, *m_physics, *m_queryAdapter,
				resolveTargetId);

		std::vector<ProjectileShooter> shooters;
		shooters.reserve(ordered.size());
		for (const auto& [id, shooter] : ordered)
			shooters.push_back(projectileShooterOf(*shooter));
		// ⛔G-14  docs/BrawlerHitDetectionSystem-guards.md
		detectProjectileHits(step.getDeltaSeconds(), step.getTick(), staticData.m_projectileStaticData,
			shooters, *m_physics, *m_queryAdapter);
	}

	void postIntegrate(const SimulationTimeStep& /*step*/,
	                   StorageView<SimulatableBrawler> /*view*/,
	                   const simulatableBrawler::StaticData& /*staticData*/)
	{
	}

	void onCharacterRegistered(unsigned int id,
	                           StorageView<SimulatableBrawler> view,
	                           const simulatableBrawler::StaticData& /*staticData*/)
	{
		OG_CHECK(id <= SimCharacterIdAllocator::kLastAssignable,
			"brawlerHitDetection::System::onCharacterRegistered - the storage key is not a SimCharacterId. "
			"The hit ledger records this key as a 1-byte peer-stable id (og-netcode-v2-field-defects task 27).");
		const std::uint32_t rootBodyId = view.get<SimulatableBrawler>(id).getCharacterBindings().capsuleBodyId.value;
		// ⛔G-18  docs/BrawlerHitDetectionSystem-guards.md
		m_targetIdByRootBodyId[rootBodyId] = static_cast<SimCharacterId>(id);
	}

	void onCharacterUnregistered(unsigned int id,
	                             StorageView<SimulatableBrawler> /*view*/,
	                             const simulatableBrawler::StaticData& /*staticData*/)
	{
		for (auto it = m_targetIdByRootBodyId.begin(); it != m_targetIdByRootBodyId.end(); )
		{
			if (it->second == static_cast<SimCharacterId>(id))
				it = m_targetIdByRootBodyId.erase(it);
			else
				++it;
		}
	}

private:
	const PhysicsReaderType* m_physics;
	SpatialQueryAdapterType* m_queryAdapter;
	std::unordered_map<std::uint32_t, SimCharacterId> m_targetIdByRootBodyId;
};

// ∴D-06  docs/BrawlerHitDetectionSystem-rationale.md
template <typename SystemT, typename... SystemTs>
constexpr std::size_t systemIndexOf()
{
	constexpr bool matches[] = { std::is_same_v<SystemT, SystemTs>..., false };
	for (std::size_t i = 0; i < sizeof...(SystemTs); ++i)
		if (matches[i])
			return i;
	return sizeof...(SystemTs);
}

template <typename ExecutorT, typename FirstT, typename SecondT>
struct FiresBefore : std::false_type {};

template <typename SimulatablesList, typename StaticDataT, typename... SystemTs,
          typename FirstT, typename SecondT>
struct FiresBefore<SimulationSystemsExecutor<SimulatablesList, StaticDataT, SystemTs...>, FirstT, SecondT>
	: std::bool_constant<
		systemIndexOf<FirstT, SystemTs...>() < sizeof...(SystemTs)
		&& systemIndexOf<SecondT, SystemTs...>() < sizeof...(SystemTs)
		&& systemIndexOf<FirstT, SystemTs...>() < systemIndexOf<SecondT, SystemTs...>()>
{};

template <typename ExecutorT, typename FirstT, typename SecondT>
inline constexpr bool firesBefore = FiresBefore<ExecutorT, FirstT, SecondT>::value;

} // namespace brawlerHitDetection

OGSIM_OPTIMIZE_ON
