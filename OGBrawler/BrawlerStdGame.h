#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/BrawlerStdGame-rationale.md

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <utility>
#include <vector>

#include "glm/vec3.hpp"
#include "OGSimulation/CompilerControl.h"
#include "OGSimulation/OGAssert.h"
#include "OGSimulation/SimulationFrame.h"
#include "OGBrawler/Movement/BrawlerMovementSimulation.h"
#include "OGBrawler/BrawlerRingoutSimulation.h"
#include "OGBrawler/BrawlerRoster.h"
#include "OGBrawler/BrawlerStdTraits.h"
#include "OGBrawler/OGBrawlerLog.h"
#include "OGBrawler/SessionConstants.h"
#include "OGBrawler/SimCharacterId.h"
#include "OGBrawler/LocalPlayers/BrawlerSeatPolicy.h"

struct BrawlerStdGameConfig
{
	std::vector<brawlerRingout::LevelSpawnPoint> spawnPlacements;
	std::optional<float>                         killPlaneHeight;
	int                                          maxPlayers            = og::brawler::session::hardPlayerCeiling;
	int                                          maxLocalPerConnection = og::brawler::session::maxLocalPlayersPerClient;
};

template <typename EngineTraitsT>
class BrawlerStdGame : public BrawlerStdTraits<EngineTraitsT>
{
public:
	using Base                       = BrawlerStdTraits<EngineTraitsT>;
	using Config                     = BrawlerStdGameConfig;
	using StaticData                 = typename Base::StaticData;
	using Simulatable                = typename Base::Simulatable;
	using StateType                  = typename Simulatable::StateType;
	using AuthorityPresentationSlice = typename Base::AuthorityPresentationSlice;

	using PoseLookup = std::function<std::optional<glm::vec3>(uint32_t simId)>;

	BrawlerStdGame();
	explicit BrawlerStdGame(Config config);

	void beforeWorldBuild(bool isAuthority, bool compositionExists, StaticData& staticData);
	void afterSessionConfigured(bool isAuthority);
	void afterBodiesCreated(Simulatable& simulatable, uint32_t simId, bool isAuthority);
	void afterRegistered(uint32_t simId, bool isAuthority);
	void onUnregistered(uint32_t simId);
	void presentAuthoritySlice(uint32_t simId, const AuthorityPresentationSlice& slice);
	void startFromAuthority(Simulatable& simulatable, uint32_t simId, const StateType& state, uint32_t authorityTick);

	static glm::vec3 authorityStartOf(const StateType& authority);

	std::optional<std::pair<uint32_t, Simulatable>> seatEntity(uint32_t connection, uint8_t localIndex, const PoseLookup& poseOf);

	void placeAt(uint32_t simId, const glm::vec3& position);
	std::optional<glm::vec3> spawnPositionOf(uint32_t simId) const;

	const BrawlerRoster& roster() const;
	const brawlerSeatPolicy::BrawlerSeatPolicy& seatPolicy() const;

private:
	Config                                                 m_config;
	BrawlerRoster                                          m_roster;
	brawlerSeatPolicy::BrawlerSeatPolicy                   m_seatPolicy;
	const StaticData*                                      m_staticData = nullptr;
	std::array<glm::vec3, brawlerRingout::kMaxSpawnPoints> m_spawnPoints{};
	brawlerRingout::LevelSpawnSeed                         m_seed;
	float                                                  m_killPlaneHeight = 0.f;
	bool                                                   m_isAuthority = false;
	std::map<uint32_t, glm::vec3>                          m_placements;
	std::map<uint32_t, glm::vec3>                          m_spawnPositions;
	std::map<uint32_t, std::pair<uint32_t, uint8_t>>       m_seatOfSimId;
};

OGSIM_OPTIMIZE_OFF

template <typename EngineTraitsT>
inline BrawlerStdGame<EngineTraitsT>::BrawlerStdGame()
	: BrawlerStdGame(Config{})
{
}

template <typename EngineTraitsT>
inline BrawlerStdGame<EngineTraitsT>::BrawlerStdGame(Config config)
	: m_config(std::move(config))
	, m_seatPolicy(m_config.maxPlayers, m_config.maxLocalPerConnection)
{
}

