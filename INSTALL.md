# Install

Install Asset Composition 0.9.2 or later. Open **Mods** in the main or pause menu, choose this mod, accept changes and restart JC2. For manual installation, extract the game files beside JustCause2.exe, skipping the fomod folder. Settings are saved per profile.

Requires JC2 Asset Composition 0.9.2 or later. Requires the Steam Win32 1.0.0.2 executable and an ASI loader that calls `InitializeASI`. Copy the ASI and JC2AssetComposition folder beside `JustCause2.exe`. Remove both to uninstall. Restart JC2 after accepting changes.

Right Arrow cycles the views. Change `CycleKey` to a decimal Windows virtual-key code. Digits, letters, function keys, arrows, common modifier keys and the first three mouse buttons are supported. The active interaction prompt takes precedence. `ChasePitch` sets the raised camera angle. `HeadHeightCm` and `HeadForwardCm` adjust the view from Rico's head. Older seat offsets are ignored.

## Gameplay Checks

- With Cut Content Transport 0.36.0 or later, board a tuk-tuk several times in Stock Orbit. Check for a roof-level view. Confirm First Person still follows the head. Enable logging to compare requested and active camera positions. Check that a sustained roof clamp lifts the orbit and exiting restores the usual height.

- Cycle all three views twice in a low car and a tall truck. Check the dashboard and windscreen in First Person.
- Release the mouse in Raised Chase and accelerate for ten seconds. Check the camera stays high. Turn, reverse, and drive near obstacles.
- Park, exit, and enter again. Check the initial view. Repeat after switching vehicles.
- Open and close the PDA with each mode active. Hold Right Arrow while switching focus, then release and press again.
-  Releases default to `Logging=0`. Set `Logging=1` in releases and save `JC2VehicleCameraModes.log` if a view fails.
