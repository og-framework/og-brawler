#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/BrawlerStdGame-rationale.md

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <utility>
#include <vector>

#include "glm/vec3.hpp"
#include "OGSimulation/CompilerControl.h"
#include "OGSimulation/OGAssert.h"
#include "OGSimulation/SimulationFrame.h"
#include "OGBrawler/BrawlerRingoutSimulation.h"
#include "OGBrawler/BrawlerRoster.h"
#include "OGBrawler/BrawlerStdTraits.h"
#include "OGBrawler/OGBrawlerLog.h"

struct BrawlerStdGameConfig
{
	std::vector<brawlerRingout::LevelSpawnPoint> spawnPlacements;
	std::optional<float>                         killPlaneHeight;
};

template <typename EngineTraitsT>
class BrawlerStdGame : public BrawlerStdTraits<EngineTraitsT>
{
public:
	using Base                       = BrawlerStdTraits<EngineTraitsT>;
	using Config                     = BrawlerStdGameConfig;
	using StaticData                 = typename Base::StaticData;
	using Simulatable                = typename Base::Simulatable;
	using AuthorityPresentationSlice = typename Base::AuthorityPresentationSlice;

	BrawlerStdGame() = default;
	explicit BrawlerStdGame(Config config);

	void beforeWorldBuild(bool isAuthority, bool compositionExists, StaticData& staticData);
	void afterSessionConfigured(bool isAuthority);
	void afterBodiesCreated(Simulatable& simulatable, uint32_t simId, bool isAuthority);
	void afterRegistered(uint32_t simId, bool isAuthority);
	void onUnregistered(uint32_t simId);
	void presentAuthoritySlice(uint32_t simId, const AuthorityPresentationSlice& slice);

	void placeAt(uint32_t simId, const glm::vec3& position);
	std::optional<glm::vec3> spawnPositionOf(uint32_t simId) const;

	const BrawlerRoster& roster() const;

private:
	Config                                                 m_config;
	BrawlerRoster                                          m_roster;
	std::array<glm::vec3, brawlerRingout::kMaxSpawnPoints> m_spawnPoints{};
	brawlerRingout::LevelSpawnSeed                         m_seed;
	float                                                  m_killPlaneHeight = 0.f;
	bool                                                   m_isAuthority = false;
	std::map<uint32_t, glm::vec3>                          m_placements;
	std::map<uint32_t, glm::vec3>                          m_spawnPositions;
};

OGSIM_OPTIMIZE_OFF

template <typename EngineTraitsT>
inline BrawlerStdGame<EngineTraitsT>::BrawlerStdGame(Config config)
	: m_config(std::move(config))
{
}

template <typename EngineTraitsT>
inline void BrawlerStdGame<EngineTraitsT>::beforeWorldBuild(bool isAuthority, bool compositionExists, StaticData& staticData)
{
	m_seed = m_roster.seedSpawnPoints(m_config.spawnPlacements, m_config.killPlaneHeight, staticData, compositionExists);
	m_spawnPoints     = m_seed.spawnPoints;
	m_killPlaneHeight = staticData.m_ringoutStaticData.killPlaneHeight;
	m_isAuthority     = isAuthority;
}

