#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/BrawlerStdTraits-rationale.md

#include <array>
#include <bit>
#include <cinttypes>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

#include "OGSimulation/BodyId.h"
#include "OGSimulation/CompilerControl.h"
#include "OGSimulation/SimulationFrame.h"
#include "OGBrawler/BrawlerComposition.h"
#include "OGBrawler/BrawlerProjectileSimulation.h"
#include "OGBrawler/BrawlerRingoutScoreSystem.h"
#include "OGBrawler/BrawlerSessionGame.h"
#include "OGBrawler/CollisionCategoryConstants.h"
#include "OGBrawler/OGBrawlerLog.h"
#include "OGBrawler/SimulatableBrawler.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"

namespace brawlerStdTraits
{
inline constexpr std::array<uint32_t, 6> kCategoryTable{
	collisionCategory::body,
	collisionCategory::guard,
	collisionCategory::queryRouting,
	collisionCategory::projectile,
	collisionCategory::world,
	collisionCategory::character };

constexpr uint32_t mappedCategoriesOf(const std::array<uint32_t, 6>& table)
{
	uint32_t mapped = 0u;
	for (const uint32_t category : table)
		mapped |= 1u << category;
	return mapped;
}

inline constexpr uint32_t kMappedCategories = mappedCategoriesOf(kCategoryTable);

static_assert(kMappedCategories == 0x3Fu,
	"brawlerStdTraits::kMappedCategories must be the six categories of Unreal's Jolt binding table "
	"(BrawlerJoltBindingUImpl::categoryChannels: body, guard, queryRouting, projectile, world, character), bits 0-5. A "
	"category left out is dropped from every Jolt query that names it. Mirrored from that table by og-brawler-bevy task 4a");

inline constexpr float kParkSnap = -0.5f * brawlerProjectileSimulation::kParkHeight;

constexpr glm::vec3 worldGravity(float gravity)
{
	return simFrame::withHeight(glm::vec3(0.f), gravity);
}

static_assert(std::bit_cast<uint32_t>(worldGravity(-9.8f).x) == 0u && std::bit_cast<uint32_t>(worldGravity(-9.8f).z) == 0u
		&& worldGravity(-9.8f).y == -9.8f,
	"brawlerStdTraits::worldGravity must write the scalar into the up component of a +0 vector and leave the other two +0 "
	"(simFrame::withHeight), never an axis times the scalar: kUp * -9.8f makes them -0, and the step and shadow worlds would "
	"integrate with -0 where Unreal's has +0. Was og-simulation-ue's TickDriverBackendUImpl G-06, mirrored by og-brawler-bevy "
	"task 4a");
} // namespace brawlerStdTraits

template <typename EngineTraitsT>
struct BrawlerStdTraits
{
	using EngineTraits = EngineTraitsT;
	using Simulatable  = SimulatableBrawler;
	using PlayerInput  = simulatableBrawler::PlayerInput;
	using State        = simulatableBrawler::State;
	using StaticData   = simulatableBrawler::StaticData;
	using Composition  = BrawlerComposition<EngineTraitsT>;
	using SystemsExec  = typename Composition::SystemsExec;
	using WorldConfig  = typename EngineTraitsT::template WorldHost<SimulatableBrawler>::Config;

	using AuthorityPresentationSlice = BrawlerSessionGame::AuthorityPresentationSlice;

	static constexpr float    kParkSnap         = brawlerStdTraits::kParkSnap;
	static constexpr uint32_t kMappedCategories = brawlerStdTraits::kMappedCategories;

	static StaticData makeStaticData();

	static Simulatable makeSimulatable(const StaticData& staticData);

	static void emplaceSystems(std::optional<SystemsExec>& systemsExec, typename EngineTraitsT::BodyAdapter& bodyAdapter,
		typename EngineTraitsT::QueryAdapter& queryAdapter);

	static PlayerInput neutralInput();

	static void installGameLoggers(bool isAuthority);

	static std::string_view backendFingerprint();

	static std::string_view backendToken();

	static BodyId rootBodyId(const Simulatable& simulatable);

	static AuthorityPresentationSlice authorityPresentationSlice_Step(const SystemsExec& systems, unsigned int id);

