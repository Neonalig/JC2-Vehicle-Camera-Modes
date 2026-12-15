# Install

Requires the Steam Win32 1.0.0.2 executable and an ASI loader that calls `InitializeASI`. Copy the ASI and INI beside `JustCause2.exe`. Remove both to uninstall. Restart after changing the INI.

Right Arrow cycles the views. Change `CycleKey` to a decimal Windows virtual-key code. Digits, letters, function keys, arrows, common modifier keys and the first three mouse buttons are supported. The active interaction prompt takes precedence. `ChasePitch` sets the raised camera angle. Adjust `EyeHeightCm` and `EyeForwardCm` for vehicles where the model obstructs First Person.

## Preview Test

- Cycle all three views in a low car and a tall truck. Release the mouse in Raised Chase and check that the camera stays high. Turn, reverse, and drive near obstacles.
- Park, exit, and enter again. Check the initial view. Repeat after switching vehicles.
- Open and close the PDA with each mode active. Hold Right Arrow while switching focus, then release and press again.
- Enable `Logging=1` and save `JC2VehicleCameraModes.log` if a view fails.