template <typename EngineTraitsT>
inline void BrawlerStdGame<EngineTraitsT>::afterSessionConfigured(bool isAuthority)
{
	OG_CHECK(m_roster.seeded(),
		"BrawlerStdGame::afterSessionConfigured: the ring-out spawn table was not seeded on this peer. Every peer reads "
		"StaticData::spawnPoints - a client predicts its own respawn - so beforeWorldBuild must run on every role, before "
		"the session starts. Mirrored from BrawlerRosterUImpl::checkSeeded by og-brawler-bevy task 4b");

	for (const brawlerRingout::LevelSpawnPoint& rejected : m_seed.rejected)
	{
		OGBLOG_G("[Warning][Ringout.spawnPoints] REJECTED %s at (%.4f, %.4f, %.4f), height %.4f m: at or below the kill "
				 "plane (%.4f m) plus the %.2f m margin, so it is no ring-out spawn slot and no spawn start. Move it above "
				 "%.4f m in the editor.",
			rejected.name.c_str(), rejected.position.x, rejected.position.y, rejected.position.z,
			simFrame::height(rejected.position), m_killPlaneHeight, brawlerRingout::kSpawnPointKillPlaneMargin,
			m_killPlaneHeight + brawlerRingout::kSpawnPointKillPlaneMargin);
	}

	const int32_t levelSlotCount = static_cast<int32_t>(m_seed.levelSlotCount);
	OGBLOG_G("[Warning][Ringout.spawnPoints] seeded from the host: %d placement(s) given, %d rejected, %d slot(s) filled, "
			 "%d left authored (isAuthority=%d)",
		static_cast<int32_t>(m_config.spawnPlacements.size()), static_cast<int32_t>(m_seed.rejected.size()), levelSlotCount,
		static_cast<int32_t>(brawlerRingout::kMaxSpawnPoints) - levelSlotCount, isAuthority ? 1 : 0);

	for (uint32_t slot = 0u; slot < brawlerRingout::kMaxSpawnPoints; ++slot)
	{
		const glm::vec3& point = m_spawnPoints[slot];
		OGBLOG_G("[Warning][Ringout.spawnPoints]   slot %u -> (%.4f, %.4f, %.4f) [%s]",
			slot, point.x, point.y, point.z, slot < m_seed.levelSlotCount ? "level" : "authored");
	}
}

template <typename EngineTraitsT>
inline void BrawlerStdGame<EngineTraitsT>::afterBodiesCreated(Simulatable& simulatable, uint32_t simId, bool isAuthority)
{
	BrawlerRoster::stampCharacterBindings(simulatable);
	if (!isAuthority)
		return;

	const uint32_t slot = m_roster.acquireSpawnSlot(simulatable, simId);
	OGBLOG_G("tryRegister: ring-out spawnSlot=%u assigned to id=%u", slot, simId);
	if (slot >= brawlerRingout::kMaxSpawnPoints)
		OGBLOG_G("[Warning][Ringout.spawnSlot] id=%u holds no spawn slot (%u)", simId, slot);

	std::optional<glm::vec3> target;
	if (const auto placement = m_placements.find(simId); placement != m_placements.end())
		target = placement->second;
	else if (slot < brawlerRingout::kMaxSpawnPoints)
		target = m_spawnPoints[slot];

	if (target.has_value())
	{
		BrawlerRoster::writeSpawnTeleport(simulatable, *target);
		m_spawnPositions[simId] = *target;
	}
}

template <typename EngineTraitsT>
inline void BrawlerStdGame<EngineTraitsT>::afterRegistered(uint32_t simId, bool isAuthority)
{
	const int32_t registered = m_roster.onRegistered(simId, isAuthority);
	if (registered > BrawlerRoster::kPreDietCharacterCap)
	{
		OGBLOG_G("[Warning][PreDietCap] character %d exceeds pre-diet cap %d - input-loss margins unsafe (T44/T38 sec. 16); "
				 "land item 40",
			registered, BrawlerRoster::kPreDietCharacterCap);
	}
}

template <typename EngineTraitsT>
inline void BrawlerStdGame<EngineTraitsT>::onUnregistered(uint32_t simId)
{
	m_roster.forgetCharacter(simId);
	m_placements.erase(simId);
	m_spawnPositions.erase(simId);
}

template <typename EngineTraitsT>
inline void BrawlerStdGame<EngineTraitsT>::presentAuthoritySlice(uint32_t, const AuthorityPresentationSlice&)
{
}

template <typename EngineTraitsT>
inline void BrawlerStdGame<EngineTraitsT>::placeAt(uint32_t simId, const glm::vec3& position)
{
	OG_CHECK(m_roster.seeded() && m_isAuthority,
		"BrawlerStdGame::placeAt: a placement is the authority's, made after beforeWorldBuild and before the id's bodies "
		"are created. A client's teleport target is the authority's correction, never a placement of its own");
	m_placements[simId] = position;
}

template <typename EngineTraitsT>
inline std::optional<glm::vec3> BrawlerStdGame<EngineTraitsT>::spawnPositionOf(uint32_t simId) const
{
	const auto found = m_spawnPositions.find(simId);
	if (found == m_spawnPositions.end())
		return std::nullopt;
	return found->second;
}

template <typename EngineTraitsT>
inline const BrawlerRoster& BrawlerStdGame<EngineTraitsT>::roster() const
{
	return m_roster;
}

OGSIM_OPTIMIZE_ON
