#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/BrawlerLocalPlayers-rationale.md

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>

#include "OGBrawler/BrawlerJoinScreen.h"
#include "OGBrawler/SessionConstants.h"
#include "OGBrawler/SimCharacterId.h"

namespace brawlerLocalPlayers
{

enum class State : std::uint8_t
{
    Absent,
    Requested,
    Live,
    Leaving,
};

enum class Op : std::uint8_t
{
    Join  = 1u,
    Leave = 2u,
};

enum class Refusal : std::uint8_t
{
    NotSupported    = 1u,
    IndexOutOfRange = 2u,
    AlreadySeated   = 3u,
    NotSeated       = 4u,
    SessionFull     = 5u,
    PrimaryStays    = 6u,
    SpawnFailed     = 8u,
};

enum class Notice : std::uint8_t
{
    None,
    LocalPlayerLimit,
    SessionFull,
};

inline constexpr std::size_t  kLocalPlayerCount = static_cast<std::size_t>(og::brawler::session::maxLocalPlayersPerClient);
inline constexpr std::uint8_t kPrimaryIndex     = 0u;

struct LocalPlayer
{
    State                  state         = State::Absent;
    SimCharacterId         simId         = SimCharacterId::None;
    bool                   wanted        = false;
    std::optional<Refusal> lastRefusal;
    std::uint32_t          refusalSerial = 0u;

    constexpr bool operator==(const LocalPlayer&) const = default;
};

struct IndexList
{
    std::array<std::uint8_t, kLocalPlayerCount> indices{};
    std::size_t                                 count = 0u;
};

constexpr std::string_view stateName(State state)
{
    switch (state)
    {
    case State::Absent:    return "Absent";
    case State::Requested: return "Requested";
    case State::Live:      return "Live";
    case State::Leaving:   return "Leaving";
    }
    return "?";
}

constexpr std::string_view opName(Op op)
{
    switch (op)
    {
    case Op::Join:  return "Join";
    case Op::Leave: return "Leave";
    }
    return "?";
}

constexpr std::string_view refusalName(Refusal reason)
{
    switch (reason)
    {
    case Refusal::NotSupported:    return "NotSupported";
    case Refusal::IndexOutOfRange: return "IndexOutOfRange";
    case Refusal::AlreadySeated:   return "AlreadySeated";
    case Refusal::NotSeated:       return "NotSeated";
    case Refusal::SessionFull:     return "SessionFull";
    case Refusal::PrimaryStays:    return "PrimaryStays";
    case Refusal::SpawnFailed:     return "SpawnFailed";
    }
    return "?";
}

class LocalPlayerSet
{
public:
    explicit constexpr LocalPlayerSet(int sessionMaxPlayers = og::brawler::session::hardPlayerCeiling)
        : m_sessionMaxPlayers(sessionMaxPlayers)
    {
        m_players[kPrimaryIndex].wanted = true;
    }

    constexpr const std::array<LocalPlayer, kLocalPlayerCount>& players() const { return m_players; }

    constexpr int sessionMaxPlayers() const { return m_sessionMaxPlayers; }

    constexpr std::optional<std::uint8_t> joinIndex(double nowSeconds)
    {
        for (std::size_t index = kPrimaryIndex + 1u; index < kLocalPlayerCount; ++index)
        {
            if (!m_players[index].wanted)
                return static_cast<std::uint8_t>(index);
        }
        record(Notice::LocalPlayerLimit, nowSeconds);
        return std::nullopt;
    }

    constexpr std::optional<std::uint8_t> leaveIndex() const
    {
        for (std::size_t index = kLocalPlayerCount - 1u; index > kPrimaryIndex; --index)
        {
            if (m_players[index].wanted)
                return static_cast<std::uint8_t>(index);
        }
        return std::nullopt;
    }

    constexpr bool requestJoin(std::uint8_t index)
    {
        if (index >= kLocalPlayerCount)
            return false;
        LocalPlayer& player = m_players[index];
        player.wanted = true;
        if (player.state != State::Absent && player.state != State::Leaving)
            return false;
        player.state = State::Requested;
        return true;
    }