	static WorldConfig worldConfig(bool isAuthority, const StaticData& staticData);

private:
	struct BackendIdentity
	{
		std::string fingerprint;
		std::string token;
	};

	static const BackendIdentity& backendIdentity();
};

OGSIM_OPTIMIZE_OFF

template <typename EngineTraitsT>
inline typename BrawlerStdTraits<EngineTraitsT>::StaticData BrawlerStdTraits<EngineTraitsT>::makeStaticData()
{
	return StaticData{};
}

template <typename EngineTraitsT>
inline typename BrawlerStdTraits<EngineTraitsT>::Simulatable BrawlerStdTraits<EngineTraitsT>::makeSimulatable(
	const StaticData& staticData)
{
	return Simulatable(staticData);
}

template <typename EngineTraitsT>
inline void BrawlerStdTraits<EngineTraitsT>::emplaceSystems(std::optional<SystemsExec>& systemsExec,
	typename EngineTraitsT::BodyAdapter& bodyAdapter, typename EngineTraitsT::QueryAdapter& queryAdapter)
{
	BrawlerSessionGame::emplaceSystems<Composition>(systemsExec, bodyAdapter, queryAdapter);
}

template <typename EngineTraitsT>
inline typename BrawlerStdTraits<EngineTraitsT>::PlayerInput BrawlerStdTraits<EngineTraitsT>::neutralInput()
{
	return BrawlerSessionGame::neutralInput();
}

template <typename EngineTraitsT>
inline void BrawlerStdTraits<EngineTraitsT>::installGameLoggers(bool)
{
	ogblog::setGlobal(std::function<void(const char*)>(&EngineTraitsT::logEngineMessage));
}

template <typename EngineTraitsT>
inline const typename BrawlerStdTraits<EngineTraitsT>::BackendIdentity& BrawlerStdTraits<EngineTraitsT>::backendIdentity()
{
	static const BackendIdentity identity = []
	{
		BackendIdentity resolved{ "none", std::string(EngineTraitsT::kName) };
		if (const std::optional<uint64_t> value = EngineTraitsT::computeDeterminismFingerprint(&EngineTraitsT::logEngineMessage))
		{
			char hex[17];
			std::snprintf(hex, sizeof(hex), "%016" PRIx64, *value);
			resolved.fingerprint = hex;
			resolved.token += ':';
			resolved.token += hex;
		}
		return resolved;
	}();
	return identity;
}

template <typename EngineTraitsT>
inline std::string_view BrawlerStdTraits<EngineTraitsT>::backendFingerprint()
{
	return backendIdentity().fingerprint;
}

template <typename EngineTraitsT>
inline std::string_view BrawlerStdTraits<EngineTraitsT>::backendToken()
{
	return backendIdentity().token;
}

template <typename EngineTraitsT>
inline BodyId BrawlerStdTraits<EngineTraitsT>::rootBodyId(const Simulatable& simulatable)
{
	return BrawlerSessionGame::rootBodyId(simulatable);
}

template <typename EngineTraitsT>
inline typename BrawlerStdTraits<EngineTraitsT>::AuthorityPresentationSlice
BrawlerStdTraits<EngineTraitsT>::authorityPresentationSlice_Step(const SystemsExec& systems, unsigned int id)
{
	const brawlerRingout::ScoreSystem& scoreSystem = systems.template get<brawlerRingout::ScoreSystem>();
	return AuthorityPresentationSlice{ scoreSystem.scoreOf(id), scoreSystem.hasScoreEntry(id) };
}

template <typename EngineTraitsT>
inline typename BrawlerStdTraits<EngineTraitsT>::WorldConfig BrawlerStdTraits<EngineTraitsT>::worldConfig(bool isAuthority,
	const StaticData& staticData)
{
	WorldConfig config;
	config.isAuthority      = isAuthority;
	config.runInline        = false;
	config.gravity          = brawlerStdTraits::worldGravity(staticData.m_movementStaticData.gravity);
	config.mappedCategories = kMappedCategories;
	config.log              = &EngineTraitsT::logEngineMessage;
	return config;
}

OGSIM_OPTIMIZE_ON
