<!-- SPDX-License-Identifier: BUSL-1.1 -->
# `MoveMagnitude.h` — rationale

Source: `Attack/MoveMagnitude.h`, in the old convention: its one comment line stays in the header, verbatim, and it has
no docs pointer. This file has no guards document; the header states no prohibition.

**Provenance.** og-brawler-feature-separation task A14 (2026-12-08) moved `dAttackDirection::kMoveMagnitudeEpsilon` verbatim,
with its comment line, out of `Attacks/Radial/DAttackDirectionClassifier.h` into this core header. The name, the namespace
and the value (`0.00001f`) are unchanged.

## 1. What it is

The length of a move stick below which there is no direction. Two readers: the radial's classifier
(`dAttackDirection::classify`, which calls a shorter stick the forward swing) and the projectile's held trigger
(`dAttackMachineSimulation::wantsHeldProjectile`, through `inputSequence::stickMatchesStep`, `ProjectileMachine-guards.md`
G-01). The client zeroes the stick under its deadzone before it reaches either, so the epsilon only has to reject that
zero.

## 2. Why a core header

Until A14 the projectile's machine header included the radial's classifier for this one constant: a cross-feature
include, marked temporary by A13. Both features read it, so it belongs to neither. Moving it here keeps one definition
(the held trigger and the classifier still agree on "no direction") and lets the projectile include nothing from
`Attacks/Radial/`.

## 3. Why the name keeps the `dAttackDirection` namespace

The tests and the docs that name `dAttackDirection::kMoveMagnitudeEpsilon` compile and read unchanged. Renaming it is a
separate change.
