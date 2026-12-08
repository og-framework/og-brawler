#pragma once
// SPDX-License-Identifier: BUSL-1.1

#include "OGBrawler/Attack/AttackId.h"

namespace brawlerRadial
{

inline constexpr brawlerAttack::AttackIdRange kAttackIds{ 0u, 5u };

inline constexpr unsigned int kOtherAttackStarted = kHadoukenSequenceSentinel;

static_assert(!kAttackIds.contains(kOtherAttackStarted) && kOtherAttackStarted != InvalidAttackSequenceId,
	"brawlerRadial::kOtherAttackStarted is a sentinel, outside the radial's own ids and not 'no attack': the radial "
	"simulation early-returns on it and every sequence-table lookup is gated off it");

} // namespace brawlerRadial
