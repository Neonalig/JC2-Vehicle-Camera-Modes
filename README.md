# Vehicle Camera Modes

![Vehicle Camera Modes](artwork/cover.png)

Requires JC2 Asset Composition 0.11.0 or later.

Cycle Stock Orbit, High Chase, Raised Chase, and First Person in land vehicles. High Chase sits above and behind the vehicle and looks ahead at the road. Right Arrow cycles the views by default. Rebind Cycle Camera in the Mods menu. The camera returns to Stock Orbit when you change vehicles.

[Install and test](INSTALL.md)

## Build

```powershell
cmake -S . -B build/win32 -A Win32
cmake --build build/win32 --config Release
cmake --install build/win32 --config Release --prefix build/package
```

Just Cause 2 © 2010 Square Enix Ltd. Developed by Avalanche Studios. All game assets, trademarks and other third-party materials belong to their respective owners. This unofficial project is not affiliated with or endorsed by Square Enix or Avalanche Studios.
