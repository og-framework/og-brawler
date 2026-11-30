<!-- SPDX-License-Identifier: BUSL-1.1 -->
# LocalPlayerScript — rationale

Source: `OGBrawler/LocalPlayers/LocalPlayerScript.h`. This file has no guards document: nothing in the
header carries a `⛔` tag. The rules a wrong edit could break are `static_assert`s at the end of the header,
and the parser test (og-brawler-tests `LocalPlayerScriptTest.cpp`) pins the rest.

## 1. What it is for

An engine-free parser for a local co-op test script: a list of steps that add or remove a local player at
given times, for example `join@10;join@15;leave@30`. Unreal's player controller reads the script from a
console variable in dev builds and runs each step through its existing local-player join and leave paths
(og-brawler-bevy task 59, 2026-11-30). The parser lives here, not in the Unreal module, so that its grammar
is tested without Unreal and another engine's host can reuse it. It knows nothing about players, sessions or
clocks: it turns text into steps, and says which step falls due at a given elapsed time.

## 2. The grammar

* A script is tokens separated by `;` (`kStepSeparator`). Blanks (space, tab, CR, LF) around the whole
  script and around each token are ignored.
* An empty or all-blank script is **off** (`Script::off`): no step, no refusal.
* A token is `join@<time>` or `leave@<time>` (`kTimeSeparator` is `@`). The words are lowercase and exact.
* A time is seconds: digits, optionally a `.` and one to three more digits (`kMaxFractionDigits`), so the
  resolution is one millisecond. It is stored as whole milliseconds (`Step::atMilliseconds`). No sign, no
  exponent, no leading `.`.
* Times are non-decreasing. Equal times are allowed; they run on consecutive ticks of the caller.
* At most `kMaxSteps` (16) steps, and no time beyond `kMaxMilliseconds` (one hour).

The time is relative: the Unreal caller counts it from the moment the primary player's brawler registers
in the session.

## 3. Refusals

A malformed script is refused whole: `Script::accepted` is false, no step is kept (`count` is 0), and
`dueStep` returns null for it. The script records the first bad token: its 0-based index in the token list
and its offset and length in the original text, so a caller can print the token exactly as written. The
reasons (`Refusal`, printed by `refusalName`):

| reason | the token |
|---|---|
| `EmptyToken` | is empty after trimming (`;;`, or a trailing `;`) |
| `UnknownOp` | does not start with `join` or `leave` before its `@` (or has no `@` and is not one of them) |
| `NoTime` | is `join` or `leave` with no `@`, or with nothing after it |
| `BadTime` | has a time that is not digits with at most three fraction digits |
| `TimeTooLarge` | has a time beyond one hour |
| `OutOfOrder` | has a time earlier than the step before it |
| `TooManySteps` | is the 17th step |

Refusing the whole script, not skipping the bad step, is deliberate: a test that silently ran a shorter
script would measure the wrong session.

## 4. Why constexpr and a fixed array

The parser is `constexpr` over a fixed `std::array` of steps, so it allocates nothing and can be checked at
compile time. The `static_assert`s at the end of the header hold the off rule, the backlog's example
script, the millisecond conversion, and a refusal's index, offset and length. The parse is a template over
the character type: Unreal passes its `TCHAR` text without a conversion, and the narrow `std::string_view`
overload serves tests and tools. Characters are compared by code point; a non-ASCII character can only
appear in a refused token.

## 5. `dueStep`

`dueStep(script, nextStep, elapsedMilliseconds)` returns the step at `nextStep` when its time has come, and
null otherwise (also past the end, and for a refused script). The caller owns the index and the clock, and
advances the index when it runs a step; one call yields at most one step.
