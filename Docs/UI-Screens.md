# DarkAge screens: keys, settings and what to check

All screens are built in C++ in `Source/DAUI` (no Blueprint assets needed). They read replicated state and only send
the components' ID-only `Request*` calls; the server decides everything.

## Keys (rebindable in Settings > Controls, saved per machine in GameUserSettings.ini)

| Default | Opens |
|---|---|
| E | Interact / talk (prompt shows the bound key) |
| I | Character and bags |
| L | Quest log |
| B | Market |
| M | Map |
| J | Bounties |
| H | Hirelings |
| Esc | Closes the talk window or the open screen; opens Settings when nothing is open (not rebindable) |

Keys are polled from `UDAUIUserPrefs` every frame (`UDAUISubsystem::PollHotkeys`), so a rebind works at once and the
keys no longer sit in the input component next to Enhanced Input. Keys find their tab by panel class
(`UDAUIRoot::FindTabByClass`), so reordering `PanelClasses` cannot send a key to the wrong screen. (Before this,
the hard-coded tab numbers were stale: B opened Quests, M opened Bank, J opened Map.)

## Screens

- **Quest log (L):** list (finished work first), detail with giver, place, progress bar, reward, time left, Turn in,
  Abandon (press twice).
- **Job board:** opens by itself when the player reads an `ADAJobBoard`; the subsystem forwards the server's answer
  (`UDAQuestComponent::OnBoardReceived`) to the panel. Accept per row, "Read again" refreshes.
- **Hirelings (H):** each contract with task, wage, time left, goods owed; Collect, Dismiss (press twice). Hiring
  happens in the talk window.
- **Settings:** Graphics (window mode, resolution, render scale, vsync, frame limit, overall preset and every
  scalability group; Apply, Defaults, Auto-detect), Audio (master, music, effects, ambience, voices), Controls
  (screen keys + every Enhanced Input player-mappable action when user settings are on; otherwise a key reference),
  Interface (quest tracker, first steps guide, minimap, nameplates, greetings, d20 rolls).
- **HUD:** interaction prompt is a key cap plus label on a dark pill; toasts on a dark pill; quest tracker (up to 3,
  right edge, middle height; toggle in Settings > Interface).
- **Weather signs:** cold, wet and hot icons and an exposure meter right of the stamina bar, frost on the screen edges
  when cold (toggle in Settings > Interface). Project Settings > DarkAge UI > Weather; see `TDD/11-World-Time-and-Weather.md`.
- **Escort line:** top centre while you have someone to walk: an arrow, the next step ("Talk to Edda to set off", "Lead Edda
  to ...", "Edda is waiting") and the distance. Goes with the quest tracker toggle; place, arrow size and an off switch are in
  Project Settings > DarkAge UI > HUD > Escort.
- Built-in look (no theme asset): rounded umber panels with a faint gold edge, buttons that light with a gold edge
  on hover, darken when pressed and fade when disabled. A `DA_UITheme` asset still replaces all of it.

## Audio setup (optional)

Project Settings > Game > DarkAge UI > Audio: set `VolumeMix` and the sound classes. With nothing set, Master still
works (engine volume multiplier); the other volumes save but change nothing until their class is set.

## Enhanced Input rebinding (optional)

Project Settings > Enhanced Input: turn on user settings, and give each action a Player Mappable Key Settings name.
Those actions then appear in Settings > Controls and can be rebound.

## To check in PIE

1. Each key opens its own screen (I, L, B, M, J, H); the same key closes it; Esc closes; Esc with nothing open opens Settings.
2. Rebind a screen key in Settings > Controls; it works at once; taking a key another screen uses swaps them.
3. Read a job board: the Job board tab opens with offers; Accept moves one to the quest log and the HUD tracker.
4. Hire from the talk window, then Collect / Dismiss from Hirelings.
5. Graphics Apply, Defaults and Auto-detect; volumes change sound; toggles in Interface take effect.
6. `DA.UI.PreviewChill 0.9` and `DA.UI.PreviewWetness 0.5`: signs, meter and frost appear beside the stamina bar, clear of the chat box; -1 clears them.
7. Tests: `DA.UI.Weather`, `DA.UI.Settings` (new) plus the existing `DA.UI` suite.
