# Parties and Chat

**Parties** are short-lived groups of up to five players who adventure together: they cannot hurt each other (by default), share creature kill credit and the killer's loot window, earn no infamy against each other, and get their own chat channel. **Chat** is the in-game text system with six channels (nearby, region, guild, party, whisper, system), server-side cleaning, rate limits, repeat blocking, mutes and ignore lists, shown in a chat box with tabs and slash commands.

Both are server-authoritative: a client only states intent ("invite this player", "say this on guild chat"), and the server decides who is in which group and who hears each line. The rules live in plain-data structs (`FDAPartyRoster`, `FDAChatRouter`) with no world or network code, so they are tested quickly. Code: `DAGameplay` module under `Parties/` and `Chat/`; the chat box and party frame are in `DAUI`.

---

## Parties

### How it plays

1. **Invite.** A player who is not in a party can always invite. Inside a party only the leader invites, unless the rules let members invite. The invited player must not already be in a party.
2. **Answer.** The invite shows on the invited player's party frame with Accept and Decline. It lasts 60 s. A player can have at most 5 open invites at once.
3. **Form or join.** Accepting a solo player's invite forms a new party with the inviter as leader. Accepting an invite from someone already in a party joins whatever party they are in at that moment (checked again then). Accepting drops all your other invites.
4. **Party frame.** The HUD shows one row per partymate (leader first, marked with `* `) with their health, plus Leave.
5. **Leave, kick, hand over, disband.** Anyone can leave. Only the leader can kick, hand leadership to another member, or disband. A party that would drop to one member ends.
6. **Leader goes away.** A leaving leader hands over to the longest-serving online member. A leader offline for 60 s hands leadership on the same way. A member offline for 5 minutes is removed.
7. **Fighting together.**
   - Partymates do **no damage** to each other (and heavy-attack executions on them are refused), unless the rules allow friendly fire everywhere or in the zone tier the target stands in.
   - Partymates within 60 m of a creature's death, alive and online, **share its kill credit**: quest credit, the coin split and carcass rights, even if they never landed a hit.
   - When a player kills another player, the killer's partymates **share the killer's exclusive loot window** on the remains.
   - Partymates earn **no infamy** for killing each other and **cannot claim bounties** on each other, and this lasts 10 minutes after they stop being in a party together (so nobody can leave, kill and regroup to hand over a bounty).
8. **Party chat.** `/p` talks to your party.

Parties are not saved: they end when the server restarts.

There is no party experience sharing: skills in DarkAge are learned by use (see [Skills and Progression](Skills-and-Progression)), so the only shared rewards are kill credit and the loot window.

### Rules and numbers (`FDAPartyRules`)

