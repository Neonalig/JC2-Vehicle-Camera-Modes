# Vehicle Camera Modes

![Vehicle Camera Modes](artwork/cover.png)

Cycle Stock Orbit, Raised Chase, and First Person in land vehicles. Right Arrow cycles the views. The camera returns to Stock Orbit when you change vehicles.

[Install and test](INSTALL.md)

## Build

```powershell
cmake -S . -B build/win32 -A Win32
cmake --build build/win32 --config Release
cmake --install build/win32 --config Release --prefix build/package
```
