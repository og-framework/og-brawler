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
#include "OGBrawler/Attacks/Radial/RadialHitDetection.h"
#include "OGBrawler/Attacks/Projectile/BrawlerProjectileHitDetection.h"
#include "OGBrawler/Guard/GuardSeam.h"
#include "OGBrawler/Movement/MovementQueries.h"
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

using brawlerMovement::TargetCapsule;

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
