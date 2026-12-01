<!-- SPDX-License-Identifier: BUSL-1.1 -->
# `BrawlerLocalPlayers.h` — rationale

Source: `OGBrawler/LocalPlayers/BrawlerLocalPlayers.h`. This file has no guards document: nothing in the header
carries a `⛔` tag. The rules a wrong edit could break are `static_assert`s at the end of the header (§9), and the
Catch2 file `BrawlerLocalPlayersTest.cpp` in og-brawler-tests pins the rest (§10).

## §1 What it is for

A client's local players: which local index joins and which leaves, what the client shows when it cannot add
one, what a refusal from the server does, and what a reconnect asks for again. It closes gap G6 of the local
co-op design once, for every host that is not Unreal (og-brawler-bevy task 53, 2026-11-30). The C ABI wraps it
(task 54): its local-player join, leave, players and notice functions are this set's `joinIndex`, `leaveIndex`,
`players` and `notice`.

The header is engine-free and pure: no clock, no I/O, no log line, no network. The host feeds it what happened
(a request the player made, the roster's view, a refusal, the connection going up or down, the time) and sends
the requests it says to send. It includes three og-brawler headers and the standard library only; the tier rule
forbids og-sim-net, so the refusal reasons arrive as og-brawler's own enum (§6).

**Unreal calls none of it.** Its local players live in the engine's own list (`UGameInstance` local players,
`AOGBrawlerPlayerController::JoinLocalPlayer` and `AOGBrawlerPlayerController::LeaveLocalPlayer` in
`OGBrawlerPlayerController.cpp`). Moving Unreal onto this set buys nothing until an Unreal client talks to an
engine-less server (design question Q8). The rules below copy Unreal's behaviour where one exists, and say so.

## §2 The set

`LocalPlayerSet` holds one `LocalPlayer` per local index, `0` to `kLocalPlayerCount - 1`, where
`kLocalPlayerCount` is `og::brawler::session::maxLocalPlayersPerClient` (4). Each entry has:

| field | meaning |
|---|---|
| `state` | where the seat is: `Absent`, `Requested`, `Live` or `Leaving` (§3) |
| `simId` | the character's sim id while the roster lists it; `SimCharacterId::None` otherwise. A `Leaving` or `Requested` entry may still hold the id of a character whose roster Remove has not been seen yet (§4) |
| `wanted` | the player's intent: this local player should exist. It survives a disconnect, and a reconnect asks again for every wanted index (§7) |
| `lastRefusal`, `refusalSerial` | the last refusal the server sent for this index, and how many it has sent. The C ABI reports both, so a host sees a repeated refusal of the same reason as new |

Index `0` is the **primary** local player (`kPrimaryIndex`). It is wanted from construction: every client has
it, as every Unreal client has local player 0. The server seats it on its own when the connection attaches
(design §6.3), so the set never sends a Join for it after a reconnect (§7). A host may still request index 0
explicitly (`requestJoin(0)`, `requestLeave(0)`), for a server that does not seat the primary on attach.

The invariant the rules keep: a `Requested` or `Live` entry is wanted, and a `Leaving` entry is not. An
`Absent` entry may be either: wanted after a disconnect or after the server removed its character, not wanted
after a leave or a refusal.

## §3 The states and what moves them

| from | event | to |
|---|---|---|
| `Absent` | `requestJoin(i)`, or `onConnected()` for a wanted index ≥ 1 | `Requested` (send a Join) |
| `Requested` | the roster lists a character for `i` (`onRosterLocal`) | `Live` |
| `Live` | `requestLeave(i)` | `Leaving` (send a Leave) |
| `Requested` | `requestLeave(i)` | `Leaving` (send a Leave; the server handles the Join first) |
| `Leaving` | the roster removes its character (`onRosterRemoved`) | `Absent` |
| `Leaving` | `requestJoin(i)` | `Requested` (send a Join; the server handles the Leave first) |
| `Requested`, holding a listed character's sim id | the server refuses that Leave (`PrimaryStays`, `NotSupported`) or the Join (`AlreadySeated`) | `Live`: the leave did not happen, and that character still holds the seat (§6) |
| `Live` | the roster removes its character without a leave | `Absent`, still wanted |
| any | `onDisconnected()` | `Absent`, `simId` cleared, `wanted` kept |

`requestJoin` and `requestLeave` return whether the host must send the request. They return false for an index
outside the set, for a Join on a `Requested` or `Live` entry (already asked for, or already there), and for a
Leave on an `Absent` or `Leaving` entry (nothing to remove, or already asked). Either call still records the
intent: `requestJoin` sets `wanted`, `requestLeave` clears it.

The requests are idempotent on the server too. The Control lane is reliable and ordered, so a Leave then a Join
of one index reach the server in that order: the old character's Remove, then an Add with a new sim id (sim ids
are never reused, `SimCharacterId-rationale.md`).

## §4 The roster feed is a level, not an edge

A host does not see roster events; it sees the roster. Task 54's client lists the roster every frame and calls
`onRosterLocal(index, simId)` for every entry that is local in its view, then `onRosterRemoved(simId)` for each
sim id that has left the listing since the last frame. So `onRosterLocal` is called again and again for one
character, and the order of the two calls within a frame, and against a refusal taken in the same frame, is the
host's.

