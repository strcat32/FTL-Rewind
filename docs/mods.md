# Mods

FTL: Rewind plays mods: `.ftl` and `.zip` files in Slipstream's format.

1. Open **PROFILES** in the main menu, then the **MODS** tab. **OPEN FOLDER** shows the `mods` folder: put your
   mods there.
2. Switch on the mods you want. **UP** and **DOWN** set their order: a later mod goes over an earlier one.
3. Click **APPLY**. The game makes a game file from its own `ftl.dat` and these mods, and starts again with it.
   If your profile was already played with other rules, APPLY asks first:
   - **NEW PROFILE:** a new profile plays the mods. Your profile stays as it is.
   - **THIS PROFILE:** your profile plays the mods from now on.
   - **CANCEL:** nothing changes, and the list shows the mods in use again.

Until you click APPLY, the mods you switched on aren't played: the tab says **NOT APPLIED YET** in red. The line
**IN USE** says what the game plays now.

Your `ftl.dat` is never changed. Each set of mods, in its order, gets a game file of its own in
`custom_gamefiles`. When you come back to a set you played before, the game finds its file and loads it: nothing is
made twice.

To play without mods again, switch them all off and click **APPLY**.

## Good to know

- **Scores and unlocks.** Mods that change the rules don't fit FTL's own progress: give them a
  [profile](profiles.md) of their own (APPLY, then **NEW PROFILE**). A profile that was never played takes the mods
  without a question.
- **Demos.** A demo says which mods it was recorded with. It plays wherever the rules are the same. WATCH on a demo
  whose mods are in your mods folder offers to make their game file and watch the demo with it.
- **ftlrewind.link** takes demos of FTL's own rules only. A mod that changes only pictures or sounds is fine.
- **ftlman.** Mods are applied exactly as [ftlman](https://github.com/afishhh/ftlman) 0.7.4 applies them: the game
  file is the same, byte for byte. A file ftlman patched works too: put it into `custom_gamefiles`
  (see [Game files](gamefiles.md)).
- **Not supported yet.** Mods made for FTL: Hyperspace, and mods with Lua scripts. The list says why a mod can't be
  switched on.

More: [Mods in the full guide](usage.md#mods)
