# Skate 2 Recomp • Discord Rich Presence 1.0.0-rc1

Windows x64 companion for the ReXGlue PC port. Extract the complete zip, start Discord desktop and run SkatePresence.exe. Start the game normally in either order. Keep the console open between sessions. Ctrl+C exits. No installer, account linking, bot, SDK enrollment or game changes required. Requires the Microsoft Visual C++ x64 runtime.

## What gets shared

Application 1587514582119882785 receives a playing activity through local Discord RPC with elapsed time based on process creation and a renderer label when verified. Discord activity sharing must be enabled. No log text, usernames, paths or save data are sent. Set Enabled=0 under [Discord] in presence.ini beside the EXE to clear and disable activity. Artwork=1 requests the optional skate2 image key after portal upload.

The companion checks for skate2.exe beside rexruntime.dll every two seconds. It reads the first 128 KiB of startup logs created in the first 30 seconds, accepting only the Xenos backend announcement. Missing or recycled logs can leave the renderer blank. Updates are coalesced over five seconds and refreshed every 30 seconds. Discord reconnects are retried. An acknowledgement confirms IPC acceptance, not visibility on another profile.

## Native integration

Include skate.hpp once in the game host, construct one skate::Publisher during startup and retain it through shutdown. Call update on confirmed state changes, for example:

    publisher.update(skate::Phase::skating, skate::Mode::freeSkate, skate::Renderer::dx11);

Use unknown for unavailable fields. The shared DWORD is a lock-free store. The companion owns all IPC, file access and polling. No GPU calls. Existing builds have no publisher. Menu, loading, gameplay, pause, Free Skate and Career require real game callbacks. Free Skate code-discovery entries and failed UI file opens are insufficient evidence. No verified district, park, challenge or trick hooks yet.

## Build and diagnostics

    cmake -S . -B build -A x64
    cmake --build build --config Release
    ctest --test-dir build -C Release --output-on-failure
    cmake --install build --config Release --prefix package

Run --test for synthetic state/renderer tests, --log PATH to classify a saved log, --probe to check game detection without publishing, or --check to briefly publish a diagnostic and clear it (only with the companion closed). For hardware acceptance compare matched runs of the same scene and settings with and without the companion. Targets are under 0.1% additional CPU and 0.5% FPS loss. Neither GPU is certified by automated tests. Test Discord restart, game restart, toggle and profile cleanup before stable release.
