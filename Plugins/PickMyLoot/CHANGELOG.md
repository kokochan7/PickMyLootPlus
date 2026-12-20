# Changelog

## 1.3.2

- Changed per-item give-up behavior from 4 clicks (~2 seconds) to a 10-second timeout so items are not skipped prematurely while fighting monsters.

## 1.3.1

- Added a **Pick up unique items** option under **What to pick** to automatically pick up visible unique (orange) items on the ground.
- Removed 16 legacy/deprecated items no longer obtainable in Path of Exile 2 1.0 (**Conquerors of Wraeclast**): `Rune of Acrobatics`, the four Chaotic Waystone Omens, Standard-only Omens (`Omen of Corruption`, `Omen of Homogenising Coronation`, `Omen of Homogenising Exaltation`), `Aldur's Saga`, and the 7 legacy `* Precursor Tablet` names.

## 1.3.0

- Added **Select all** and **Clear all** buttons under **What to pick** to toggle every item across all categories in one click.
- Updated the built-in item catalog for Path of Exile 2 1.0 (**Conquerors of Wraeclast**): added the new **Conquerors (Forgemarks & Bloodmarks)** category and all missing 1.0 Lineage Support Gems, Essences, Runes, Soul Cores, Idols, Omens, Reliquary Keys, Fragments, Abyss, Verisium, Expedition, and Tablet items.

## 1.2.9

- Added a **Pick up rare items** option under **What to pick** to automatically pick up visible rare (yellow) items on the ground.
- Changed pickup targeting to locate and click the center of each item's visible UI text label instead of its 3D ground position with a fixed height offset.

## 1.2.8

- Built with the current plugin SDK headers (desktop 398: Path of Exile 2 1.0). Nothing changes in what the plugin does.

## 1.2.7

- Built with the current plugin SDK headers (desktop 396: the Well of Souls offers; desktop 395: merchant tab listings and item granted skills). Nothing changes in what the plugin does.

## 1.2.6

- Built with the current plugin SDK: a controller that is not XInput reports no port (-1) even when ready.

## 1.2.5

- Follows the program language (ten languages).
- Works in every game language (POEFixer 371 and later): ticks, prices and new league items go by each item's English name, and an item seen on the ground is listed as the game words it.
- Waystones and Precursor Tablets the item list does not know are filed by their game path, whatever the game language.
- An item on the ground the program could not name yet (its item data still downloading) is asked again a second later, so it is picked by its English name once that arrives instead of by the game's name until the next area.

## 1.2.4

- Works with the separate menu window (POEFixer 366): the host hands the plugin the right drawing context for its settings tab and for its overlay.

## 1.2.3

- Rebuilt with the updated plugin SDK headers (POEFixer 365 adds optional calls for UI control names, stash objects and tabs, wider entity scans and the host automation flag). No change in what the plugin does.

## 1.2.2

- The "?" next to a section title now sits in its own gap instead of on the section's line.
- Diagnostics now looks the same as in the other POEFixer plugins.
- The bottom of the settings tab names the plugin's original author, as in the other plugins maintained by POEFixer.

## 1.2.1

- Now maintained by POEFixer: new settings tab in the POEFixer style (cards, clear labels, explanations on every option).
- Prices now come from POEFixer's own price list: no separate downloads, and unique-item prices no longer leak onto plain bases.
- New league items appear in their category by themselves once you have seen one on the ground.
- Clicks now land correctly when the game runs in a window or on a second monitor.
- An item that cannot be picked (full inventory, hidden label) is no longer clicked forever: it is skipped after 4 tries.
- The cursor returns once after a whole pile instead of after every item, and Auto My Aim resumes right after picking ends.
- The enemy check no longer counts friendly or hidden monsters, and less work is done per frame.
- "An item panel is open" now really notices an opened inventory, stash or vendor window (it could miss one and click into it), and picking waits until it has checked.
- All reading of the game (ground items, monsters, inventories, prices) moved to a background thread: picking no longer costs frame time.
- Settings are saved right after a change and can no longer be lost or half-written.
- A settings file that cannot be read (a typo after a hand edit, or another program holding the file) is no longer replaced by the defaults: a broken file is kept as `settings.json.corrupt`, and nothing is saved until you change a setting.
- The start key is set with a click, then a key press (Esc cancels, Clear removes it); the left and right mouse buttons are refused.
- On a wide settings pane the item categories sit in two columns.

## 1.2.0

- One-click speed profiles: Slow, Medium, Fast, Instant and Custom.
- The enemy gate is opt-in by default.
