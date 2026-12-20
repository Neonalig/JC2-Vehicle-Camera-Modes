# Install

Install Asset Composition 0.11.0 or later. Open **Mods** in the main or pause menu, choose this mod and change settings. Changes apply within a second of driving a land vehicle. For manual installation, extract the game files beside JustCause2.exe, skipping the fomod folder. Settings are saved per profile.

Requires JC2 Asset Composition 0.11.0 or later. Requires the Steam Win32 1.0.0.2 executable and an ASI loader that calls `InitializeASI`. Copy the ASI and JC2AssetComposition folder beside `JustCause2.exe`. Remove both to uninstall.

Right Arrow cycles the views. Rebind Cycle Camera in the Mods menu, or set `CycleKey` to a decimal Windows virtual-key code. 0 leaves it unbound. An interaction prompt on the same key takes precedence. `HighChasePitch` sets the high chase angle. `ChasePitch` sets the raised camera angle. `HeadHeightCm` and `HeadForwardCm` adjust the view from Rico's head. Older seat offsets are ignored.

## Gameplay Checks

- With Cut Content Transport 0.36.0 or later, board a tuk-tuk several times in Stock Orbit. Check for a roof-level view. Confirm First Person still follows the head. Enable logging to compare requested and active camera positions. Check that a sustained roof clamp lifts the orbit and exiting restores the usual height.

- Cycle all four views twice in a low car, a tall truck and a bus. Check the dashboard and windscreen in First Person.
- In High Chase, drive on a winding road in a car and a truck. Check the camera clears the roof and the road ahead stays in view. Change High Chase Pitch from the pause menu and resume. Check the height changes within a second.
- Release the mouse in Raised Chase and accelerate for ten seconds. Check the camera stays high. Turn, reverse, and drive near obstacles.
- Park, exit, and enter again. Check the initial view. Repeat after switching vehicles.
- Open and close the PDA with each mode active. Hold Right Arrow while switching focus, then release and press again.
- Rebind Cycle Camera to a key outside the old list, such as Numpad 0 or F9. Resume in a vehicle and check it cycles the views without a restart. With logging on, check the log reports "Applied saved settings" with the new cycle key.
- In Raised Chase, change Chase Pitch from the pause menu and resume. Check the angle changes within a second. Repeat with Head Height and Head Forward in First Person.
- Rebind Cycle Camera to a key and hold that key while resuming. Check the view does not cycle until you release and press it again.
- Releases default to `Logging=0`. Turn on Diagnostic Logging in the Mods menu and save `JC2VehicleCameraModes.log` if a view fails. A `Chained to it` line names a camera hook another mod placed first. Both mods keep running.