That shapes three rules:
- **A `Leaving` entry stays `Leaving`** while the roster still lists its character: `onRosterLocal` only records
  the sim id. Otherwise the leave in flight would be undone on the next frame and the entry would be `Live` and
  wanted until the Remove arrived. A `static_assert` holds this rule (§9).
- **A `Requested` entry ignores the sim id it already holds.** After a Leave then a Join of the same index, the
  old character is still listed until its Remove; it is not the answer to the new Join. A different sim id is,
  and makes the entry `Live`. When the server refuses the Leave (the primary of a server that seats it, or a
  server without seats), no Remove and no other id ever come and the old character keeps playing: the refusals
  then make the entry `Live` (§6), so the listing alone never has to decide it.
- **`onRosterRemoved` acts only on the entry that holds that sim id.** A `Requested` entry loses the old id and
  stays `Requested`; any other entry becomes `Absent`. A sim id no entry holds changes nothing.

`onRosterLocal` on an `Absent` or `Requested` entry also sets `wanted`: the client has that player now, so a
reconnect must ask for it again.

## §5 Which index joins, which leaves

- **`joinIndex(nowSeconds)`** returns the lowest index ≥ 1 that is not wanted. Unreal's server gives a new split
  player the lowest free child id ≥ 1 (the engine's child-connection id rule, design §3.1 step 8), so a client
  that has lost index 2 fills index 2 before 3, as there. When every index is wanted it returns nothing, records
  the cap notice (§8) and the host sends nothing. This is the client cap of design §3.1 step 3: Unreal's engine
  refuses the 5th local player on the client (`UGameViewportClient` caps local players at
  `og::brawler::session::maxLocalPlayersPerClient`, `OGBrawlerGameViewportClient.cpp`) and the player
  controller records the notice. `joinIndex` changes no entry; the host then calls `requestJoin` with the index.
- **`leaveIndex()`** returns the highest wanted index ≥ 1, or nothing. Unreal's `LeaveLocalPlayer` removes the
  last local player and never local player 0 (user ruling 2026-09-29, `OGBrawlerPlayerController-rationale.md`).
  Highest-first is that rule for seats addressed by index. Index 0 is never returned, for any wanted-set: a
  `static_assert` walks all of them (§9).

## §6 Refusals

`Refusal` is og-brawler's copy of og-sim-net's local-player refusal reasons (design §6.1, og-brawler-bevy task
49), with the wire's values: `NotSupported` 1, `IndexOutOfRange` 2, `AlreadySeated` 3, `NotSeated` 4,
`SessionFull` 5, `PrimaryStays` 6, `SpawnFailed` 8. Value 7 was the design's `Busy`, retired with the
per-connection rate limit (user 2026-11-29); seven reasons remain. `Op` is the wire's `Join` 1 and `Leave` 2.
The C ABI maps og-sim-net's enum onto this one with a `static_assert` per row (task 54), and reports the value as
a byte, so the values are pinned by a `static_assert` here too (§9).

`onRefused(op, index, reason, nowSeconds)` records the reason and counts it for that index (outside the set:
ignored), then:

| op | reason | effect |
|---|---|---|
| Join | `AlreadySeated` | the seat exists. A `Requested` entry that holds a sim id is `Live`: only a Leave then a Join gives a `Requested` entry an id, and a seat that still exists means that Leave did not happen, so the held id is the seat's character. A `Requested` entry with no id stays `Requested`: the seat's character is or will be listed, and `onRosterLocal` makes it `Live`. Any other state is kept |
| Join | any other | if the entry is `Requested`: the join ends. `wanted` is cleared; the entry is `Absent`, or `Leaving` when it still holds an old character's sim id (a Leave then a Join whose Join failed: the old character's Remove is still due). Any other state is the roster's or a later request's, and is kept |
| Leave | `NotSeated`, `IndexOutOfRange` | the server has no seat for it. A `Leaving` entry with no character becomes `Absent`; one whose character is still listed waits for the roster's Remove |
| Leave | `PrimaryStays`, `NotSupported` | the leave did not happen. A `Leaving` entry with a character is `Live` and wanted again; one without becomes `Absent`. A `Requested` entry that holds a sim id (a Join sent behind this Leave) is `Live`: its character stays, and the Join's own answer (`AlreadySeated`, or `NotSupported`) then finds a `Live` entry and changes nothing |
| Leave | `AlreadySeated`, `SessionFull`, `SpawnFailed` | nothing (the server sends these for a Join only) |