template <typename EngineTraitsT>
inline void BrawlerStdGame<EngineTraitsT>::beforeWorldBuild(bool isAuthority, bool compositionExists, StaticData& staticData)
{
	m_seed = m_roster.seedSpawnPoints(m_config.spawnPlacements, m_config.killPlaneHeight, staticData, compositionExists);
	m_spawnPoints     = m_seed.spawnPoints;
	m_killPlaneHeight = staticData.m_ringoutStaticData.killPlaneHeight;
	m_isAuthority     = isAuthority;
	m_staticData      = &staticData;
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

	if (isAuthority)
		OGBLOG_G("%s", m_seatPolicy.admissionLine().c_str());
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
	if (const auto seat = m_seatOfSimId.find(simId); seat != m_seatOfSimId.end())
	{
		m_seatPolicy.vacate(seat->second.first, seat->second.second);
		m_seatOfSimId.erase(seat);
	}
}

template <typename EngineTraitsT>
inline void BrawlerStdGame<EngineTraitsT>::presentAuthoritySlice(uint32_t, const AuthorityPresentationSlice&)
{
}

template <typename EngineTraitsT>
inline void BrawlerStdGame<EngineTraitsT>::startFromAuthority(Simulatable& simulatable, uint32_t simId, const StateType& state,
	uint32_t authorityTick)
{
	OG_CHECK(!m_isAuthority,
		"BrawlerStdGame::startFromAuthority: a client's start, called by og-sim-host's Std port at a client's bodies-created with "
		"the authority state its host approved. The authority's first position is its own teleport target (afterBodiesCreated)");
	const glm::vec3 target = authorityStartOf(state);
	BrawlerRoster::writeSpawnTeleport(simulatable, target);
	m_spawnPositions[simId] = target;
	OGBLOG_G("[Brawler.ClientStart] id=%u authorityTick=%u to=(%.4f, %.4f, %.4f)", simId, authorityTick, target.x, target.y,
		target.z);
}

template <typename EngineTraitsT>
inline glm::vec3 BrawlerStdGame<EngineTraitsT>::authorityStartOf(const StateType& authority)
{
	const brawlerMovementSimulation::InitialConditions& ic = authority.template get<brawlerMovementSimulation::InitialConditions>();
	if (ic.teleportPending != 0u)
		return ic.teleportPos;
	return authority.template get<brawlerMovementSimulation::State>().bodyState.position;
}

template <typename EngineTraitsT>
inline std::optional<std::pair<uint32_t, typename BrawlerStdGame<EngineTraitsT>::Simulatable>> BrawlerStdGame<EngineTraitsT>::seatEntity(
	uint32_t connection, uint8_t localIndex, const PoseLookup& poseOf)
{
	OG_CHECK(m_roster.seeded() && m_isAuthority && m_staticData != nullptr,
		"BrawlerStdGame::seatEntity: a seat is the authority's, granted by the seat desk after beforeWorldBuild; a client's "
		"characters come from the roster with the authority's ids");
	if (static_cast<int>(localIndex) >= m_seatPolicy.maxLocalPerConnection())
	{
		OGBLOG_G("[Error][Admission] conn=%u index=%u is not below maxLocalPerConnection=%d: the seat desk's config and the "
				 "game's disagree; no character",
			connection, static_cast<unsigned>(localIndex), m_seatPolicy.maxLocalPerConnection());
		return std::nullopt;
	}
	const std::optional<SimCharacterId> allocated = m_seatPolicy.allocateSimId();
	if (!allocated.has_value())
		return std::nullopt;
	const uint32_t simId = static_cast<uint32_t>(*allocated);
	m_seatPolicy.recordSeat(connection, localIndex, *allocated);
	m_seatOfSimId[simId] = std::make_pair(connection, localIndex);
	if (localIndex > 0u)
	{
		std::optional<glm::vec3> primaryPose;
		if (const std::optional<SimCharacterId> primary = m_seatPolicy.simIdOf(connection, 0u); primary.has_value() && poseOf)
			primaryPose = poseOf(static_cast<uint32_t>(*primary));
		if (const std::optional<glm::vec3> position = m_seatPolicy.joinerPosition(localIndex, primaryPose, {}))
			placeAt(simId, *position);
	}
	return std::make_pair(simId, Base::makeSimulatable(*m_staticData));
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

template <typename EngineTraitsT>
inline const brawlerSeatPolicy::BrawlerSeatPolicy& BrawlerStdGame<EngineTraitsT>::seatPolicy() const
{
	return m_seatPolicy;
}

OGSIM_OPTIMIZE_ON
