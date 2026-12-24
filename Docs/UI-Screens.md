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
| Backspace | Puts away the hint on the HUD |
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
- **Settings:** Graphics (graphics card, window mode, resolution, vsync, frame limit, overall preset, upscaling, render
  scale and every scalability group; Apply, Defaults, Auto-detect; see Graphics presets below), Audio (master, music, effects, ambience, voices), Controls
  (screen keys + every Enhanced Input player-mappable action when user settings are on; otherwise a key reference),
  Interface (quest tracker, first steps guide, minimap, nameplates, greetings, d20 rolls).
- **HUD:** interaction prompt is a key cap plus label on a dark pill; toasts on a dark pill; quest tracker (up to 3,
  right edge, middle height; toggle in Settings > Interface).
- **Weather signs:** cold, wet and hot icons and an exposure meter right of the stamina bar, frost on the screen edges
  when cold (toggle in Settings > Interface). Project Settings > DarkAge UI > Weather; see `TDD/11-World-Time-and-Weather.md`.
- **Escort line:** top centre while you have someone to walk: an arrow, the next step ("Talk to Edda to set off", "Lead Edda
  to ...", "Edda is waiting") and the distance. Goes with the quest tracker toggle; place, arrow size and an off switch are in
  Project Settings > DarkAge UI > HUD > Escort.
- **Death replay:** plays at the left edge after a death, once the player is up again. Backspace or Esc skips, R plays it again
  (Project Settings > DarkAge UI > Death Replay). On or off in Settings > Interface.
- Built-in look (no theme asset): rounded umber panels with a faint gold edge, buttons that light with a gold edge
  on hover, darken when pressed and fade when disabled. A `DA_UITheme` asset still replaces all of it.

## Graphics presets

Potato, Low, Medium, High and Ultra set every quality group, the render scale, the upscaler and `da.Perf.Enabled`
(`UDAGraphicsPresets`). Changing any one of them by hand shows Custom; Cinematic is reached that way. The first time the
game starts outside the editor, `UDAGraphicsSubsystem` picks one from the card's memory, main memory and processor cores,
with caps for older cards (`SlowerCards`), and logs what it saw and picked.

To retune: Content Browser > Miscellaneous > Data Asset > DAGraphicsPresets, save as `Content/DarkAge/UI/DA_GraphicsPresets`.
It starts with the built-in values. The path is under Project Settings > DarkAge UI > Graphics.

- FSR shows up only with AMD's FSR plugin in the project. TSR is used without it.
- The graphics card choice is written to the player's own `Saved/Config/Windows/Engine.ini` (`r.GraphicsAdapter` under
  `[SystemSettings]`) and counts from the next start. If the chosen card is later removed and the game will not start,
  delete that line.
- To see the first start again, delete `bGraphicsDetected` from the saved `GameUserSettings.ini`.
- In the editor, Apply changes the editor's own quality too, and the graphics card is not saved.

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
