#pragma once
// SPDX-License-Identifier: BUSL-1.1

#include "OGBrawler/InputSequence/InputSequence.h"

namespace inputSequence
{
inline constexpr uint32_t kHadoukenActionId    = 1;
} // namespace inputSequence

// The back-shortcut's one step (motion 3). Named because the attack machine's
// held-projectile test (dAttackMachineSimulation::wantsHeldProjectile) reuses it,
// so "holding back" has one definition.
inline constexpr inputSequence::MotionStep kBackShortcutStep{ inputSequence::angle::Back, inputSequence::pi / 8.f, 8 };

inline const inputSequence::MotionCommand kHadoukenLeftHandedArc =
    // Original — S -> S+A -> A + LMB (left-handed quarter arc)
    {
        // steps: oldest to newest
        {
            { inputSequence::angle::Back,     inputSequence::pi / 8.f, 8 },
            { inputSequence::angle::DownBack, inputSequence::pi / 8.f, 8 },
            { inputSequence::angle::Down,     inputSequence::pi / 8.f, 8 },
        },
        /* requiredButtonEdge    = */ 0b01,  // bit 0 = attackLeft
        /* windowAfterFinalStep  = */ 6,
        /* actionId              = */ inputSequence::kHadoukenActionId,
    };

inline const inputSequence::MotionCommand kHadoukenRightHandedArc =
    // Mirror motion — S -> S+D -> D + LMB (right-handed quarter arc)
    {
        {
            { inputSequence::angle::Back,   inputSequence::pi / 8.f, 8 },
            { inputSequence::angle::UpBack, inputSequence::pi / 8.f, 8 },
            { inputSequence::angle::Up,     inputSequence::pi / 8.f, 8 },
        },
        /* requiredButtonEdge    = */ 0b01,  // attackLeft rising edge
        /* windowAfterFinalStep  = */ 6,
        /* actionId              = */ inputSequence::kHadoukenActionId,
    };

inline const inputSequence::MotionCommand kHadoukenBackShortcut =
    // Back-shortcut — Hold S + tap RightAttack (single-step motion)
    {
        {
            kBackShortcutStep,
        },
        /* requiredButtonEdge    = */ 0b10,  // attackRight rising edge
        /* windowAfterFinalStep  = */ 6,
        /* actionId              = */ inputSequence::kHadoukenActionId,
    };