From [`Parties/DAPartyTypes.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Parties/DAPartyTypes.h).

| Field | Default | Limits | Meaning |
| --- | --- | --- | --- |
| `MaxMembers` | 5 | 2..40 | Most players in one party, leader included |
| `InviteLifetimeSeconds` | 60 s | >= 5 | How long an invite stays open |
| `MaxOpenInvitesPerPlayer` | 5 | 1..50 | Open invites one player can have waiting, so nobody can be flooded |
| `bMembersCanInvite` | false | | Off: only the leader invites (a solo player always can) |
| `bAllowFriendlyFire` | false | | Partymates can hurt each other everywhere |
| `FriendlyFireZoneTiers` | empty | | Zone tiers where partymates can hurt each other even with friendly fire off (for example Full) |
| `KillCreditRange` | 6000 cm (60 m) | >= 0 | Partymates within this range of a creature's death share its credit. 0 turns shared credit off |
| `bShareKillerLootWindow` | true | | The killer's partymates share the killer's exclusive loot window on a player's remains |
| `AssociationGraceSeconds` | 600 s (10 min) | >= 0 | After two players stop being partymates, infamy still treats them as associated this long. 0 turns it off |
| `OfflineRemovalSeconds` | 300 s (5 min) | >= 0 | A member offline this long is removed. 0 keeps offline members |
| `LeaderHandoverSeconds` | 60 s | >= 0 | A leader offline this long hands leadership to the longest-serving online member. 0 never hands over |

`FDAPartyRules::AllowsFriendlyFireIn(Tier)` = `bAllowFriendlyFire || FriendlyFireZoneTiers.Contains(Tier)`. `Validate` refuses values outside the limits above; a bad asset falls back to the built-in defaults.

`EDAPartyResult` (every refusal leaves the roster untouched): `Ok`, `InvalidPlayer`, `CannotTargetSelf`, `NotInParty`, `NotLeader`, `NotAMember`, `TargetInParty`, `AlreadyInParty`, `PartyFull`, `NoInvite`, `TooManyInvites`, `RateLimited`, `ServerError`.

`EDAPartyEventType`: `InviteSent`, `InviteDeclined`, `InviteExpired`, `Formed`, `Joined`, `Left`, `Kicked`, `RemovedOffline`, `LeaderChanged`, `Disbanded`.

### How it works

| Piece | File | Job |
| --- | --- | --- |
| `FDAPartyId`, `EDAPartyResult`, `EDAPartyEventType`, `FDAPartyEvent`, `FDAPartyRules`, `UDAPartyRulesAsset`, `FDAPartyMemberView`, `FDAPartyInviteView`, `FDAPartyMember`, `FDAParty`, `FDAPartyInvite` | [`Parties/DAPartyTypes.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Parties/DAPartyTypes.h) | Data and tuning. Party ids are server-assigned, unique for the life of the process (`P<n>`) |
| `FDAPartyRoster` | [`Parties/DAPartyRoster.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Parties/DAPartyRoster.h) | Pure rules and state: invites, accept, leave, kick, leadership, disband, presence, association memory, events |
| `UDAPartySubsystem` | [`Parties/DAPartySubsystem.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Parties/DAPartySubsystem.h) | World subsystem (server): drives the roster, runs the clock, writes views, installs hooks |
| `UDAPartyComponent` | [`Parties/DAPartyComponent.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Parties/DAPartyComponent.h) | On `ADAPlayerState`: request RPCs and the replicated view |
| `UDAUIPartyFrame` | [`DAUI/Public/DAUIPartyFrame.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAUI/Public/DAUIPartyFrame.h) | The HUD party frame |

**Roster facts** (`FDAPartyRoster`):
- A player is in at most one party. A party always has at least two members.
- An invite names the inviter, not a party.
- Re-inviting the same player refreshes the expiry.
- `RecentlyGroupedUntil` remembers each pair (order-independent `PairKey`) and until when they count as associated.
- `AreAssociated(A, B, Now)`: same party now, or within the grace.
- `ShouldBlockDamage(Attacker, Defender, Tier, Rules)`: same party and friendly fire not allowed in that tier. Strangers are never blocked by parties; hurting yourself is not a party matter.
- `GetSharedCredit`: partymates of anyone in the participant list who are not participants themselves and pass the subsystem's eligibility test (online, alive, within `KillCreditRange`).
- `PickSuccessor`: longest-serving online member, else longest-serving at all.
- `UpdatePresence` marks members online or offline from the connected-player set, removes long-offline members and hands on leadership.
- Every change is queued as an event; `TakeEvents` hands them over oldest first.

**The clock** (`UDAPartySubsystem`, every `TickIntervalSeconds`, 1 s, minimum 0.25): update presence from connected players, expire invites and association memories, then `Publish`: log each event (`Party P<n>: <player> <event> <other>`), broadcast `OnPartyEventNative`, and refresh every online player's view (skipped when unchanged, so an idle refresh costs no bandwidth). Party time is server world time.

**Hooks the party subsystem installs or answers:**

| System | How | Effect |
| --- | --- | --- |
| Damage | `UDAExecCalc_Damage` asks `IsDamageBlocked(Source, Target)` | Partymate hits do nothing unless friendly fire is allowed in the target's zone tier. Non-players are never blocked here |
| Executions | `DACombatHit.cpp` asks `IsDamageBlocked` | No heavy-attack execution on a partymate |
| Creature kills | `ADAEnemyCharacter` calls `AddSharedKillCredit(Participants, Location)` before paying out | Nearby partymates join the participant list for quest credit, the coin split (`FDAEnemyContribution::SplitCoins`, nothing created or lost) and carcass rights |
| Player remains | `ADALootContainer::CheckAccess` asks `SharesLootWindow(Killer, Looter)` | Killer's partymates may loot during the exclusive window (see [Zone Risk Tiers and Death Loot](Zone-Risk-Tiers-and-Death-Loot)) |
| Infamy | `UDAInfamySubsystem::SetExtraAssociationProvider` (party source), with `bInstallInfamyHooks` | Partymates and recent partymates are associated (see [Infamy and Bounties](Infamy-and-Bounties)) |
| Chat | `UDAChatSubsystem::SetPartyResolver` at begin play | `/p` reaches the speaker's party. Without it, everyone is in no party and `/p` is refused |