    constexpr bool requestLeave(std::uint8_t index)
    {
        if (index >= kLocalPlayerCount)
            return false;
        LocalPlayer& player = m_players[index];
        player.wanted = false;
        if (player.state != State::Requested && player.state != State::Live)
            return false;
        player.state = State::Leaving;
        return true;
    }

    constexpr void onRosterLocal(std::uint8_t index, SimCharacterId simId)
    {
        if (index >= kLocalPlayerCount || simId == SimCharacterId::None)
            return;
        LocalPlayer& player = m_players[index];
        if (player.state == State::Leaving)
        {
            player.simId = simId;
            return;
        }
        if (player.state == State::Requested && player.simId == simId)
            return;
        player.state  = State::Live;
        player.simId  = simId;
        player.wanted = true;
    }

    constexpr void onRosterRemoved(SimCharacterId simId)
    {
        if (simId == SimCharacterId::None)
            return;
        for (LocalPlayer& player : m_players)
        {
            if (player.simId != simId)
                continue;
            player.simId = SimCharacterId::None;
            if (player.state != State::Requested)
                player.state = State::Absent;
        }
    }

    constexpr void onRefused(Op op, std::uint8_t index, Refusal reason, double nowSeconds)
    {
        if (index >= kLocalPlayerCount)
            return;
        LocalPlayer& player = m_players[index];
        player.lastRefusal = reason;
        ++player.refusalSerial;
        if (reason == Refusal::SessionFull)
            record(Notice::SessionFull, nowSeconds);

        if (op == Op::Join)
        {
            if (player.state != State::Requested)
                return;
            if (reason == Refusal::AlreadySeated)
            {
                if (player.simId != SimCharacterId::None)
                    player.state = State::Live;
                return;
            }
            player.wanted = false;
            player.state  = player.simId != SimCharacterId::None ? State::Leaving : State::Absent;
            return;
        }

        switch (reason)
        {
        case Refusal::NotSeated:
        case Refusal::IndexOutOfRange:
            if (player.state == State::Leaving && player.simId == SimCharacterId::None)
                player.state = State::Absent;
            return;
        case Refusal::PrimaryStays:
        case Refusal::NotSupported:
            if (player.state == State::Requested && player.simId != SimCharacterId::None)
            {
                player.state = State::Live;
                return;
            }
            if (player.state != State::Leaving)
                return;
            player.wanted = player.simId != SimCharacterId::None;
            player.state  = player.wanted ? State::Live : State::Absent;
            return;
        case Refusal::AlreadySeated:
        case Refusal::SessionFull:
        case Refusal::SpawnFailed:
            return;
        }
    }

    constexpr IndexList onConnected()
    {
        IndexList again;
        for (std::size_t index = kPrimaryIndex + 1u; index < kLocalPlayerCount; ++index)
        {
            LocalPlayer& player = m_players[index];
            if (!player.wanted || player.state != State::Absent)
                continue;
            player.state = State::Requested;
            again.indices[again.count] = static_cast<std::uint8_t>(index);
            ++again.count;
        }
        return again;
    }

    constexpr void onDisconnected()
    {
        for (LocalPlayer& player : m_players)
        {
            player.state = State::Absent;
            player.simId = SimCharacterId::None;
        }
    }

    constexpr Notice noticeKind(double nowSeconds) const
    {
        if (m_notice == Notice::None
            || !brawlerJoinScreen::localPlayerLimitNoticeVisible(static_cast<float>(nowSeconds - m_noticeAtSeconds)))
            return Notice::None;
        return m_notice;
    }

    std::optional<std::string> notice(double nowSeconds) const
    {
        switch (noticeKind(nowSeconds))
        {
        case Notice::None:
            return std::nullopt;
        case Notice::LocalPlayerLimit:
            return brawlerJoinScreen::localPlayerLimitNoticeText(og::brawler::session::maxLocalPlayersPerClient);
        case Notice::SessionFull:
            return brawlerJoinScreen::localPlayerSessionFullNoticeText(m_sessionMaxPlayers);
        }
        return std::nullopt;
    }

private:
    constexpr void record(Notice notice, double nowSeconds)
    {
        m_notice          = notice;
        m_noticeAtSeconds = nowSeconds;
    }

