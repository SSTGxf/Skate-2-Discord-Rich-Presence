# Windows validation • 2026-12-29

Direct IPC build, Windows x64, Visual Studio 2022, MSVC 19.44. Release build and CTest passed locally. The recorded ReXGlue log identified D3D11 in a session that also listed D3D12 configuration flags.

A mobile Discord profile screenshot from the live desktop test showed Skate 2 Recomp, the DX11 detail, artwork and 27:15 elapsed. The existing app icon was sufficient. No private screenshot or logs are distributed.

## Remaining checks

- Run DX12 and verify the live label. Its parser test uses synthetic input.
- Restart Discord during a session and confirm timer continuity. Exit and relaunch the game to verify cleanup and timer reset.
- Toggle Enabled to 0 then 1 and verify the profile clears and recovers.
- Compare matched gameplay runs on both GPUs and measure companion CPU usage.
- Validate native callbacks against the exact game revision before enabling richer state.
