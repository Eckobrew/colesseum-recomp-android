# Native game menu extension (GC6E01)

The opening menu's existing blue Quit button exits the Android app after
confirmation; no duplicate button is added. The game's Options menu keeps its
original Sound and Vibration controls; More settings opens a scrollable list for widescreen,
HD text, movie display, volume, touch controls/opacity, frame rate and focus pause.

Use Up/Down to select and scroll through all nine entries. Left/Right or A
changes a setting. A on Done returns through the game's original options commit
flow. B goes back to the original options. Port settings apply and persist
immediately. Original Sound/Vibration follow the game's save/cancel behavior.
Neither settings list contains an Exit action.

The actual field Start menu keeps its native frame, cursor, text callback and
original gameplay action indices. Its final rows are SETTINGS, CLOSE and EXIT.
SETTINGS reuses the old final row;
CLOSE returns to play and EXIT opens the save-before-exit flow.
Menu labels and settings values are uppercase. Added rows use the same native
pop-out/retract animation sequences as the original entries. Both field layouts
(normal and restricted) are supported. Field Settings uses the game's generic
native selector with all nine rows visible; Up/Down selects, Left/Right or A
changes a value, and Done/B returns to the field menu.

Field Exit asks “Would you like to save first?” using the game's message box and
Yes/No selector, initially on No. Yes calls the native story save routine
(`std235_menuShowSaveMenu`); restricted field mode uses its native capture-save
routine instead. Only a successful return requests app shutdown. Failure or
cancellation stays in the game. No opens “Exit without saving?”; only Yes there
exits. B cancels either question. The title's blue Quit button retains its single
exit confirmation because no gameplay session is active there.

Normal shutdown finishes guest execution, flushes the memory card and settings,
drains pipeline writes, then exits. Flushing alone does not save live progress.
The native story save uses the game's authored save location/entry semantics;
this is not an exact-position savestate.

## Implementation

`native_game_menu.cpp` extends the guest's window item chains and registers an
original UTF-16 message banks. It uses the existing option-row panel, cursor,
bitmap font, native menu input and modal routines. A reserved font ID aliases
the original 22px game font. Its glyph texture is emboldened and outlined for
uppercase menu labels, independently of HD dialogue text and Android font
availability. This changes the menu texture, not the native layout or input. It never draws an
ImGui menu for this flow. The Android Back/P*DA pause menu remains available as
a fallback during gameplay.

A 16 KiB aligned reservation is removed from the OS arena before game heaps are
created. Custom item indices are resolved by a checked host hook; normal indices
continue through the original getter. Chain endpoints are validated before any
menu definitions are changed. No disc files or original text banks are rewritten.

The Exit and field Settings modals run on the caller's window-wait thread, not the menu daemon
that must keep drawing and processing the modal. A continuation preserves call
registers while leaving clocks, interrupts and cycle accounting live. Nested
modal waits and other guest threads continue normally.

The generated-C guards are applied by `scripts/patch-android-entrypoints.py`.
Instruction signatures and unique labels are checked before source files are
changed; a second run does not rewrite the chunks. Rebuild the personal game
module with `scripts/build-android-module.py ... --jobs 3` when upgrading from a
version without these guards. Only the affected chunks need recompilation.

Both regular and styled glyphs mirror into the replacement text atlas, including
when HD text is disabled. Both physical atlas textures retain their glyph history
when the game switches buffers, preventing missing neighboring text. Dialog/help
text uses the regular font bank throughout its typewriter reveal.

The native-menu host test covers arena reservation, message/item registration,
original-index fallback, font aliasing, scrolling past the visible rows, setting
updates, Done, Cancel and Confirm, nested waits, and
register/timebase preservation, both field-menu chains, animation enter/leave calls for both layouts, save success/failure,
discard/cancel paths, restricted capture saves, and the field selector call ABI. A separate font test verifies bold white ink,
dark outlines, blank glyphs and rendering without an Android substitute font.
The phone test must additionally verify rendered
layout, controller/touch navigation, settings persistence and real process exit.

Private reverse-engineering references are kept under ignored `build/`.
Only the original extension source, address/signature guards and build setup are
tracked; generated game code and game artwork are excluded.