A Leave refusal changes only a `Leaving` entry, or a `Requested` one that holds a sim id. So `AlreadySeated` and
`NotSeated` never change a state the roster has set: a `Live` entry stays `Live`, and an entry the roster's
Remove made `Absent` stays `Absent` (the design's "a Leave that crosses a server-side removal", §6.11).

**No entry waits forever** (og-brawler-bevy task 53 rework 1, after a review found the primary stuck in
`Requested`). Each waiting state ends on an event the server always sends:
- `Requested` with no id: the roster's Add (`Live`), a Join refusal (`Absent`), or `AlreadySeated` and then the
  seat's listed character (`Live`).
- `Requested` holding an old character's id (a Leave then a Join): the Leave is accepted, so the Remove clears the
  id and the Join's answer decides as above. Or the Leave is refused (`PrimaryStays`, `NotSupported`): `Live`. If
  the link dropped that refusal (it keeps at most 16 and drops the oldest, og-brawler-bevy task 50), the Join's
  `AlreadySeated` makes it `Live`.
  A Join refusal with the Leave accepted makes it `Leaving` until the Remove.
- `Leaving` with a character: the Remove (`Absent`), or a refused Leave (`PrimaryStays`, `NotSupported`: `Live`).
  `NotSeated` means the server already removed it, and its Remove comes first on the ordered lane.
- `Leaving` with no character (a Join then a Leave): the Join's Add gives it the id, then the Leave's Remove; or
  the Join is refused and the Leave answers `NotSeated` (`Absent`).

The server's desk admits or refuses every request (design §6.3): an admitted one shows in the roster, a refused one
is answered. Refusals and roster messages travel on the one reliable, ordered Control lane, so for one connection
they arrive in the order the server handled the requests: the Leave's answer before the Join's.

`SessionFull` also records the session-full notice (§8). The other reasons show no notice: `IndexOutOfRange` on
a Join means the server's per-connection cap is lower than the client's, and the cap text would name the
client's number, not the server's.

## §7 Disconnect and reconnect

`onDisconnected()` makes every entry `Absent` and clears every sim id; the roster that listed them is gone. It
keeps `wanted`. `onConnected()` then returns the wanted indices ≥ 1, lowest first, and moves each to `Requested`:
the host sends a Join for each. Index 0 is not returned, because the server seats the primary player itself when
the connection attaches. This is what Unreal's engine does on a reconnect: when a client's connection is
accepted, it sends a split join for every local player it already has but the primary (the engine's
NetConnection.cpp, design §3.3). An entry that is not `Absent` is not returned, so a second `onConnected` call
returns nothing.

## §8 The notices

One notice at a time; the latest recorded wins.
- **The cap notice:** `joinIndex` returned nothing. The text is `brawlerJoinScreen::localPlayerLimitNoticeText`
  for `og::brawler::session::maxLocalPlayersPerClient`, the same text Unreal's HUD shows for the same case.
- **The session-full notice:** a `SessionFull` refusal. The text is
  `brawlerJoinScreen::localPlayerSessionFullNoticeText` for the set's `sessionMaxPlayers`. Unreal has no such
  text: there a full session closes the whole client at login (design §3.1 step 6; read from the engine source, not
  measured), while an engine-less server
  answers `SessionFull` and the client stays connected (design §6.11).

`notice(nowSeconds)` returns the text while `brawlerJoinScreen::localPlayerLimitNoticeVisible` holds for the
seconds since the notice was recorded, so both notices show for `brawlerJoinScreen::kLocalPlayerLimitNoticeSeconds`
(4 s) and nothing after, nor before the moment they were recorded. `noticeKind` answers which notice is showing,
without building the text. The times are the host's clock in seconds, as a `double`; the difference is narrowed to
`float` only for the window test, as Unreal's join-session subsystem does with its platform clock. A NaN time
shows nothing.

`sessionMaxPlayers` is a constructor argument (default `og::brawler::session::hardPlayerCeiling`, 8) because a
client does not know the server's configured maximum; a host that knows it passes it.

## §9 What the compiler holds

The `static_assert`s at the end of the header:
- the set's array has one entry per local index, `og::brawler::session::maxLocalPlayersPerClient` of them, and
  that constant is at least 1 and at most `og::brawler::session::hardPlayerCeiling`, so one client can never ask
  for more players than a session admits (Unreal's game mode asserts the same pair, `OGBrawlerUEGameMode.cpp`);
- `Op` and `Refusal` have the wire's values (§6);
- `leaveIndex` never returns index 0, over every wanted-set of the other indices (`detail::leaveIndexNeverNamesThePrimary`);
- a `Leaving` entry stays `Leaving` when the roster lists its character again (`detail::aListedLeavingPlayerStaysLeaving`).

The last two are scenarios run at compile time; the class is `constexpr` throughout except `notice`, which builds
a `std::string`.

## §10 The tests

`BrawlerLocalPlayersTest.cpp` (og-brawler-tests, tags `[BrawlerJoinScreen][BrawlerLocalPlayers]`) pins every
transition of §3 to §8. Among them: `joinIndex` and `leaveIndex` over all eight wanted-sets of indices 1 to 3;
the 5th local player, which sends nothing and shows the cap notice for its window only; `SessionFull` clearing
`wanted` and showing the session-full text; `AlreadySeated` and `NotSeated` leaving the roster's states alone;
and a disconnect then a reconnect asking again for exactly the wanted indices but 0. The join screen's test file
pins the session-full text itself (`JoinScreen.TheSessionFullNoticeStatesTheSessionsPlayerLimit`).