    std::array<LocalPlayer, kLocalPlayerCount> m_players{};
    int                                        m_sessionMaxPlayers = og::brawler::session::hardPlayerCeiling;
    Notice                                     m_notice            = Notice::None;
    double                                     m_noticeAtSeconds   = 0.0;
};

static_assert(std::tuple_size_v<std::remove_cvref_t<decltype(LocalPlayerSet{}.players())>>
                  == static_cast<std::size_t>(og::brawler::session::maxLocalPlayersPerClient),
              "BrawlerLocalPlayers: the set holds one entry per local index 0..maxLocalPlayersPerClient-1");
static_assert(og::brawler::session::maxLocalPlayersPerClient >= 1
                  && og::brawler::session::maxLocalPlayersPerClient <= og::brawler::session::hardPlayerCeiling,
              "BrawlerLocalPlayers: maxLocalPlayersPerClient counts the primary player and never exceeds hardPlayerCeiling, "
              "so one client can never ask for more players than a session admits");
static_assert(static_cast<int>(Op::Join) == 1 && static_cast<int>(Op::Leave) == 2,
              "BrawlerLocalPlayers: Op's values are the wire's LocalPlayerOp values (design 6.1); the C ABI passes them as bytes");
static_assert(static_cast<int>(Refusal::NotSupported) == 1 && static_cast<int>(Refusal::IndexOutOfRange) == 2
                  && static_cast<int>(Refusal::AlreadySeated) == 3 && static_cast<int>(Refusal::NotSeated) == 4
                  && static_cast<int>(Refusal::SessionFull) == 5 && static_cast<int>(Refusal::PrimaryStays) == 6
                  && static_cast<int>(Refusal::SpawnFailed) == 8,
              "BrawlerLocalPlayers: Refusal's values are the wire's LocalPlayerRefusal values (design 6.1, 7 = Busy retired); "
              "the C ABI reports them as bytes and maps og-sim-net's enum onto this one row by row");

namespace detail
{

constexpr LocalPlayerSet wantedSet(unsigned int wantedMask)
{
    LocalPlayerSet set;
    for (std::uint8_t index = kPrimaryIndex + 1u; index < kLocalPlayerCount; ++index)
    {
        if ((wantedMask >> index) & 1u)
            set.requestJoin(index);
    }
    return set;
}

constexpr bool leaveIndexNeverNamesThePrimary()
{
    for (unsigned int mask = 0u; mask < (1u << kLocalPlayerCount); mask += 2u)
    {
        const std::optional<std::uint8_t> leaving = wantedSet(mask).leaveIndex();
        if (leaving.has_value() && *leaving == kPrimaryIndex)
            return false;
        if (mask == 0u && leaving.has_value())
            return false;
    }
    return true;
}

constexpr bool aListedLeavingPlayerStaysLeaving()
{
    LocalPlayerSet set;
    set.requestJoin(1u);
    set.onRosterLocal(1u, static_cast<SimCharacterId>(7u));
    set.requestLeave(1u);
    set.onRosterLocal(1u, static_cast<SimCharacterId>(7u));
    return set.players()[1].state == State::Leaving && !set.players()[1].wanted;
}

} // namespace detail

static_assert(detail::leaveIndexNeverNamesThePrimary(),
              "BrawlerLocalPlayers: leaveIndex never returns the primary index 0, for every wanted-set (Unreal never removes local "
              "player 0, user ruling 2026-09-29)");
static_assert(detail::aListedLeavingPlayerStaysLeaving(),
              "BrawlerLocalPlayers: onRosterLocal keeps a Leaving player Leaving; the host calls it every frame from the roster listing, "
              "so a leave in flight would otherwise be undone until its Remove arrives");

} // namespace brawlerLocalPlayers