Other C++ helpers for anything that wants the party channel: `MakeChannelName(PartyId)` (for example `Party.12`), `GetPartyIdValue(Key)`, `GetPartyIdOf(PlayerState)`, `GetChatRecipients(Sender)` (online members, sender included; empty when in no party). Blueprint: `AreInSameParty(A, B)` (authority only).

### Server authority and replication

`UDAPartyComponent` (on the player state):

| Client call | Server RPC (Reliable) | Subsystem |
| --- | --- | --- |
| `RequestInvite(PlayerState)` | `ServerInvite` | `Invite` |
| `RequestRespondToInvite(InviterKey, bAccept)` | `ServerRespondToInvite` | `RespondToInvite` |
| `RequestLeave()` | `ServerLeave` | `Leave` |
| `RequestKick(MemberKey)` | `ServerKick` | `Kick` |
| `RequestTransferLeadership(MemberKey)` | `ServerTransferLeadership` | `TransferLeadership` |
| `RequestDisband()` | `ServerDisband` | `Disband` |

- Rate limit: `MinSecondsBetweenRequests` = 0.25 s (refused with `RateLimited`).
- Member and inviter keys are capped at 128 characters and must be non-empty; they are checked against the roster. The acting player is always the connection's own player state.
- Answers come back on `ClientPartyResult` (Client, **Unreliable**) and fire `OnPartyResult(Action, Result)`.

| Property | Who sees it |
| --- | --- |
| `PartyId` | Everyone |
| `bIsLeader`, `Members` (`FDAPartyMemberView`: key, display name, leader, online), `Invites` (`FDAPartyInviteView`: inviter key and name, expiry in server time) | Owner only |

`OnPartyViewChanged` fires on every machine that sees the party id change, and on the owner for the lists. Member health in the frame comes from each member's own replicated attributes, so nothing extra is sent.

### Settings and content

```ini
[/Script/DAGameplay.DAPartySubsystem]
RulesAsset=/Game/DarkAge/Parties/DA_PartyRules.DA_PartyRules
```

| Key | Default | Meaning |
| --- | --- | --- |
| `RulesAsset` | unset | `UDAPartyRulesAsset`; unset or invalid uses built-in rules |
| `TickIntervalSeconds` | 1 | Clock pass |
| `bInstallInfamyHooks` | true | Partymates associated for infamy |

Not set in the repo's `Config/*.ini` on master.

**Party frame** (`UDAUIPartyFrame`): built in C++ so it works with no asset. To restyle, make a Blueprint subclass, change its Style values (`RowWidth` 220, `HealthBarHeight` 10, `NameFontSize` 13, offline name colour, `LeaderMarker` "`* `"), and set it as **Party Frame Class** in **Project Settings > Game > DarkAge UI** (`UDAUISettings::PartyFrameClass`). A subclass that builds its own widget tree replaces the C++ layout and can drive itself from `GetRows()`, `GetInvite()` and the request functions. `OnPartyRowsRebuilt(NumRows)` fires after rows are rebuilt.

### Console commands

Dev only (not in Shipping), run on the server:

| Command | Does |
| --- | --- |
| `DA.Party.Dump` | Logs every party on the server (`*` marks the leader) |
| `DA.Party.Invite <InviterName> <TargetName>` | Sends an invite as if the inviter asked (all rules still apply) |

---

## Chat

### How it plays

1. Press **Enter** to open the chat box's input line, or **/** to open it with a slash already typed. **Escape** closes it.
2. Type a line. A line with no prefix goes to the current default channel (the tab's channel; Nearby for the All tab).
3. Use slash commands to pick a channel, whisper, reply or ignore (see the table below). A channel command alone (for example `/g`) makes that channel the default.
4. The server cleans the line, checks it, works out who hears it and delivers it. Refused lines come back with a reason shown in the box ("You're sending messages too fast. Wait a moment.").
5. Tabs filter what you see: All, Nearby, Region, Guild, Party, Whisper. System lines show in every tab; whispers show in All and Whisper.

### Channels (`EDAChatChannel`)

| Channel | Who hears it | Refused with |
| --- | --- | --- |
| `Nearby` | Everyone whose body is within `NearbyRadius` (2500 cm = 25 m) of the speaker's body | `NotInWorld` if the speaker has no body (dead, spectating, loading) |
| `Region` | Everyone standing in the same market region as the speaker (from the player's `UDAMarketComponent`) | `NoRegion` outside every market region |
| `Guild` | The speaker's guild, wherever its members are (from `UDAGuildComponent`) | `NotInGuild` |
| `Party` | The speaker's party (from the party resolver) | `NotInParty` |
| `Whisper` | One named online player | `NoTarget` (nobody, or more than one, has that name), `CannotTargetSelf` |
| `System` | Server notices; players cannot send on it | `ChannelNotSendable` |

The speaker always receives their own line on group channels. A whisper sends the line to the target and an **echo** (`bOutgoing = true`, with `TargetName`) back to the sender, shown as `[To Name] text`; the receiver sees `[From Name] text`.

Name matching for whispers and ignores (`FDAChatRouter::FindByName`): an exact case-sensitive match wins; otherwise exactly one case-insensitive match; otherwise no target.

### Rules and numbers

| Rule | Default | Where |
| --- | --- | --- |
| Message length (after cleaning) | **200** characters (`MaxMessageLength`, clamped 1..1000) | Config on `UDAChatSubsystem` |
| Raw length refused before looking at it | `max(4 x MaxMessageLength, 256)` = 800 at runtime (the struct default in `FDAChatRules` is 1024, overwritten at `Initialize`) | `UDAChatSubsystem::Initialize` |
| Whisper or ignore name length | 64 (`MaxNameLength`) | `FDAChatRules` |
| Nearby radius | 2500 cm | Config |
| Rate limit burst | **5** lines (`BurstSize`, min 1) | Config |
| Rate limit refill | **0.5** lines per second = one line every 2 s once the burst is spent (`RefillPerSecond`) | Config |
| Repeat window | **10** s: the same text (ignoring case) on the same channel is refused (`RepeatWindowSeconds`, 0 turns it off) | Config |
| Ignore list size | **100** (`MaxIgnored`) | Config |
| Client scrollback | 200 lines (`UDAChatComponent::MaxHistory`, 10..2000) | Component default |
| Chat box lines on screen | 150 (`UDAUIChatBox::MaxLines`) | Widget default |

**Cleaning** (`FDAChatRouter::CleanText`): ASCII control characters and DEL, the no-break and ideographic spaces, and invisible characters that can hide text or flip its direction (zero-width characters, bidi embeddings and isolates, the BOM) become spaces; runs of spaces collapse to one; the ends are trimmed. A line with nothing left is `Empty`. A line over the limit is `TooLong`: lines are **refused, not cut**, "so nobody sends half a sentence".

**Rate limit** (`TryConsumeToken`): a token bucket per player that starts full at `BurstSize` and refills at `RefillPerSecond`. A token is spent for any attempt that gets past the cheap checks (channel, sender, mute, raw length), even if the line is then refused for another reason, "so a client can't flood the server with bad lines".

**Order of checks** (`FDAChatRouter::Route`): channel sendable, sender valid, not muted, raw length, rate limit token, clean text, repeat, channel membership, then remove recipients who ignore the sender. Only a line that passes everything is recorded as the last line for the repeat check.

**Mutes:** `UDAChatSubsystem::MutePlayer(Key, Seconds)` mutes until a steady clock (`FPlatformTime::Seconds`, not paused or slowed by game time) reaches now + Seconds; 0 or less unmutes. Muted players get `Muted` ("You can't chat right now: a moderator muted you.").

**Ignore lists:** one-way and silent. An ignored player is never told; their lines, whispers included, simply do not reach the person ignoring them, and they still see their own echo. `/ignore name` works on online players; `/unignore name` works by the name on the list (case-insensitive), so offline players can be unignored. `/ignore` alone lists the names. Results: `IgnoreListFull`, `AlreadyIgnored`, `NotIgnored`.

**Housekeeping:** every 60 s the router prunes fully refilled rate buckets, expired repeat records and expired mutes, so its maps do not grow forever.

`EDAChatResult`: `Ok`, `Empty`, `TooLong`, `RateLimited`, `Repeated`, `Muted`, `NotInWorld`, `NoRegion`, `NotInGuild`, `NotInParty`, `NoTarget`, `CannotTargetSelf`, `ChannelNotSendable`, `IgnoreListFull`, `AlreadyIgnored`, `NotIgnored`, `ServerError`. Only failures are sent back to the client.

### Slash commands

From `DAChatCommands::ParseLine` ([`DAChatCommands.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Chat/DAChatCommands.h)), case-insensitive:

| Command | Aliases | Does |
| --- | --- | --- |
| `/s text` | `/say`, `/n`, `/near`, `/nearby` | Nearby |
| `/rg text` | `/region`, `/z`, `/zone` | Region |
| `/g text` | `/guild` | Guild |
| `/p text` | `/party` | Party |
| `/w name text` | `/whisper`, `/t`, `/tell`, `/msg` | Whisper. Quote names with spaces: `/w "Ada Wren" hi` |
| `/r text` | `/reply` | Whisper the last person who whispered you ("No one has whispered you yet." if none) |
| `/ignore name` | | Ignore an online player |
| `/ignore` | | List who you ignore |
| `/unignore name` | | Stop ignoring |
| `/help` | `/?` | List the commands |
| `//text` | | Sends "/text" literally on the default channel |
| `/g` (any channel command alone) | | Makes that channel the default (for whispers, the target too) |

Any other slash command goes to `UDAUIChatSubsystem`: native handlers registered with `RegisterSlashCommand` run first (on master, `/dowse` is registered there to hold out a dowsing rod; see [Exploration and Discoveries](Exploration-and-Discoveries)); then a Blueprint listener on `OnUnhandledSlashCommand`; otherwise the box says the command is unknown. These handlers run on the client only, so anything that changes the game must still go through a server-checked request.

Display format (`FormatChatLine`): `[Nearby] Ada: hello`, `[Region] ...`, `[Guild] ...`, `[Party] ...`, `[From Ada] hi`, `[To Ada] hi`, `[System] text`.

### How it works

| Piece | File | Job |
| --- | --- | --- |
| `EDAChatChannel`, `EDAChatResult`, `FDAChatMessage`, `FDAChatRules`, `FDAChatParticipant`, `FDAChatIgnoreEntry` | [`Chat/DAChatTypes.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Chat/DAChatTypes.h) | Data |
| `FDAChatRouter`, `FDAChatOutcome` | [`Chat/DAChatRouter.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Chat/DAChatRouter.h) | Pure rules: cleaning, rate limits, repeats, mutes, ignore lists, routing |
| `DAChatCommands`, `FDAChatParsedLine`, `EDAChatLineKind`, `EDAChatTab` | [`Chat/DAChatCommands.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Chat/DAChatCommands.h) | Client-side parsing and formatting (nothing here is trusted by the server) |
| `UDAChatSubsystem` | [`Chat/DAChatSubsystem.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Chat/DAChatSubsystem.h) | World subsystem (server): gathers online players, routes, delivers |
| `UDAChatComponent` | [`Chat/DAChatComponent.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Chat/DAChatComponent.h) | On `ADAPlayerState`: send and ignore RPCs, received history, ignore names |
| `UDAUIChatSubsystem` | [`DAUI/Public/DAUIChatSubsystem.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAUI/Public/DAUIChatSubsystem.h) | Local-player subsystem: creates the chat box, binds Enter, `/` and Escape, client slash handlers |
| `UDAUIChatBox` | [`DAUI/Public/DAUIChatBox.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAUI/Public/DAUIChatBox.h) | The chat box widget with tabs |

```mermaid
sequenceDiagram
    participant ChatBox as UDAUIChatBox (client)
    participant Comp as UDAChatComponent
    participant Sub as UDAChatSubsystem (server)
    participant Router as FDAChatRouter
    ChatBox->>ChatBox: DAChatCommands::ParseLine
    ChatBox->>Comp: RequestSend(Channel, Text, WhisperTarget)
    Comp->>Sub: ServerSendChat (Reliable) -> HandleSend
    Sub->>Sub: GatherOnline: one FDAChatParticipant per player (key, name, body, region, guild, party)
    Sub->>Router: Route(sender, channel, text, target, online, steady now, UTC now)
    Router-->>Sub: FDAChatOutcome (result, message, recipients, echo)
    alt refused
        Sub->>Comp: SendResultToOwner -> ClientChatResult (Reliable) -> OnChatResult
    else ok
        Sub->>Comp: DeliverToOwner per recipient -> ClientReceiveChat (Reliable) -> OnChatMessage
        Sub->>Sub: OnChatRoutedNative(sender, message, recipient count)
    end
```

The participant record is built by the server from its own state: key from `FDAPlayerKey::FromPlayerState`, display name from the player state, location from the pawn, region from `UDAMarketComponent::GetCurrentRegion` (or a custom `SetRegionResolver`), guild from `UDAGuildComponent::GetGuildId`, party from the party resolver. "A client can't talk into a group it isn't in."

Server tools: `SendSystemMessage(To, Text)` sends a system line to one player, or to everyone online when `To` is null (system lines allow up to 1000 characters). On master, the exploration discovery system uses it to announce "<player> is the first to find <place>." `OnChatRoutedNative` fires for every routed line, text included ("don't log it in shipping builds").

### Server authority and replication

| RPC / property | Direction | Notes |
| --- | --- | --- |
| `ServerSendChat(Channel, Text, WhisperTarget)` | Client to server, Reliable | Intent only |
| `ServerSetIgnored(PlayerName, bIgnore)` | Client to server, Reliable | |
| `ClientReceiveChat(Message)` | Server to owner, Reliable | Adds to history (capped at `MaxHistory`); a whisper from someone sets `LastWhisperFrom` for `/r` |
| `ClientChatResult(Channel, Result)` | Server to owner, Reliable | Failures only |
| `IgnoredNames` | Replicated to the owner | Only the server writes it |

Messages carry display names only, never player ids. `AddLocalNotice(Text)` adds a line only this client sees (help text, a local error); it is never sent anywhere.

### Settings and content

```ini
[/Script/DAGameplay.DAChatSubsystem]
MaxMessageLength=200
NearbyRadius=2500
BurstSize=5
RefillPerSecond=0.5
RepeatWindowSeconds=10
MaxIgnored=100

[/Script/DAUI.DAUIChatSubsystem]
ChatBoxClass=/Game/DarkAge/UI/WBP_ChatBox.WBP_ChatBox_C
bEnabled=True
```

All optional; not set in the repo's config on master, so the defaults above apply. `UDAUIChatSubsystem` runs only where there is a local player, never on a dedicated server; set `ChatBoxClass` to a Blueprint subclass to restyle, or `bEnabled=False` to turn the box off.

Chat box defaults (`UDAUIChatBox`, Category "DA|Chat"):

| Property | Default |
| --- | --- |
| `BoxSize` | 460 x 230 |
| `ScreenOffset` | (24, -190) from the screen's bottom-left, clear of the vitals |
| `FontSize` | 13 (8..32) |
| `MaxLines` | 150 |
| `IdleOpacity` / `ActiveOpacity` | 0.35 / 0.85 |
| `Tabs` | All, Nearby, Region, Guild, Party, Whisper (an empty list shows just All) |
| `ChannelColors` | Nearby off-white, Region light blue, Guild green, Party blue, Whisper pink, System gold (missing channels use white) |

---

## Saving

Nothing on this page is saved. Parties live in memory and end on restart. Chat ignore lists and mutes also live in memory and reset on restart (`FDAChatRouter::SetIgnored` exists for loading a saved list, but nothing calls it on master).

---

## Console and admin commands

| Command | Kind | Does |
| --- | --- | --- |
| `DA.Party.Dump` | Dev console | Logs every party |
| `DA.Party.Invite <InviterName> <TargetName>` | Dev console | Sends an invite as if the inviter asked |
| `da mute <player\|id:netid> <30m\|2h\|7d\|perm> [reason]` | Admin suite, Moderator | Records a mute, saved in `Saved/DAAdmin/Moderation.json` |
| `da unmute <name\|netid>` | Admin suite, Moderator | Lifts a mute |
| `da mutes` | Admin suite, Moderator | Lists mutes that have not run out |

Note: the admin suite's mute list and chat's own mute (`UDAChatSubsystem::MutePlayer`) are separate on master. The `da mute` help text says "chat will check it once chat exists", and nothing yet copies admin mutes into chat, so `da mute` does not stop a player chatting. See [Admin Suite and Debugging](Admin-Suite-and-Debugging).

---

## Tests

Filters `DA.Gameplay.Party` and `DA.Gameplay.Chat`; the whole suite runs with `DA.` (with the dot). See [Build and Test Guide](Build-and-Test-Guide).

| Test | File | Covers |
| --- | --- | --- |
| `DA.Gameplay.Party.Form` | `DAPartyTests.cpp` | Solo invite forms a party, inviter leads |
| `DA.Gameplay.Party.InviteRules` | same | Leader-only invites, members-can-invite rule, targets in a party |
| `DA.Gameplay.Party.StaleInvite` | same | Expired and no-longer-valid invites |
| `DA.Gameplay.Party.SizeCap` | same | `PartyFull` |
| `DA.Gameplay.Party.Leave` | same | Two become one: the party ends |
| `DA.Gameplay.Party.Kick` | same | Leader-only kick |
| `DA.Gameplay.Party.Leadership` | same | Transfer and handover |
| `DA.Gameplay.Party.Presence` | same | Offline removal, leader handover |
| `DA.Gameplay.Party.FriendlyFire` | same | Blocked in every tier by default; allowed per tier or globally; ex-members can fight |
| `DA.Gameplay.Party.SharedCredit` | same | Creature kill credit |
| `DA.Gameplay.Party.LootWindow` | same | Killer's partymates share the window |
| `DA.Gameplay.Party.Association` | same | Grace period after leaving |
| `DA.Gameplay.Party.RulesValidate` | same | Validation limits |
| `DA.Gameplay.Party.LootAccess` | `DAPartyInfamyTests.cpp` | Loot container access with parties |
| `DA.Gameplay.Party.Infamy.NoInfamyBetweenMembers` | same | Association with infamy |
| `DA.Gameplay.Party.Infamy.NoBountyClaimsOnMembers` | same | Bounty claims blocked |
| `DA.Gameplay.Party.Chat.Routing` | `DAPartyChatTests.cpp` | `/p` routing through the party resolver |
| `DA.Gameplay.Chat.Clean` | `DAChatTests.cpp` | Cleaning, refusing empty and too-long lines |
| `DA.Gameplay.Chat.RateLimit` | same | Burst and refill |
| `DA.Gameplay.Chat.RepeatAndMute` | same | Repeat window, mutes |
| `DA.Gameplay.Chat.Routing.Nearby` | same | Radius, no body |
| `DA.Gameplay.Chat.Routing.Groups` | same | Region, guild, party |
| `DA.Gameplay.Chat.Routing.Whisper` | same | Name matching, echo, self |
| `DA.Gameplay.Chat.Membership` | same | No talking into a group you are not in |
| `DA.Gameplay.Chat.Ignore` | same | Silent one-way ignore, unignore offline, cap |
| `DA.Gameplay.Chat.Prune` | same | Idle state dropped |
| `DA.Gameplay.Chat.Commands` | same | Slash command parsing |
| `DA.Gameplay.Chat.Display` | same | Tabs and line format |

---

## Known gaps and open work

- **No in-game way to send a party invite.** The party frame shows invites with Accept and Decline, and Leave, but there is no invite button or `/invite` command on master; invites come from Blueprint calls to `RequestInvite` or the dev command `DA.Party.Invite`.
- **Party events are not shown in chat.** `OnPartyEventNative` has no listener on master; events are logged only.
- **Admin mutes do not reach chat** (see above).
- **Nothing is saved:** parties, ignore lists and chat mutes reset on restart.
- **No party loot rules** (round robin, need or greed) beyond the shared loot window and creature kill credit.
- **No chat profanity filter**; cleaning only removes invisible and control characters.

---

## Related pages

- [Infamy and Bounties](Infamy-and-Bounties)
- [Zone Risk Tiers and Death Loot](Zone-Risk-Tiers-and-Death-Loot)
- [Guild Territory and Sieges](Guild-Territory-and-Sieges)
- [Combat](Combat)
- [Regional Markets and Coin](Regional-Markets-and-Coin) (market regions for region chat)
- [Admin Suite and Debugging](Admin-Suite-and-Debugging)
